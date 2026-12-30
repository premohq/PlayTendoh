// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: what the app is to Porpoise X (GameCube and Wii) while it plays a game. Porpoise is a library of
// its own (pc/porpoise/CMakeLists.txt), as on the PS5 it is a core file, and has no window, controllers or sound but
// the app's. Its own files' folder (its assets, Dolphin and Dolphin's) is the environment's PORPOISE_APP_FOLDER, set
// before it is loaded. One header on both sides (pc/src/porpoise.cpp has the app's); a change to it raises the version.
#pragma once

#include <cstdint>

constexpr uint32_t kPorpoiseHostVersion = 2;

struct PorpoiseHost
{
	uint32_t version;
	void (*log)(const char* line);
	// The window. turn: its events, on the main thread; false once it was closed. The size is 0 x 0 while it is minimized
	bool (*turn)();
	void (*size)(uint32_t* width, uint32_t* height);
	double (*hertz)();
	void* (*vulkan)(void* instance, const char* name);			// vkGetInstanceProcAddr
	const char* const* (*vulkanExtensions)(uint32_t* count);	// an instance's, for the window
	bool (*vulkanSurface)(void* instance, uint64_t* surface); // the window's
	void (*sleep)(uint32_t microseconds);
	int32_t (*language)(); // the system's, as the PS5 numbers them, or -1
	// The controllers: the PS5's own calls, answered by the app (pc/src/pad.cpp)
	int32_t (*users)(int32_t* four);
	int32_t (*padRead)(int32_t user, void* sample); // 120 bytes; 0, or negative: that controller is gone
	void (*padShake)(int32_t user, uint8_t large, uint8_t small);
	void (*padLight)(int32_t user, uint8_t red, uint8_t green, uint8_t blue);
	const char* (*buttonName)(uint32_t button); // one of the PS5's, as the controller in hand or the keyboard calls it; empty for a PlayStation's
	// Sound: 16 bits, two channels, or one from a controller's own speaker (user not negative)
	int32_t (*soundOpen)(int32_t user, uint32_t grain, uint32_t rate);
	int32_t (*soundOut)(int32_t port, const void* samples);
	void (*soundClose)(int32_t port);
	// The microphone, one channel: a port or negative; the samples read, fewer when there are none
	int32_t (*micOpen)(uint32_t grain, uint32_t rate);
	int32_t (*micRead)(int32_t port, void* samples);
	void (*micClose)(int32_t port);
};

// Exported by the library. Run: a game, from its loading screen to its end, on the main thread, with the program's own
// arguments (--rom, --ecam-return); the working folder is the player's folder of it, which the app sets. 0: it ended;
// 1: nothing could be drawn; 2: it did not start, and Error says why. Once a process: its threads outlive it, so the
// library stays loaded and the next game has the app start over (platform::StartOver)
extern "C"
{
	typedef uint32_t (*PorpoiseVersion)();
	typedef int (*PorpoiseRun)(const PorpoiseHost* host, int argc, char** argv);
	typedef const char* (*PorpoiseError)();
}
