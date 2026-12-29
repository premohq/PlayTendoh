// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: Settings across, how Settings opens unless Settings > Launcher > Classic Settings is on. After
// the PS3's menu: the pages stand side by side in a row across the screen, the one open held a little in
// from the left, and its rows go down a column crossing that row; the row in focus sits under the page's
// name on glass, the rows before it above the pages, fading, the rows after it below. A ribbon of light
// crosses the backdrop behind them.
//
// Left and Right go along the pages (each page keeps the row it was left on), Up and Down along the rows.
// Cross on a row with values opens them in a list beside it: each step in the list changes the setting at
// once, as Left and Right on the row do in the classic layout, and Cross or Circle closes it. Cross on a ›
// row opens its page in the column, and Left or Circle comes back. A row's help is beside it while it has
// the focus; Triangle still opens it on its own.
//
// What a row does goes through the calls the classic layout makes (ChangeSetting, OpenSubPage, HoldDone,
// ResetGameSetting...) on the rows SettingRows gives it, so both layouts show the same settings and do the
// same with them; this file only lays them out and moves the focus.

#include "shell_internal.h"

#include <algorithm>
#include <cmath>

namespace ps5shell
{
	using namespace ui::tokens;

	namespace
	{
		// the cross: the row of pages' height, where the open page stands on it, how far apart pages are,
		// and the room before Playtendeux's own pages, the same on every side
		constexpr float kCatY = 372, kCatX = 400, kCatStep = 176, kAppGap = 64;
		// the column: a row's glyph over the open page, its words after it; the row in focus under the page's
		// name, a row's height, and the column's right edge
		constexpr float kTextX = kCatX + 60, kColumnRight = 1032;
		constexpr float kFocusTop = kCatY + 116, kFocusH = 128, kRowStep = 72;
		// beside the focused row: a row's values, its help, or the page's card
		constexpr float kPanelX = 1088, kPanelTop = kFocusTop - 4, kPanelBottom = 1080 - 104;

		// what a row is set to, in words: its value, else the option or the state its control shows
		std::string ValueOf(const Row& row)
		{
			if (!row.value.empty())
				return row.value;
			switch (row.kind)
			{
			case Row::Kind::Toggle: return row.on ? Tr("On") : Tr("Off");
			case Row::Kind::Choice:
			case Row::Kind::Stepper:
			case Row::Kind::Segmented:
			case Row::Kind::Swatches:
				return row.index >= 0 && row.index < (int)row.options.size() ? row.options[row.index] : std::string();
			default: return {};
			}
		}

		// a row whose values Cross opens in a list beside it: never a › row, nor the language (its own list,
		// as ever), nor a row that needs Cemu's core while it is not up
		bool HasList(const Row& row)
		{
			if (!row.opens.empty() || row.id == "ui-language" || (row.dimmed && (row.needsCore || row.id == "homemenu")))
				return false;
			switch (row.kind)
			{
			case Row::Kind::Slider: return true;
			case Row::Kind::Choice:
			case Row::Kind::Stepper:
			case Row::Kind::Segmented:
			case Row::Kind::Swatches:
			case Row::Kind::Hold: return row.options.size() > 1;
			default: return false;
			}
		}

		// where a row of the column is, by how far it is from the focus (d, gliding between whole rows): its
		// top, under the page's name for the focus, below it for those after, above the pages for those before;
		// grow: Larger text's, the rows as much taller
		float RowTop(float d, float grow)
		{
			const float step = kRowStep * grow, after = kFocusTop + kFocusH * grow + 8, before = kCatY - 60 - step;
			if (d >= 1)
				return after + (d - 1) * step;
			if (d >= 0)
				return kFocusTop + (after - kFocusTop) * d;
			if (d >= -1)
				return kFocusTop + (kFocusTop - before) * d;
			return before + (d + 1) * step;
		}
	}

	void Shell::AcrossStep(const Row& row, int step, bool repeat)
	{
		// the list's ends: a choice goes round on the row, never in its list
		if (row.kind != Row::Kind::Slider && (row.index + step < 0 || row.index + step >= (int)row.options.size()))
		{
			m_feedback.Play(ui::Cue::Edge, repeat);
			return;
		}
		ChangeSetting(row, step, false);
	}

