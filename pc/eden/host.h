// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: what the app is to Eden (the Switch) while it plays a game. Eden is a library of its own
// (pc/eden/CMakeLists.txt), as on the PS5 it is a core file: its names are Azahar's, which the app has in it. It draws
// in the app's window and has the app's controllers; its sound is its own. Its folders are the environment's, set
// before it is loaded: PLAYTENDEUX_EDEN_ROOT (the player's data), PLAYTENDEUX_EDEN_APP (the app's files),
// PLAYTENDEUX_EDEN_FOLDER (Eden's own) and PLAYTENDEUX_EDEN_FIRMWARE. One header on both sides (pc/src/eden.cpp has the
// app's); a change to it raises the version.
#pragma once

#include <cstdint>

constexpr uint32_t kEdenHostVersion = 1;

// The window as the system has it: a HWND; an X11 display and window; a Wayland display and surface
struct EdenWindow
{
	enum Kind : uint32_t
	{
		Windows,
		X11,
		Wayland,
	} kind;
	void* display;
	void* surface;
};

struct EdenHost
{
	uint32_t version;
	void (*log)(const char* line);
	// The window: its events for a while, on the main thread; false once it was closed. The size is 0 x 0 while minimized
	bool (*wait)(uint32_t microseconds);
	void (*size)(uint32_t* width, uint32_t* height);
	bool (*window)(EdenWindow* window);
	int32_t (*language)();			// the system's, as the PS5 numbers them, or -1
	const char* const* (*prompts)(); // the buttons of the controller in hand (platform::ButtonPrompts), or null
	// The controllers: the PS5's own calls, answered by the app (pc/src/pad.cpp)
	int32_t (*users)(int32_t* four);
	int32_t (*padRead)(int32_t user, void* sample); // 120 bytes; 0, or negative: that controller is gone
	void (*padShake)(int32_t user, uint8_t large, uint8_t small);
	// The mouse on the game's screen, where touchScreen says it is in the window: true while it is held, with where, 0 to 1
	void (*touchScreen)(float left, float top, float width, float height);
	bool (*touch)(float* x, float* y);
};

// Exported by the library. Run: a game, from its loading screen to its end, on the main thread, with
// ps5eden::GameArguments' words; what became of it is in the same result file the PS5's leaves (port/eden/ingame.h).
// 0: it ended; 1: it did not start, and Error says why. Games follow one another in one process.
extern "C"
{
	typedef uint32_t (*EdenVersion)();
	typedef int (*EdenRun)(const EdenHost* host, int argc, const char* const* argv);
	typedef const char* (*EdenError)();
}
