// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: the arithmetic of sticks and gyros, for pad.cpp. With nothing of SDL's in it, so that
// tools/tests/test-pc-motion.cpp can try it alone. Turns are in radians a second about the axes a DualSense
// has, held level: x to the right (up tilts its far edge up), y up (left turns it left), z toward the player.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace pcapp
{
	// A gyro without its drift: lying still it should read nothing, and what it reads instead is taken off. It is
	// learnt whenever the controller has not moved for a second, on a table or in resting hands, so there is
	// nothing for the player to calibrate; a slow turn is not stillness, its speed is
	class Drift
	{
	public:
		void Correct(float gyro[3], const float accel[3], float seconds)
		{
			constexpr float kSteady = 0.03f, kSteadyG = 0.02f; // how far a still sample strays from the ones before it
			constexpr float kMost = 0.12f;					   // more than this is a turn, however even
			constexpr float kStill = 1.0f;
			bool steady = seconds > 0 && seconds < 0.25f;
			for (int i = 0; i < 3; i++)
				steady &= std::fabs(gyro[i] - m_mean[i]) < kSteady && std::fabs(accel[i] - m_accel[i]) < kSteadyG && std::fabs(gyro[i]) < kMost;
			const float follow = steady ? std::min(seconds * 4, 1.0f) : 1.0f;
			for (int i = 0; i < 3; i++)
			{
				m_mean[i] += (gyro[i] - m_mean[i]) * follow;
				m_accel[i] += (accel[i] - m_accel[i]) * follow;
			}
			if (seconds > 0)
				m_still = steady ? m_still + seconds : 0;
			if (m_still >= kStill)
				std::copy(m_mean, m_mean + 3, m_drift);
			for (int i = 0; i < 3; i++)
				gyro[i] -= m_drift[i];
		}

	private:
		float m_mean[3]{}, m_accel[3]{}, m_drift[3]{};
		float m_still = 0; // seconds without moving
	};

	// The mouse as a controller turned in the hands, for a game that asks for one and a player whose has no gyro.
	// While held, a movement across turns it left or right and one along tilts it, and gravity follows; let go,
	// it lies level again
	class MouseTurn
	{
	public:
		void Move(float across, float along) { m_across += across, m_along += along; }
		void Read(bool held, float seconds, float gyro[3], float accel[3])
		{
			constexpr float kPixel = 0.0025f, kMostTilt = 1.4f; // radians
			const float across = std::exchange(m_across, 0.0f) * kPixel, along = std::exchange(m_along, 0.0f) * kPixel;
			gyro[0] = gyro[1] = gyro[2] = 0;
			if (!held)
				m_tilt = 0;
			else if (seconds > 0)
			{
				const float tilt = std::clamp(m_tilt - along, -kMostTilt, kMostTilt);
				gyro[0] = (tilt - m_tilt) / seconds;
				gyro[1] = -across / seconds;
				m_tilt = tilt;
			}
			accel[0] = 0, accel[1] = std::cos(m_tilt), accel[2] = -std::sin(m_tilt); // up, as the controller lies
		}

	private:
		float m_across = 0, m_along = 0, m_tilt = 0;
	};

	// A stick (0 to 255, 128 in the middle) at rest within the deadzone, and all of its way beyond it
	inline void Deadzone(uint8_t& x, uint8_t& y, int percent)
	{
		const float dx = (x - 128) / 127.0f, dy = (y - 128) / 127.0f, far = std::hypot(dx, dy), dead = percent / 100.0f;
		if (percent <= 0)
			return;
		const float scale = far <= dead ? 0 : std::min((far - dead) / (1 - dead), 1.0f) / far;
		x = (uint8_t)std::clamp(std::lround(128 + dx * scale * 127), 0L, 255L);
		y = (uint8_t)std::clamp(std::lround(128 + dy * scale * 127), 0L, 255L);
	}

	// A turn added to the right stick: 100 percent is all of the stick's way at half a turn a second. A slow turn
	// starts past the deadzone games have, so that it aims at once
	inline void TurnToStick(const float gyro[3], int percent, bool invert, uint8_t& x, uint8_t& y)
	{
		constexpr float kWhole = 3.1416f, kLeast = 0.03f, kPast = 0.16f;
		const float across = -gyro[1], along = invert ? gyro[0] : -gyro[0], turn = std::hypot(across, along);
		if (turn < kLeast)
			return;
		const float push = std::min(kPast + turn / kWhole * percent / 100.0f, 1.0f) / turn;
		x = (uint8_t)std::clamp(std::lround(x + across * push * 127), 0L, 255L);
		y = (uint8_t)std::clamp(std::lround(y + along * push * 127), 0L, 255L);
	}
}