	void Shell::AcrossUpdate(const ui::Press& press, const ui::Actions& actions)
	{
		const auto pages = SettingsPages();
		if (pages.empty())
		{
			if (InGameSettings() && press.button == Button::Circle)
				GameSettingsClose();
			return;
		}
		int page = 0;
		for (int i = 0; i < (int)pages.size(); i++)
			if (pages[i].id == m_page)
				page = i;
		m_page = pages[page].id;
		// a page's focused row, kept by side and page (a game's apart), as the classic layout keeps it
		auto rowKey = [this](const std::string& id) {
			return std::string(InGameSettings() ? "game/" : "") + ps5launcher::SideName(m_side) + "/" + id;
		};
		auto keptRow = [&](const std::string& id) {
			const auto kept = m_pageRows.find(rowKey(id));
			return kept == m_pageRows.end() ? 0 : kept->second;
		};
		// Settings opened afresh (ShowTab, SettingsOpen with the pages focused): no › page, no list, and the row it had
		if (!m_onRows)
		{
			m_subPage.clear();
			m_subParents.clear();
			m_acrossOpen = false;
			m_settingRow = keptRow(m_page);
		}
		auto rows = SettingRows(m_page);
		if (!m_subPage.empty() && rows.empty())
		{
			m_subPage.clear();
			m_subParents.clear();
			m_settingRow = m_subFrom;
			rows = SettingRows(m_page);
		}
		// the column has the focus whenever the page has rows: the pages are along it, not a list of their own
		m_onRows = !rows.empty();
		m_settingRow = std::clamp(m_settingRow, 0, std::max(0, (int)rows.size() - 1));
		if (m_onRows && m_subPage.empty())
			m_pageRows[rowKey(m_page)] = m_settingRow;
		const Row* row = rows.empty() ? nullptr : &rows[m_settingRow];
		if (m_acrossOpen && (!row || !HasList(*row)))
			m_acrossOpen = false;
		// what is held to confirm, on the row or in its list of choices
		if (row && row->kind == Row::Kind::Hold)
		{
			const float seconds = m_settings.ui.holdMs / 1000.0f;
			m_holdProgress = actions.Held(Button::Cross) ? actions.HeldFor(Button::Cross) / seconds : 0.0f;
			if (m_holdProgress >= 1 && !m_holdFired)
			{
				m_holdFired = true;
				m_acrossOpen = false;
				HoldDone(row->id);
			}
			if (!actions.Held(Button::Cross))
				m_holdFired = false;
		}
		else
			m_holdProgress = 0;
		const Button b = press.button;
		if (b == Button::Count)
			return;
		// a row's values, in their list: Up and Down (Left and Right too) step through them, at once
		if (m_acrossOpen && row)
		{
			const bool slider = row->kind == Row::Kind::Slider;
			switch (b)
			{
			case Button::Up: AcrossStep(*row, slider ? 1 : -1, press.repeat); break;
			case Button::Down: AcrossStep(*row, slider ? -1 : 1, press.repeat); break;
			case Button::Left: AcrossStep(*row, -1, press.repeat); break;
			case Button::Right: AcrossStep(*row, 1, press.repeat); break;
			case Button::Cross:
				if (row->kind == Row::Kind::Hold)
					break; // held, not pressed: the hold above confirms
				m_acrossOpen = false;
				m_feedback.Play(ui::Cue::Select);
				break;
			case Button::Circle:
				m_acrossOpen = false;
				m_feedback.Play(ui::Cue::Back);
				break;
			case Button::Triangle: OpenHelp(row->label, row->help); break;
			case Button::Square:
				if (InGameSettings())
					ResetGameSetting(*row);
				break;
			default: break;
			}
			return;
		}
		switch (b)
		{
		case Button::Left:
		case Button::Right:
		{
			// in a › page, Left goes back to its row and Right opens a › row in it
			if (!m_subPage.empty())
			{
				if (b == Button::Left)
					CloseSubPage();
				else if (row && !row->opens.empty())
					OpenSubPage(*row);
				else
					m_feedback.Play(ui::Cue::Edge, press.repeat);
				break;
			}
			const int next = page + (b == Button::Right ? 1 : -1);
			if (next < 0 || next >= (int)pages.size())
			{
				m_feedback.Play(ui::Cue::Edge, press.repeat);
				break;
			}
			// each page keeps the row it was left on
			m_page = pages[next].id;
			m_settingRow = keptRow(m_page);
			m_message.clear();
			m_feedback.Play(ui::Cue::Focus);
			break;
		}
		case Button::Up:
		case Button::Down:
		{
			const int next = m_settingRow + (b == Button::Down ? 1 : -1);
			if (rows.empty() || next < 0 || next >= (int)rows.size())
				m_feedback.Play(ui::Cue::Edge, press.repeat);
			else
			{
				m_settingRow = next;
				m_message.clear();
				m_feedback.Play(ui::Cue::Focus);
			}
			break;
		}
		case Button::L2:
		case Button::R2:
			// (game settings alone: elsewhere they are the tabs')
			if (!rows.empty())
			{
				m_settingRow = b == Button::L2 ? 0 : (int)rows.size() - 1;
				m_feedback.Play(ui::Cue::Focus);
			}
			break;
		case Button::Cross:
			if (!row)
				m_feedback.Play(ui::Cue::Edge);
			else if (!row->opens.empty())
				OpenSubPage(*row);
			else if (HasList(*row))
			{
				m_acrossOpen = true;
				m_message.clear();
				m_feedback.Play(ui::Cue::Select);
			}
			else
				ChangeSetting(*row, 0, true);
			break;
		case Button::Triangle:
			if (row)
				OpenHelp(row->label, row->help);
			break;
		case Button::Square:
			if (row && InGameSettings())
				ResetGameSetting(*row);
			break;
		case Button::Circle:
			// a › page: back to its row; else out of Settings
			if (!m_subPage.empty())
				CloseSubPage();
			else
			{
				m_feedback.Play(ui::Cue::Back);
				if (InGameSettings())
					GameSettingsClose();
				else
				{
					ShowTab(ScreenId::Library);
					m_barFocus = kSides;
				}
			}
			break;
		default: break;
		}
	}

