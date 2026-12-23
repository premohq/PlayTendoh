// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: an emulator built as a core file (retro/runtime/playtendeux_core.h) played in the app's own
// process: loaded for a game (core_loader.h), run on this thread, and unloaded after it, with what it changed
// in the process put back. Porpoise (retro/porpoise_core.h) and Eden (eden/eden_core.h) are played so.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace ps5cores
{
	// What the app is to a core while it runs: the console's in main_ps5.cpp, a test's own on a PC
	struct Host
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
		Ended,	// back from the game, or from the emulator's own menus
		Failed, // it did not start: error says why, for the launcher
	};

	struct Core
	{
		std::string name;	 // the emulator's, for the boot log
		std::string file;	 // the core file
		std::string program; // the program's name it is given, as the program it stands in for has it
		std::vector<std::string> arguments;
		std::vector<std::pair<std::string, std::string>> environment; // read as the file loads too
	};

	// Returns when the player is back from it. error: why it Failed, the core's own words (English), or
	// empty when it had none
	Played Play(const Core& core, const Host& host, std::string& error);
}
