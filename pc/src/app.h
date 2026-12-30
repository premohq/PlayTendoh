// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux on a PC or a Mac (docs/DESKTOP.md): what pc/src's files share. The app's code talks
// to the console through port/ps5's calls and a few of the PS5's own (sceAudioOut*, scePad*,
// sceKernel*); on the desktop each is answered here, with SDL3, and the code above is the same as the
// console's. Nothing here is built into the PS5's app.
#pragma once

#include <SDL3/SDL.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace pcapp
{
	// SDL, its window (the launcher's and the games' alike, one at a time on it) and its first look at the
	// gamepads. fullscreen: the desktop's whole screen; else a window of width x height
	bool Start(bool fullscreen, int width, int height, std::string& error);
	void Finish();
	// The process ended there and then: what is to be kept is saved, and nothing waits for the emulators' threads
	[[noreturn]] void End();
	SDL_Window* Window();
	// The window's events, as each frame begins: false once it is closed (the app then ends)
	bool PumpEvents();
	bool Closed();
	// The window's size in pixels now; 0 x 0 while it is minimized
	void SizeInPixels(uint32_t& width, uint32_t& height);
	// The same as the last turn of the window's events found it, for a thread of a game's
	void LastSize(uint32_t& width, uint32_t& height);
	// Where the mouse is in the window, in pixels, while its left button is held: any thread's
	bool MouseHeld(float& x, float& y);
	// platform::TouchScreenAt, and what it asks the mouse for (touch.cpp)
	void SetTouchScreen(float left, float top, float width, float height, int turns);
	// The window as it is (its place, its size, full screen), as the command line takes them
	std::vector<std::string> WindowArguments();
	void Place(int x, int y); // and the place given back

	// The mouse since the last frame, in the launcher's 1920 x 1080 layout (window.cpp), and what was typed while
	// SetTyping has the keyboard typing: UTF-8, a deletion as \b, Enter as \r and Esc as \x1b
	struct Pointer
	{
		float x = 0, y = 0;
		bool here = false; // over the picture, and seen (it hides when it has not moved for a while)
		bool moved = false, clicked = false, down = false, back = false;
		int wheel = 0; // notches, up and left above 0
		std::string typed;
	};
	Pointer TakePointer();
	// The pointer as a hand, over what can be clicked
	void ShowHand(bool hand);
	void SetTyping(bool typing);
	bool Typing();

	// Whether a script takes pictures of the frames (script.cpp): a debug build's
	bool Grabs();
#ifdef PLAYTENDEUX_DEBUG
	void Script(); // a frame of the test script (script.cpp)
	extern uint32_t s_scriptButtons;
#endif

	// the keyboard as player 1's DualSense, alone or beside player 1's pad (pc/src/pad.cpp's keys)
	uint32_t KeyboardButtons(uint8_t sticks[4], uint8_t triggers[2]);
	// The buttons' names in the PC's own words (pc/lang), a set for each of ps5pad::Labels (ps5lang::SetButtonNames)
	std::vector<std::vector<std::pair<std::string, std::string>>> ButtonNames();
	void NameButtons(); // and which of them the words use now: each frame of the launcher's, each turn of a game's
	// A game runs (main.cpp, around it): Esc opens its menu rather than going back
	void SetInGame(bool inGame);
	bool InGame();
	// The classics' library a game played on, once it has ended: the next game starts it afresh (cores.cpp)
	void LetGoOfCore();
	void ForgetNotices(); // the game's messages still up as it ended (system.cpp)

	// The mouse in a game while its right button is held: how far it moved since the last time (window.cpp)
	bool Turning();
	void TakeTurn(float& across, float& along);
	// A key for a button is waited for (own_settings.cpp): the next one pressed is it, and nothing else
	bool ChoosingKey();
	void KeyChosen(int scancode);

	// Where the app keeps everything (paths.cpp): PlayTendeux in the player's home folder, the folder
	// PLAYTENDEUX_HOME names, or a "PlayTendeux data" folder beside the program (a copy to carry)
	std::string DataFolder();
	// The program's own folder (its assets/ beside it)
	std::string ProgramFolder();
	// The program started again with these arguments (windows.cpp, system.cpp): it waits for this one to end
	bool StartAgain(const std::vector<std::string>& arguments);
	void WaitFor(const std::string& process);
	// The app told to the system before its window opens (windows.cpp: the taskbar's group)
	void Introduce();
	// A Windows drive's name as Explorer has it, "Data (D:)"; empty for any other path (windows.cpp)
	std::string VolumeLabel(const std::string& path);
}