	std::vector<Hint> Shell::AcrossHints(const std::string& tabs, const std::string& other) const
	{
		if (m_acrossOpen)
		{
			if (m_acrossHold)
				return {{Icon::UpDown, Tr("Choose")}, {Icon::Cross, m_acrossCross}, {Icon::Circle, Tr("Back")}};
			return {{Icon::UpDown, Tr("Change")}, {Icon::Cross, Tr("Done")}, {Icon::Circle, Tr("Back")}};
		}
		std::vector<Hint> hints;
		if (m_subPage.empty())
			hints.push_back({Icon::LeftRight, Tr("Pages")});
		hints.push_back({Icon::Cross, m_acrossCross});
		if (m_onRows)
			hints.push_back({Icon::Triangle, Tr("More info")});
		if (InGameSettings())
		{
			if (m_onRows && m_page != "gamesaves") // a game's saves: held to move one aside, no defaults
				hints.push_back({Icon::Square, Tr("Default")});
			hints.push_back({Icon::Circle, m_subPage.empty() ? Tr("Done") : Tr("Back")});
			return hints;
		}
		hints.push_back({Icon::Circle, m_subPage.empty() ? Tr("Close") : Tr("Back")});
		hints.push_back({Icon::R2, tabs});
		hints.push_back({Icon::Touchpad, other});
		return hints;
	}

