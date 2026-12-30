// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux: what the shared code asks of the system it runs on. The launcher and the emulators' shared
// parts call this and never a console's own functions, so that each app answers for itself: the PS5's below,
// straight to its system calls; the Switch 2's the same calls as port/switch2 answers them; PlayTendeux for
// PC in pc/src (docs/DESKTOP.md). A new call to a console in shared code goes here, with an answer from each:
// tools/pc-check.py fails on one that does not.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace platform
{
	struct FolderEntry
	{
		std::string name;
		enum class Kind : uint8_t
		{
			Unknown, // a link, or a file system that does not say: whoever asks looks at it
			Folder,
			File,
			Other,
		} kind = Kind::Unknown;
	};

	// -- the controllers in hand, and a system's own settings: the consoles have none of these, and their screens
	// stay as they are -----------------------------------------------------------------------------------------

	// A picture of a controller with places marked on it, in the picture's pixels
	struct PictureMark
	{
		float x, y, radius;
		bool held; // pressed now, rather than the one chosen
		bool dot;  // filled, not a ring
	};
	struct ControllerPicture
	{
		std::string file; // under the app's assets/ui; empty: there is none
		bool lines = false; // white lines, for the text's colour, and not a photograph
		float part[4] = {}; // its left, top, width and height to show; no width: all of it
		std::vector<PictureMark> marks;
	};

	// Settings of the system's own (a PC's controllers and keys), as the launcher's rows show them, in the player's
	// words. They are kept where they are made, not in the app's settings
	struct OwnPage
	{
		std::string id, title, subtitle;
	};
	struct OwnSetting
	{
		enum class Kind : uint8_t
		{
			Toggle, // index 0 or 1
			Choice, // index in options
			Slider, // index between least and most
			Action, // pressed
			Link,	// opens the page of the rows whose group it names
		} kind = Kind::Action;
		std::string id; // "own:..."
		std::string label, value, description, help;
		std::vector<std::string> options;
		int index = 0, least = 0, most = 1, step = 1; // a slider's go from least to most, a step a press
		std::string group, opens;
	};

#ifdef PLAYTENDEUX_DESKTOP
	// The buttons as the controller in hand has them, characters the launcher's fonts draw: ui::Icon::Cross to R2 in
	// their order, then R3 (empty: it has no such button). Null: the UI kit's own shapes
	const std::string* ButtonPrompts();
	// The controller in a player's hands, what it presses now and the place of an input of a mapping's; and a
	// system's own ("nes", as the sides' keys are) with one of its buttons
	ControllerPicture HandPicture(int player, const std::string& input);
	ControllerPicture SystemPicture(const std::string& system, const std::string& button);
	void ChoosingButton(bool waiting); // the Buttons screen waits for one: each button is itself, with no other work
	// Whether a row of Settings, by its id, is for this system at all: a PC has no 120 Hz mode of the PS5's
	bool HasRow(const std::string& id);
	std::vector<OwnPage> OwnPages();
	std::vector<OwnSetting> OwnSettings(const std::string& page);
	void ChangeOwn(const std::string& id, int index);

	// A turn of a game's loop on the main thread: the window's events. False once it was closed: the game is to end
	bool Turn();
	// The main thread at rest for a while, with a game on threads of its own (Cemu's): the window's events as they
	// come. False as Turn
	bool Wait(uint32_t microseconds);
	// The window's size in pixels; 0 x 0 while it is minimized
	void WindowSize(uint32_t& width, uint32_t& height);
	// Where a game's touch screen is in the window, in pixels, its picture turned so many quarter turns clockwise, for
	// the mouse to touch it (ps5stream::Touch); no width: it is not shown
	void TouchScreenAt(float left, float top, float width, float height, int turns = 0);
	// The app started again in this one's place, which ends at once, with a game to start (its command line's words): when a
	// game that hangs cannot be stopped, and for a second Wii U game, which Cemu cannot start in one process
	void StartOver(const std::vector<std::string>& arguments = {});

	// What ps5notify::Send said while a game runs, each with the seconds it has been up, newest last: the in-game menu's
	// layer draws them, where a console's system shows them itself. Each goes after kNoticeSeconds
	inline constexpr float kNoticeSeconds = 5.0f;
	std::vector<std::pair<std::string, float>> Notices();

	// microseconds since the app started, on a clock that never goes back
	uint64_t Microseconds();
	void Sleep(uint32_t microseconds);
	// the system's language as the PS5 numbers them (app/lang.cpp's table), or -1
	int32_t SystemLanguage();
	// the name of the player the system is signed in as; empty: not known
	std::string UserName(int user);
	// before the first connection a feature makes; again does nothing
	void NetworkStart();
	// the picture the system shows while the app starts, where it has one
	void HideSplash();
	// the calling thread ahead of the emulators' (a priority of the PS5's: lower is sooner), unless it is already;
	// was: what it had. 0, or the system's error
	int RaiseThread(int priority, int* was = nullptr);
	// a folder's entries but . and .., in no order; false: it cannot be read
	bool ReadFolder(const std::string& path, std::vector<FolderEntry>& entries);

	// Sound out: 16-bit stereo, a grain of frames at a time, each Output returning as the one before has played,
	// which paces the thread that makes it
	namespace audio
	{
		// a port, or the system's error (negative)
		int Open(uint32_t grain, uint32_t rate);
		// the speaker of a player's DualSense, one channel; user: ps5pad::UserId's
		int OpenPadSpeaker(int user, uint32_t grain, uint32_t rate);
		// null: waits until everything has played. Negative: the system's error
		int Output(int port, const int16_t* samples);
		void SetVolume(int port, int percent);
		void Close(int port);
	}
#endif
}

#ifndef PLAYTENDEUX_DESKTOP
#include "platform_console.h"
#endif
