// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux on a PC or a Mac (docs/DESKTOP.md): what port/desktop's files share. The app's code talks
// to the console through port/ps5's calls and a few of the PS5's own (sceAudioOut*, scePad*,
// sceKernel*); on the desktop each is answered here, with SDL3, and the code above is the same as the
// console's. Nothing here is built into the PS5's app.
#pragma once

#include <SDL3/SDL.h>

#include <cstdint>
#include <string>

namespace ps5desktop
{
	// SDL, its window (the launcher's and the games' alike, one at a time on it) and its first look at the
	// gamepads. fullscreen: the desktop's whole screen; else a window of width x height
	bool Start(bool fullscreen, int width, int height, std::string& error);
	void Finish();
	SDL_Window* Window();
	// The window's events, as each frame begins: false once it is closed (the app then ends)
	bool PumpEvents();
	bool Closed();
	// The window's size in pixels now; 0 x 0 while it is minimized
	void SizeInPixels(uint32_t& width, uint32_t& height);

	// the keyboard as player 1's DualSense, alone or beside player 1's pad (port/desktop/pad.cpp's keys)
	uint32_t KeyboardButtons(uint8_t sticks[4], uint8_t triggers[2]);
	// A game runs (main.cpp, around it): Esc opens its menu rather than going back
	void SetInGame(bool inGame);

	// Where the app keeps its data on this desktop: ~/.local/share/playtendeux, %APPDATA%\Playtendeux,
	// ~/Library/Application Support/Playtendeux
	std::string DataFolder();
	// The program's own folder (its assets/ beside it)
	std::string ProgramFolder();
}