	// A row's values beside it, in the panel: the row as the classic layout draws it (its pips, segments,
	// swatches or track), then its options in a list, the one it is set to in focus; a slider's help in
	// place of the list. Each step changes the setting at once, so the focus is always on what is set
	void Shell::AcrossList(Canvas& canvas, const Row& row, const Box& panel)
	{
		const bool light = LightGround();
		DrawRow(canvas, row, {panel.x + 8, panel.y + 8, panel.w - 16, 104}, true, 0, true);
		canvas.Rect({panel.x + 32, panel.y + 120, panel.w - 64, 1}, 0, ui::SetAlpha(kText, light ? 0.10f : 0.09f));
		const float top = panel.y + 136, bottom = panel.Bottom() - 16;
		if (row.kind == Row::Kind::Slider)
		{
			const ui::TextStyle style = Style({20, ui::Weight::Regular, 1.45f});
			if (!row.help.empty())
				canvas.Text(style, panel.x + 36, top + 4, row.help, Secondary(), panel.w - 72, std::max(1, (int)((bottom - top) / (style.size * style.lineHeight))));
			return;
		}
		const int count = (int)row.options.size();
		const float step = 60, room = bottom - top;
		const int index = std::clamp(row.index, 0, std::max(0, count - 1));
		// the list glides to keep the one in focus in view, in the middle once there are more than fit
		m_acrossList.target = std::clamp(index * step - (room - step) * 0.5f, 0.0f, std::max(0.0f, count * step - room));
		m_acrossList.omega = m_settings.ui.reduceMotion ? 60.0f : kScrollOmega;
		m_acrossList.Update(m_dt);
		canvas.PushClip({panel.x, top, panel.w, room});
		for (int i = 0; i < count; i++)
		{
			const Box item{panel.x + 16, top + i * step - m_acrossList.value, panel.w - 32, step - 6};
			if (item.Bottom() < top || item.y > bottom)
				continue;
			const bool chosen = i == index;
			Target(item, kRadiusCard, chosen, std::function<void()>(), chosen ? Button::Cross : i > index ? Button::Down : Button::Up, chosen ? 1 : std::abs(i - index));
			if (chosen)
			{
				canvas.Rect(item, kRadiusCard, ui::SetAlpha(Accent(), light ? 0.16f : 0.24f));
				canvas.Ring(item, kRadiusCard, 2.0f, ui::SetAlpha(Accent(), 0.85f));
				if (row.kind == Row::Kind::Hold)
					HoldRing(canvas, item, m_holdProgress);
				Focus(item, kRadiusCard);
			}
			if (chosen && row.kind != Row::Kind::Hold)
				canvas.Draw(Icon::Check, {item.x + 20, item.CentreY() - 13, 26, 26}, Accent());
			const ui::TextStyle style = Style({24, chosen ? ui::Weight::SemiBold : ui::Weight::Medium, 1.0f});
			const ui::TextBlock text = m_fonts.Layout(style, row.options[i], item.w - 80, 1);
			canvas.Text(text, item.x + 62, item.CentreY() - text.height * 0.5f, chosen ? kText : Secondary());
		}
		canvas.PopClip();
	}

