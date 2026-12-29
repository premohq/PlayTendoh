// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: the mouse and the typing keyboard in the launcher. Its screens are a controller's,
// and stay so: what can be clicked says where it is as it is drawn (Shell::Target), and a click puts the
// focus there and presses what the controller would. What is under the pointer lights up; the focus itself
// moves only with a click, so a mouse left on the table changes nothing. The right button and a mouse's
// Back go back, the wheel steps through a list, a slider follows the mouse, and what is held to confirm is
// held with it. While the on-screen keyboard is open, the PC's own types into it.
#include "app.h"
#include "../../port/frontend/shell/shell_internal.h"
#include "../../port/app/keyboard.h"

#include <algorithm>
#include <cmath>

namespace ps5shell
{
	void Shell::AddTarget(PointerTarget target)
	{
		if (m_behind || !m_drawing)
			return;
		target.box = m_drawing->Seen(target.box);
		if (target.box.w >= 4 && target.box.h >= 4 && m_drawing->Alpha() > 0.05f)
			m_targets.push_back(std::move(target));
	}

	const Shell::PointerTarget* Shell::PointerOn() const
	{
		if (!m_pointerHere)
			return nullptr;
		for (auto target = m_targets.rbegin(); target != m_targets.rend(); ++target)
			if (target->box.Contains(m_pointerX, m_pointerY))
				return &*target;
		return nullptr;
	}

	void Shell::PointerUpdate(ui::Actions& actions)
	{
		pcapp::SetTyping(m_keyboard.open);
		ps5lang::SetButtons((int)ps5pad::ButtonLabels()); // the words name the buttons of what is in hand
		const pcapp::Pointer pointer = pcapp::TakePointer();
		const bool used = pointer.moved || pointer.clicked || pointer.back || pointer.wheel;
		m_pointerX = pointer.x, m_pointerY = pointer.y;
		m_pointerHere = pointer.here;
		if (used)
		{
			// the launcher dims after a while with nothing touched: the mouse wakes it, and does nothing else
			const bool asleep = m_lastInput >= 0 && m_now - m_lastInput > 300;
			m_lastInput = m_now;
			if (asleep)
				return;
		}
		if (m_keyboard.open && !pointer.typed.empty())
		{
			std::string& text = m_keyboard.naming ? m_keyboard.text : m_search;
			for (size_t at = 0; at < pointer.typed.size() && m_keyboard.open;)
			{
				const char c = pointer.typed[at];
				if (c == '\r')
				{
					actions.presses.push_back({Button::Options, false}); // Done
					break;
				}
				if (c == '\x1b')
				{
					// left: a name as it was, and no search
					if (!m_keyboard.naming)
						text.clear();
					m_keyboard.open = false;
					m_feedback.Play(ui::Cue::Back);
					break;
				}
				if (c == '\b')
				{
					text = ps5keyboard::Deleted(text);
					at++;
					continue;
				}
				size_t length = 1;
				while (at + length < pointer.typed.size() && ((unsigned char)pointer.typed[at + length] & 0xc0) == 0x80)
					length++;
				const std::string next = text + pointer.typed.substr(at, length);
				if (!m_keyboard.naming || ps5keyboard::Length(next) <= m_keyboard.limit)
					text = next;
				else
					m_feedback.Play(ui::Cue::Denied);
				at += length;
			}
			if (!m_keyboard.naming)
				LibraryRefresh();
		}

		auto press = [&](Button button, int times = 1) {
			for (int i = 0; i < std::min(times, 64); i++)
				actions.presses.push_back({button, false});
		};
		if (pointer.back)
			press(Button::Circle);
		if (pointer.wheel)
			press(m_wheelAcross ? (pointer.wheel > 0 ? Button::Left : Button::Right) : (pointer.wheel > 0 ? Button::Up : Button::Down), std::abs(pointer.wheel));

		if (pointer.clicked)
		{
			m_pointerHeld = -1;
			m_pointerSlides = false;
			if (const PointerTarget* on = PointerOn())
			{
				const PointerTarget target = *on; // what it does may change the page, and the list with it
				if (target.focus)
					target.focus();
				if (target.fraction >= 0)
				{
					m_pointerSlides = true;
					m_slideX = m_pointerX, m_slideY = m_pointerY;
					m_slideWay = 0;
				}
				else if (target.press != Button::Count && (!target.selects || target.focused))
				{
					press(target.press, target.times);
					if (target.press == Button::Cross)
						m_pointerHeld = m_now;
				}
				else if (!target.focused)
					m_feedback.Play(ui::Cue::Focus);
			}
		}
		else if (pointer.down && m_pointerSlides)
		{
			// the slider's knob, a step a frame, until it is where the mouse is; it has its own steps, so it stops
			// once it has gone past
			for (const PointerTarget& target : m_targets)
				if (target.fraction >= 0 && target.focused && target.box.Contains(m_slideX, m_slideY))
				{
					constexpr float kEnds = 14; // the target is this much wider than the track at each end (DrawRow)
					const float wanted = std::clamp((m_pointerX - target.box.x - kEnds) / std::max(1.0f, target.box.w - 2 * kEnds), 0.0f, 1.0f);
					const int way = wanted > target.fraction + 0.004f ? 1 : wanted < target.fraction - 0.004f ? -1 : 0;
					if (pointer.moved)
						m_slideWay = 0;
					if (way && (!m_slideWay || way == m_slideWay))
					{
						press(way > 0 ? Button::Right : Button::Left);
						m_slideWay = way;
					}
					break;
				}
		}
		// what is held to confirm: the button kept down on it is Cross held
		if (m_pointerHeld >= 0)
		{
			if (pointer.down)
			{
				actions.held |= 1u << (int)Button::Cross;
				actions.heldSeconds[(size_t)Button::Cross] = (float)(m_now - m_pointerHeld);
			}
			else
			{
				actions.released.push_back(Button::Cross);
				m_pointerHeld = -1;
			}
		}
		if (!pointer.down)
			m_pointerSlides = false;
	}

	void Shell::PointerDraw(Canvas& canvas)
	{
		const PointerTarget* on = m_launch.up ? nullptr : PointerOn();
		pcapp::ShowHand(on != nullptr);
		// (the one with the focus has its ring; the sliders' track, its knob)
		if (on && !on->focused && on->fraction < 0)
			canvas.Rect(on->box, std::min(on->radius, std::min(on->box.w, on->box.h) / 2), Wash(0.10f));
	}
}
