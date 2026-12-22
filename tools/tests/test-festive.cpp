// SPDX-License-Identifier: GPL-3.0-or-later
// port/app/festive.h: the days Christmas mode is on, and its lights and snow kept on the screen
// (tools/tests/test-festive.sh)
#include "app/festive.h"

#include <cstdio>
#include <initializer_list>

namespace
{
	int s_failures = 0;

	void Check(bool ok, const char* what)
	{
		if (!ok)
		{
			std::fprintf(stderr, "FAIL: %s\n", what);
			s_failures++;
		}
	}
}

int main()
{
	using namespace ps5festive;
	Check(!Decide(kAutomatic, 11, 30) && Decide(kAutomatic, 12, 1), "Automatic starts on December 1");
	Check(Decide(kAutomatic, 12, 31) && Decide(kAutomatic, 1, 1), "Automatic stays on over the new year");
	Check(Decide(kAutomatic, 1, 6) && !Decide(kAutomatic, 1, 7), "Automatic ends after January 6");
	Check(!Decide(kAutomatic, 7, 4), "Automatic is off in the summer");
	Check(Decide(kOn, 7, 4) && !Decide(kOff, 12, 25), "On and Off are, whatever the day");

	// what the launcher leaves for the programs, read back
	for (int value = 0; value <= 2; value++)
	{
		FromSession(value);
		Check(Session() == value, "the session's number is kept");
	}

	// everything on the screen, or just past its edges, for as long as the app may be left open
	bool lights = true, snow = true, still = true;
	s_still = false;
	for (float time : {0.0f, 0.5f, 60.0f, 3600.0f, 86400.0f})
	{
		for (int i = 0; i < kBulbs; i++)
		{
			const Bulb bulb = BulbAt(i, time);
			lights &= bulb.x > 0 && bulb.x < 1920 && bulb.y >= 0 && bulb.y <= 2 + kSag && bulb.colour >= 0 && bulb.colour < kBulbColours &&
				bulb.light > 0.2f && bulb.light <= 1.0f;
		}
		for (int i = 0; i < kFlakes; i++)
		{
			const Flake flake = FlakeAt(i, time);
			snow &= flake.x > -80 && flake.x < 2000 && flake.y >= -30 && flake.y <= 1110 && flake.size > 0 && flake.alpha > 0 && flake.alpha <= 1;
		}
	}
	Check(lights, "the lights hang along the top edge");
	Check(snow, "the snow falls on the screen");
	s_still = true; // Reduce motion
	for (int i = 0; i < kFlakes; i++)
		still &= FlakeAt(i, 0).x == FlakeAt(i, 9).x && FlakeAt(i, 0).y == FlakeAt(i, 9).y;
	Check(still && BulbAt(3, 0).light == BulbAt(3, 9).light, "Reduce motion keeps it all still");

	if (s_failures == 0)
		std::puts("festive: all passed");
	return s_failures == 0 ? 0 : 1;
}