	void Shell::AcrossDraw(Canvas& canvas)
	{
		const float appear = Enter(0);
		const bool light = LightGround(), contrast = m_settings.ui.highContrast, still = m_settings.ui.reduceMotion;
		const uint32_t accent = Accent();
		const auto pages = SettingsPages();
		{
			// the backdrop: Settings' own, the side's light drifting behind glass (as the classic layout's), and
			// a ribbon of light crossing it in a slow wave; high contrast covers it
			const Box screen{0, 0, 1920, 1080};
			const float dim = contrast ? 0.97f : light ? 0.55f : 0.50f;
			canvas.Rect(screen, 0, ui::WithAlpha(light ? ui::SetAlpha(ui::Mix(kInk1, 0xffffffff, 0.15f), dim) : ui::SetAlpha(kInk0, dim), appear));
			if (!contrast)
			{
				const float t = still ? 0.0f : (float)m_now;
				const float ax = 1500 + 160 * std::sin(t * 0.11f), ay = 260 + 90 * std::cos(t * 0.13f);
				const float bx = 380 + 140 * std::cos(t * 0.09f), by = 900 + 70 * std::sin(t * 0.12f);
				const uint32_t second = ui::Mix(accent, light ? 0xffffd28c : 0xffd27a5a, 0.55f);
				canvas.RadialGradient(screen, 0, ui::SetAlpha(accent, (light ? 0.30f : 0.40f) * appear), ui::SetAlpha(accent, 0), ax, ay, 900, 620);
				canvas.RadialGradient(screen, 0, ui::SetAlpha(second, (light ? 0.24f : 0.30f) * appear), ui::SetAlpha(second, 0), bx, by, 820, 560);
				// the ribbon: a glow under it, then its strands, each a little apart in height and pace
				const float tau = 6.2831853f;
				const uint32_t strand = ui::Mix(accent, 0xffffffff, light ? 0.15f : 0.55f);
				canvas.Wave({0, 640, 1920, 440}, 760, 46, 1920 / (tau * 0.9f), t * 0.24f, ui::SetAlpha(accent, (light ? 0.06f : 0.08f) * appear));
				for (int s = 0; s < 5; s++)
				{
					const float phase = t * (0.24f + s * 0.025f) + s * 0.5f, base = 720 + s * 12, amplitude = 64 - s * 7;
					float px = 0, py = 0;
					for (int k = 0; k <= 64; k++)
					{
						const float x = k * 1920.0f / 64, u = x / 1920 * tau;
						const float y = base + amplitude * std::sin(u * 0.9f + phase) + 22 * std::sin(u * 2.1f - phase * 0.7f);
						if (k > 0)
							canvas.Line(px, py, x, y, 2.0f, ui::SetAlpha(strand, (light ? 0.22f : 0.16f) * (1 - s * 0.12f) * appear));
						px = x, py = y;
					}
				}
				canvas.Grain(screen, ui::SetAlpha(kText, 0.02f));
				GlassBackdrop(canvas, 0);
			}
		}
		if (!InGameSettings())
			DrawBar(canvas, true);
		if (pages.empty())
			return;
		int page = 0;
		for (int i = 0; i < (int)pages.size(); i++)
			if (pages[i].id == m_page)
				page = i;
		m_page = pages[page].id;
		auto rows = SettingRows(m_page);
		m_settingRow = std::clamp(m_settingRow, 0, std::max(0, (int)rows.size() - 1));
		const Row* focused = rows.empty() ? nullptr : &rows[m_settingRow];
		const bool open = m_acrossOpen && focused && HasList(*focused);
		const bool sub = !m_subPage.empty();
		// the focused row's Cross, in a word, for the hints
		m_acrossCross.clear();
		m_acrossHold = focused && focused->kind == Row::Kind::Hold;
		if (focused && !(focused->dimmed && (focused->needsCore || focused->id == "homemenu")))
			m_acrossCross = !focused->opens.empty() || focused->kind == Row::Kind::Link ? Tr("Open") :
				focused->kind == Row::Kind::Hold										? Tr("Hold to confirm") :
				focused->kind == Row::Kind::Toggle										? Tr("On / off") :
				focused->kind == Row::Kind::Action										? Tr("Choose") :
																						  Tr("Change");
		canvas.PushAlpha(appear);
		canvas.PushOffset(0, (1 - appear) * 30);
		auto pane = [&](const Box& box, float radius, float tint, float shine) {
			if (!contrast)
				canvas.Shadow(box, radius, 22, 56, light ? 0x1c000000 : 0x4d000000);
			Glass(canvas, box, radius, contrast ? kInk2 : light ? ui::SetAlpha(0xffffffff, tint) : ui::SetAlpha(kInk1, tint), shine);
		};

		// -- the pages, side by side: the open one large where the column crosses them ----------------------
		int firstApp = -1;
		for (int i = 0; i < (int)pages.size() && firstApp < 0; i++)
			if (pages[i].app)
				firstApp = i;
		auto pageX = [&](int i) { return i * kCatStep + (firstApp > 0 && i >= firstApp ? kAppGap : 0); };
		m_acrossPage.target = pageX(page);
		m_acrossPage.omega = still ? 60.0f : 15.0f;
		m_acrossPage.damping = still ? 1.0f : 0.86f;
		if (appear < 1)
			m_acrossPage.Snap(m_acrossPage.target);
		m_acrossPage.Update(m_dt);
		if (firstApp > 0)
		{
			// the pages the same on every system past a line: Playtendeux's own
			const float lx = kCatX + (pageX(firstApp - 1) + pageX(firstApp)) * 0.5f - m_acrossPage.value;
			canvas.Rect({lx, kCatY - 34, 1.5f, 68}, 0, ui::SetAlpha(kText, light ? 0.18f : 0.16f));
		}
		for (int i = 0; i < (int)pages.size(); i++)
		{
			const float cx = kCatX + pageX(i) - m_acrossPage.value;
			if (cx < -80 || cx > 2000)
				continue;
			const float away = std::fabs(cx - kCatX) / kCatStep, near = std::clamp(1 - away, 0.0f, 1.0f);
			const float size = 44 + 36 * near;
			if (i != page && !sub && !open)
				Target({cx - kCatStep * 0.45f, kCatY - 44, kCatStep * 0.9f, 88}, 20, false, [this] { m_onBar = false; }, i > page ? Button::Right : Button::Left, std::abs(i - page));
			if (near > 0.01f && !contrast)
				canvas.RadialGradient({cx - 90, kCatY - 90, 180, 180}, 0, ui::SetAlpha(accent, (light ? 0.30f : 0.45f) * near), ui::SetAlpha(accent, 0), cx,
					kCatY, 90, 90);
			const float alpha = i == page ? 1.0f : std::clamp(0.9f - 0.1f * away, 0.3f, 0.9f);
			canvas.Draw(pages[i].icon, {cx - size * 0.5f, kCatY - size * 0.5f, size, size}, ui::WithAlpha(near > 0.5f ? kText : Secondary(), alpha));
		}
		// the open page's name under it (a › page's, its own)
		{
			// (each page's name goes with its icon, so the name under the focus is always the icon's over it)
			const SettingsPage& current = pages[page];
			const ui::TextStyle style = Style({26, ui::Weight::SemiBold, 1.0f});
			for (int i = 0; i < (int)pages.size(); i++)
			{
				const float cx = kCatX + pageX(i) - m_acrossPage.value, near = std::clamp(1 - std::fabs(cx - kCatX) / kCatStep * 2, 0.0f, 1.0f);
				if (near <= 0.01f)
					continue;
				const ui::TextBlock name = m_fonts.Layout(style, i == page && sub ? m_subTitle : pages[i].title, 520, 1);
				canvas.Text(name, cx - name.width * 0.5f, kCatY + 50, ui::WithAlpha(kText, near));
			}
			// above it all, to the right: whose settings these are, and what the page is for
			const float hx = kPanelX, hw = 1920 - kSafeX - hx;
			// tr: above Settings' pages: whose settings they are ({0}: Wii U, Nintendo 3DS or Nintendo DS)
			std::string head = InGameSettings() ? m_gameName : current.app ? TrF("{0} settings", "Playtendeux") : TrF("{0} settings", SystemName(m_side));
			if (sub)
				head += "  ›  " + current.title;
			canvas.Text(Style(kOverlineStyle), hx, 150, head, Kicker(), hw, 1);
			canvas.Text(Style({24, ui::Weight::Regular, 1.4f}), hx, 184, sub ? m_subLine : current.subtitle, Secondary(), hw, 2);
		}

		// -- the column: the open page's rows, crossing the pages -----------------------------------------
		const std::string side = std::string(SideName(m_side)) + "/", shown = side + m_page + "/" + m_subPage;
		const int level = sub ? 1 + (int)m_subParents.size() : 0;
		if (shown != m_acrossShown)
		{
			// another side (a bumper, the touchpad): the side's Library showed a moment as it started, and had
			// the focus. Settings is open again on it, so the focus is where it was, not gliding back from there
			if (!m_acrossShown.empty() && m_acrossShown.compare(0, side.size(), side) != 0)
				m_ringShown = false;
			// another page: the column slides in from the side it was asked from, deeper from the right
			const int was = m_acrossLevel;
			m_acrossDepth.Snap(m_acrossShown.empty() || appear < 1 ? 0.0f : level > was ? 1.0f : level < was ? -1.0f : 0.5f * (m_acrossPageWas < page ? 1 : -1));
			m_acrossRow.Snap((float)m_settingRow);
			m_acrossShown = shown;
			m_acrossLevel = level;
			m_acrossPageWas = page;
		}
		m_acrossDepth.target = 0;
		m_acrossDepth.omega = still ? 60.0f : 16.0f;
		m_acrossDepth.Update(m_dt);
		m_acrossRow.target = (float)m_settingRow;
		m_acrossRow.omega = still ? 60.0f : 18.0f;
		m_acrossRow.damping = still ? 1.0f : 0.9f;
		m_acrossRow.Update(m_dt);
		const float slide = m_acrossDepth.value;
		// where the focus is: a pane under the page's name the rows glide through
		const float grow = Style(kBodyStyle).size / kBodyStyle.size;
		const Box pill{kCatX - 56, kFocusTop - 4, kColumnRight - (kCatX - 56), kFocusH * grow};
		if (!rows.empty())
		{
			if (!contrast)
				canvas.Glow(pill, 24, 26, ui::SetAlpha(accent, open ? 0.10f : light ? 0.20f : 0.26f));
			pane(pill, 24, light ? 0.55f : 0.42f, 1.0f);
			canvas.Rect(pill, 24, ui::SetAlpha(accent, open ? 0.06f : light ? 0.12f : 0.18f));
			if (!open)
			{
				canvas.Ring(pill, 24, 2.0f, ui::SetAlpha(accent, 0.85f));
				if (focused && focused->kind == Row::Kind::Hold)
					HoldRing(canvas, pill, m_holdProgress);
				Focus(pill, 24);
			}
		}
		canvas.PushClip({0, InGameSettings() ? 80.0f : 128.0f, 1920, kPanelBottom + 12 - (InGameSettings() ? 80.0f : 128.0f)});
		canvas.PushOffset(slide * 160, 0);
		canvas.PushAlpha(1 - std::min(1.0f, std::fabs(slide)) * 0.85f);
		const ui::TextStyle labelStyle = Style(kBodyStyle), valueStyle = Style(kCaptionStyle);
		ui::TextStyle focusStyle = Style({kBodyStyle.size, ui::Weight::SemiBold, kBodyStyle.lineHeight});
		for (int i = 0; i < (int)rows.size(); i++)
		{
			const Row& row = rows[i];
			const float d = i - m_acrossRow.value;
			const float y = RowTop(d, grow);
			if (y < 40 || y > kPanelBottom + 40)
				continue;
			// how far into its focused look: the words spread to the pane's height as it arrives
			const float mix = std::clamp(1 - std::fabs(d), 0.0f, 1.0f);
			// those before it fade above the pages
			float alpha = d >= 0 ? 1.0f : d >= -1 ? 1 + 0.38f * d : std::max(0.0f, 0.62f + 0.32f * (d + 1));
			alpha *= std::clamp((kPanelBottom + 10 - y) / 80, 0.0f, 1.0f) * (row.dimmed ? 0.5f : 1.0f);
			if (alpha <= 0.01f)
				continue;
			canvas.PushAlpha(alpha);
			const bool focus = i == m_settingRow;
			if (alpha > 0.3f)
				Target({kCatX - 56, y, kColumnRight - (kCatX - 56), RowTop(d + 1, grow) - y}, 24, focus, [this, i] { m_onBar = m_acrossOpen = false, m_settingRow = i; });
			// its label, its value under it, and (the focus) its line of help: the glyph beside the first two
			const ui::TextBlock label = m_fonts.Layout(focus ? focusStyle : labelStyle, row.label, kColumnRight - 24 - kTextX, 1);
			const std::string value = ValueOf(row);
			const float lineH = valueStyle.size * valueStyle.lineHeight;
			const float labelY = y + (6 + 12 * mix) * grow, valueY = labelY + label.height - 2;
			const float glyphY = value.empty() ? labelY + label.height * 0.5f : (labelY + valueY + lineH) * 0.5f;
			const uint32_t ink = focus ? kText : Secondary();
			// its glyph: its control in small (a switch, a track, pips), else what Cross does with it
			const float gx = kCatX - 32;
			if (row.icon)
				canvas.Image(row.icon, {kCatX - 24, glyphY - 24, 48, 48}, 6);
			else
				switch (row.kind)
				{
				case Row::Kind::Toggle: DrawToggle(canvas, gx, glyphY - 18, row.on, focus); break;
				case Row::Kind::Slider:
				{
					canvas.Rect({gx + 4, glyphY - 3, 56, 6}, 3, Wash(0.18f));
					canvas.Rect({gx + 4, glyphY - 3, 56 * row.fraction, 6}, 3, accent);
					canvas.Rect({gx + 4 + 56 * row.fraction - 8, glyphY - 8, 16, 16}, 8, 0xffffffff);
					break;
				}
				case Row::Kind::Stepper:
				{
					const int count = std::max(1, (int)row.options.size());
					const float pip = std::min(10.0f, (64 - 3.0f * (count - 1)) / count);
					float x = kCatX - (count * (pip + 3) - 3) * 0.5f;
					for (int p = 0; p < count; p++, x += pip + 3)
						canvas.Rect({x, glyphY - (p == row.index ? 9.0f : 5.0f), pip, p == row.index ? 18.0f : 10.0f}, 3,
							p <= row.index ? (p == row.index ? accent : ui::SetAlpha(accent, 0.45f)) : Wash(0.18f));
					break;
				}
				case Row::Kind::Hold:
					// a button to hold down: a ring round a dot
					canvas.Ring({kCatX - 20, glyphY - 20, 40, 40}, 20, 2.5f, focus ? accent : ink);
					canvas.Rect({kCatX - 7, glyphY - 7, 14, 14}, 7, focus ? accent : ink);
					break;
				default:
				{
					// a › page: a folder; something Cross does or opens: an arrow on; values: their list
					const Icon icon = !row.opens.empty()								? Icon::Folder :
						row.kind == Row::Kind::Link || row.kind == Row::Kind::Action ? Icon::ChevronRight :
																						  Icon::UpDown;
					canvas.Draw(icon, {kCatX - 16, glyphY - 16, 32, 32}, focus ? accent : ink);
				}
				}
			canvas.Text(label, kTextX, labelY, kText);
			// game settings: whether it is the side's (Default) or the game's own (a › row: any of its page's)
			if (InGameSettings() && (!row.setting.empty() || !row.opens.empty()))
				Chip(canvas, kTextX + label.width + 14, labelY + label.height * 0.5f - 15, row.fromSide ? Tr("Default") : Tr("This game"), row.fromSide ? "" : "good",
					30);
			if (!value.empty())
				canvas.Text(valueStyle, kTextX, valueY, value, focus ? ui::Mix(accent, kText, light ? 0.35f : 0.45f) : Tertiary(), kColumnRight - 24 - kTextX, 1);
			if (focus && mix > 0.01f && !row.description.empty())
			{
				canvas.PushAlpha(mix * mix);
				canvas.Text(valueStyle, kTextX, (value.empty() ? valueY : valueY + lineH) + 4, row.description, Secondary(), kColumnRight - 24 - kTextX, 1);
				canvas.PopAlpha();
			}
			canvas.PopAlpha();
		}
		canvas.PopAlpha();
		canvas.PopOffset();
		canvas.PopClip();

		// -- beside it: the row's values while their list is open, else the page's card, else its help -------
		const Box panel{kPanelX, kPanelTop, 1920 - kSafeX - kPanelX, kPanelBottom - kPanelTop};
		const std::string& shownPage = sub ? m_subPage : m_page;
		const std::string panelText = PanelText(shownPage);
		auto lines = [&](float height, const ui::TextStyle& style) { return std::max(1, (int)(height / (style.size * style.lineHeight))); };
		if (rows.empty())
		{
			// a page of words alone (About, Play time): them, where the rows would be; About's support card
			// beside them
			float textW = 1920 - kSafeX - (kCatX - 40);
			if (m_page == "about")
			{
				const float cardW = 380;
				DrawSupport(canvas, {1920 - kSafeX - cardW, kFocusTop, cardW, std::min(kPanelBottom - kFocusTop, 540.0f)});
				textW -= cardW + 48;
			}
			if (!panelText.empty())
			{
				const ui::TextStyle style = Style({20, ui::Weight::Regular, 1.45f});
				canvas.Text(style, kCatX - 40, kFocusTop, panelText, Secondary(), textW, lines(kPanelBottom - kFocusTop, style));
			}
		}
		else if (open)
		{
			pane(panel, 30, light ? 0.55f : 0.42f, 1.0f);
			AcrossList(canvas, *focused, panel);
		}
		else if (shownPage == "remote" && m_settings.remoteScreen && !InGameSettings())
			DrawRemoteScreen(canvas, {panel.x, panel.y, panel.w, 372});
		else if (m_page == "about")
		{
			const float cardW = 330;
			DrawSupport(canvas, {panel.Right() - cardW, panel.y, cardW, std::min(panel.h, 540.0f)});
			if (!panelText.empty())
			{
				const ui::TextStyle small = Style({20, ui::Weight::Regular, 1.45f});
				canvas.Text(small, panel.x, panel.y + 8, panelText, Secondary(), panel.w - cardW - 32, lines(panel.h - 8, small));
			}
		}
		else if (focused)
		{
			// the row's help, on glass; under it, the page's own words when it has some
			const float pad = 36, w = panel.w - 2 * pad;
			const ui::TextStyle helpStyle = Style({20, ui::Weight::Regular, 1.45f});
			const std::string help = focused->help.empty() ? focused->description : focused->help;
			const ui::TextBlock title = m_fonts.Layout(Style(kOverlineStyle), focused->label, w, 1);
			const ui::TextBlock text = m_fonts.Layout(helpStyle, help, w, std::min(9, lines(panel.h - 2 * pad - 40, helpStyle)));
			const float cardH = std::min(panel.h, pad + title.height + 16 + text.height + pad);
			pane({panel.x, panel.y, panel.w, cardH}, 30, light ? 0.46f : 0.34f, 0.9f);
			canvas.Text(title, panel.x + pad, panel.y + pad, Tertiary());
			canvas.Text(text, panel.x + pad, panel.y + pad + title.height + 16, Secondary());
			const float under = panel.y + cardH + 26;
			if (!panelText.empty() && under < kPanelBottom - 30)
				canvas.Text(Style({20, ui::Weight::Regular, 1.45f}), panel.x + 8, under, panelText, Tertiary(), panel.w - 16,
					lines(kPanelBottom - under, Style({20, ui::Weight::Regular, 1.45f})));
		}
		canvas.PopOffset();
		canvas.PopAlpha();
	}
}
