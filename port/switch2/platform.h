// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux on the Switch 2 (docs/SWITCH2.md): what port/switch2's files share, as port/desktop's
// platform.h is the desktop's. The app's code talks to the console through port/ps5's calls and a few of
// the PS5's own (sceAudioOut*, scePad*, sceKernel*); on the Switch 2 each is answered here, with libounce
// (libnx for the Switch 2) and OunceVK, and the code above is the same as the console's. Nothing here is
// built into the PS5's app.
#pragma once

#include <cstdint>
#include <string>

namespace ps5switch2
{
	// The app as homebrew: its RomFS (the assets), the console's services it asks of. Finish gives them back
	bool Start(std::string& error);
	void Finish();
	// The console's messages (HOME, sleep, closing the app), as each frame begins: false once it asks the
	// app to end
	bool PumpEvents();
	// The program's own folder: its RomFS, with assets/ in it (switch2/CMakeLists.txt)
	std::string ProgramFolder();
	// The console's firmware, "21.0.0"
	std::string Firmware();

	// Asks the console to start one of its own games (installed.cpp): it starts once the app has ended. False,
	// with the console's error code ("2016-0123"), when the console will not
	bool StartGame(uint64_t titleId, std::string& error);
}
