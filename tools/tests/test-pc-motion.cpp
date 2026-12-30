// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// The PC's sticks and gyros (pc/src/motion.h): drift learnt when still and never from a turn, the mouse as a
// controller turned in the hands, and a turn as the right stick.
#include "../../pc/src/motion.h"

#include <cstdio>
#include <cstdlib>

using namespace pcapp;

namespace
{
	int s_failed = 0;
	void Check(bool right, const char* what)
	{
		std::printf("%s: %s\n", right ? "ok" : "FAIL", what);
		s_failed += !right;
	}
	constexpr float kStep = 1.0f / 250;
	const float kFlat[3] = {0, 1, 0};
}

int main()
{
	{
		Drift drift;
		float last = 1;
		for (int i = 0; i < 1000; i++)
		{
			// a sensor that reads 0.05 radians a second at rest, with some noise
			float gyro[3] = {0.05f + (i % 3 - 1) * 0.004f, -0.02f, 0.01f};
			drift.Correct(gyro, kFlat, kStep);
			last = std::fabs(gyro[0]) + std::fabs(gyro[1]) + std::fabs(gyro[2]);
		}
		Check(last < 0.01f, "drift at rest is taken off");
		float turn[3] = {0.05f, 1.0f, 0.01f};
		drift.Correct(turn, kFlat, kStep);
		Check(std::fabs(turn[1] - 1.02f) < 0.005f, "a turn after it is whole, its drift alone gone");
	}
	{
		Drift drift;
		float gyro[3];
		for (int i = 0; i < 2500; i++)
		{
			gyro[0] = 0, gyro[1] = 0.5f, gyro[2] = 0;
			drift.Correct(gyro, kFlat, kStep);
		}
		Check(gyro[1] == 0.5f, "an even turn of ten seconds is not taken for drift");
	}
	{
		Drift drift;
		float gyro[3] = {0.05f, 0, 0};
		for (int i = 0; i < 100; i++) // less than a second
		{
			gyro[0] = 0.05f;
			drift.Correct(gyro, kFlat, kStep);
		}
		Check(gyro[0] == 0.05f, "nothing is learnt before a second of rest");
	}
	{
		MouseTurn mouse;
		float gyro[3], accel[3], turned = 0, tilted = 0;
		for (int i = 0; i < 100; i++)
		{
			mouse.Move(4, -2);
			mouse.Read(true, 0.01f, gyro, accel);
			turned += gyro[1] * 0.01f, tilted += gyro[0] * 0.01f;
		}
		Check(std::fabs(turned + 1.0f) < 0.001f, "the mouse to the right turns the controller right");
		Check(std::fabs(tilted - 0.5f) < 0.001f, "and forward tilts its far edge up");
		Check(std::fabs(std::hypot(accel[1], accel[2]) - 1) < 0.001f && std::fabs(accel[2] + std::sin(0.5f)) < 0.001f, "gravity follows the tilt");
		mouse.Move(50, 50);
		mouse.Read(false, 0.01f, gyro, accel);
		Check(gyro[0] == 0 && gyro[1] == 0 && accel[1] == 1, "let go, it is level and still");
		mouse.Read(true, 0.01f, gyro, accel);
		Check(gyro[0] == 0 && gyro[1] == 0, "and what moved meanwhile is forgotten");
	}
	{
		uint8_t x = 134, y = 124;
		Deadzone(x, y, 10);
		Check(x == 128 && y == 128, "a stick near the middle rests");
		x = 255, y = 128;
		Deadzone(x, y, 10);
		Check(x == 255 && y == 128, "all the way is still all the way");
		x = 200, y = 60;
		const uint8_t wasX = x, wasY = y;
		Deadzone(x, y, 0);
		Check(x == wasX && y == wasY, "no deadzone changes nothing");
	}
	{
		uint8_t x = 128, y = 128;
		const float still[3] = {0.01f, -0.01f, 0.5f};
		TurnToStick(still, 100, false, x, y);
		Check(x == 128 && y == 128, "a trembling hand, or a roll, moves nothing");
		const float right[3] = {0, -0.1f, 0};
		TurnToStick(right, 100, false, x, y);
		Check(x > 145 && y == 128, "a slow turn to the right is past a game's deadzone");
		x = y = 128;
		const float up[3] = {10, 0, 0};
		TurnToStick(up, 100, false, x, y);
		Check(x == 128 && y <= 1, "a fast tilt up is all the way up");
		x = y = 128;
		TurnToStick(up, 100, true, x, y);
		Check(y == 255, "or down, inverted");
	}
	return s_failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
