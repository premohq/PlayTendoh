// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: Christmas mode (Settings > Launcher): snow falling and a string of lights along the top, in the
// launcher (frontend/shell/festive.cpp), on the loading screens and over the in-game menus (menu_canvas.h). Here:
// when it is on, and where each light and flake is at a time, on the 1920x1080 layout, so the launcher's kit and
// the menus' ImGui draw the same ones. Nothing of it is kept: each is worked out from its number and the time.

#pragma once

#include <cmath>
#include <ctime>

namespace ps5festive
{
	// ui.festive: Automatic is on from December 1 to January 6, by the console's clock
	enum Setting
	{
		kAutomatic,
		kOn,
		kOff,
	};
	constexpr bool InSeason(int month, int day) { return month == 12 || (month == 1 && day <= 6); }
	constexpr bool Decide(int setting, int month, int day) { return setting == kOn || (setting == kAutomatic && InSeason(month, day)); }

	inline bool s_on = false;	 // as the launcher's settings and the day have it (frontend/look.h)
	inline bool s_still = false; // Reduce motion: the lights lit, the snow where it is

	inline void Set(int setting, bool still)
	{
		const std::time_t now = std::time(nullptr);
		std::tm local{};
		const bool known = localtime_r(&now, &local) != nullptr;
		s_on = known ? Decide(setting, local.tm_mon + 1, local.tm_mday) : setting == kOn;
		s_still = still;
	}

	// Both as a number, for the programs that have them from the session the launcher leaves (Eden's, Porpoise's)
	inline int Session() { return !s_on ? 0 : s_still ? 2 : 1; }
	inline void FromSession(int value)
	{
		s_on = value > 0;
		s_still = value == 2;
	}

	// The string of lights: a wire hung from the top edge, every kSpan, four bulbs to a span
	constexpr float kSpan = 240, kSag = 13, kBulbStep = 60;
	constexpr int kBulbs = 32, kBulbColours = 4;
	inline float WireY(float x)
	{
		const float along = std::fmod(x, kSpan) / kSpan;
		return 2 + 4 * kSag * along * (1 - along);
	}
	struct Bulb
	{
		float x, y; // where it hangs from the wire
		int colour; // of the festive tokens: red, gold, green, blue
		float light; // how bright, 0 to 1
	};
	inline Bulb BulbAt(int i, float time)
	{
		const float x = kBulbStep / 2 + i * kBulbStep;
		return {x, WireY(x), i % kBulbColours, s_still ? 1.0f : 0.62f + 0.38f * std::sin(time * 1.4f + i * 2.4f)};
	}

	// The snow: flakes at three depths, the nearer the larger and faster, a few of them six-armed
	constexpr int kFlakes = 72;
	struct Flake
	{
		float x, y, size, alpha;
		bool crystal;
		float turn; // a crystal's, in radians
	};
	inline Flake FlakeAt(int i, float time)
	{
		auto fraction = [](float x) { return x - std::floor(x); };
		const float a = fraction(std::sin(i * 12.9898f) * 43758.547f), b = fraction(std::sin(i * 78.233f) * 12543.21f), c = fraction(std::sin(i * 39.425f) * 24634.63f);
		const float depth = (i % 3) * 0.5f, t = s_still ? 0.0f : time;
		const bool crystal = i % 9 == 4;
		return {a * 1960 - 20 + std::sin(t * (0.3f + 0.3f * c) + i) * (14 + 18 * depth), std::fmod(t * (22 + 34 * depth + 12 * c) + b * 1140, 1140.0f) - 30,
			crystal ? 18 + 10 * c : 4 + 4 * depth + 2 * c, 0.4f + 0.4f * depth, crystal, t * (i % 2 ? 0.2f : -0.2f) + i};
	}
}
