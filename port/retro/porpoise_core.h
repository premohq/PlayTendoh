// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendoh: GameCube and Wii games in the app's own process. Porpoise X built as a core file (its
// tools/build-core.sh) stands beside its program in retro/porpoise; it is loaded for a game and unloaded
// after it (ps5/core_loader.h), so the library comes back without the app starting over. Where this copy
// has no such file, or one of another version, its program starts as it always has (launch.h).
#pragma once

#include <cstdint>
#include <string>

namespace ps5porpoise
{
	// What the app is to the core while it runs: the console's in main_ps5.cpp, a test's own on a PC
	struct CoreHost
	{
		void (*log)(const std::string& line);
		// the controllers are the core's from here, and the app's again
		void (*take)();
		void (*giveBack)();
		// the TV's output as the driver has it open, or -1
		int (*videoOut)();
		// the game's first picture is on screen
		void (*firstPicture)();
	};

	enum class Played
	{
		NoCore, // nothing was loaded: its program can start instead
		Ended,	// back from the game, or from Porpoise's own menus
		Failed, // it did not start: error says why, for the launcher
	};

	// Whether the side's games play by the core file in this copy
	bool HasCore(int side);
	// A game, or Porpoise's own menus with no game. Returns when the player is back from it.
	Played PlayInApp(int side, const std::string& rom, const CoreHost& host, std::string& error);
}
