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

#ifdef PLAYTENDEUX_DESKTOP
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
