// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: the right stick as a touch screen's stylus, on the DS and the 3DS. Pushed, it touches the
// bottom screen's middle, then drags that touch as far as it is pushed, for as long as it is; let go, the
// touch lifts (Metroid Prime Hunters aims by such drags).
#pragma once

#include <algorithm>
#include <chrono>
#include <cmath>

namespace ps5emu
{
	class StylusStick
	{
	public:
		// Once a frame: whether the stick holds a touch, and the cursor where it has dragged it (0 to 1, y down).
		// The stick from -1 to 1, up positive; shape: the screen's width over its height, as the TV shows it
		bool Update(float stickX, float stickY, float shape, std::chrono::steady_clock::time_point now, float& cursorX, float& cursorY);
		// The next push starts from the middle
		void Release();

	private:
		static constexpr float kRest = 0.25f;		// a stick nearer the middle than this is let go of
		static constexpr float kSpeed = 1.5f;		// the screen's width a second, at the stick's full travel
		static constexpr float kMaxSeconds = 0.1f; // a long frame drags no further than this

		bool m_held = false;
		std::chrono::steady_clock::time_point m_last = {};
	};

	inline bool StylusStick::Update(float stickX, float stickY, float shape, std::chrono::steady_clock::time_point now, float& cursorX, float& cursorY)
	{
		const float seconds = std::chrono::duration<float>(now - m_last).count();
		m_last = now;

		if (std::hypot(stickX, stickY) < kRest)
		{
			m_held = false;
			return false;
		}

		if (!m_held)
		{
			m_held = true;
			cursorX = 0.5f;
			cursorY = 0.5f;
			return true;
		}

		const float dt = std::min(seconds, kMaxSeconds);
		cursorX = std::clamp(cursorX + stickX * kSpeed * dt, 0.0f, 1.0f);
		cursorY = std::clamp(cursorY - stickY * kSpeed * dt * shape, 0.0f, 1.0f);
		return true;
	}

	inline void StylusStick::Release()
	{
		m_held = false;
	}
}
