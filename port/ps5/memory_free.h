// SPDX-License-Identifier: GPL-3.0-or-later
// What memory is left for a game, the same way in every program a game plays in: the app, and Eden's and
// EglantinePS5's (port/eden/ingame.cpp). Each says so as its game first draws, so the app's own process
// can be told against theirs (docs/ROADMAP.md, Next: every emulator in the app, step 0). Executable
// memory for recompiled code comes out of the same direct memory (ps5platform/exec.h).
#pragma once

#ifndef PLAYTENDEUX_DESKTOP
#include "kernel.h"
#endif
#include "log.h"

#include <algorithm>
#include <string_view>
#include <vector>

namespace ps5memory
{
#ifdef PLAYTENDEUX_DESKTOP
	// a PC's memory is the system's to share out
	inline void LogFirstFrame(std::string_view where) { ps5log::Line("[main] {}, the game's first frame", where); }
#else
	struct Free
	{
		uint64_t direct = 0;   // free direct memory, in pieces of kLargePageSize or more
		uint64_t largest = 0;  // the largest of them
		uint64_t pool = 0;	   // all the direct memory the program has, used or not
		uint64_t flexible = 0; // free flexible memory
	};

	// The free pieces between start and end added up. largestIn(from, to, &at, &size) finds the largest free
	// piece in a range, which is all the kernel tells: what is left on both sides of it is asked for in turn
	template<typename LargestIn>
	void AddUp(int64_t start, int64_t end, LargestIn&& largestIn, Free& free)
	{
		std::vector<std::pair<int64_t, int64_t>> ranges{{start, end}};
		for (int asked = 0; !ranges.empty() && asked < 1024; asked++)
		{
			const auto [from, to] = ranges.back();
			ranges.pop_back();
			int64_t at = 0;
			size_t size = 0;
			if (to - from < (int64_t)ps5::kLargePageSize || !largestIn(from, to, &at, &size) || size < ps5::kLargePageSize || at < from ||
				at >= to)
				continue;
			const int64_t past = std::min<int64_t>(at + (int64_t)size, to);
			free.direct += (uint64_t)(past - at);
			free.largest = std::max(free.largest, (uint64_t)(past - at));
			ranges.emplace_back(from, at);
			ranges.emplace_back(past, to);
		}
	}

	inline Free Read()
	{
		Free free;
		size_t flexible = 0;
		if (sceKernelAvailableFlexibleMemorySize(&flexible) == 0)
			free.flexible = flexible;
		free.pool = sceKernelGetDirectMemorySize();
		AddUp(0, (int64_t)free.pool, [](int64_t from, int64_t to, int64_t* at, size_t* size) {
			off_t found = 0;
			const bool any = sceKernelAvailableDirectMemorySize(from, to, ps5::kPageSize, &found, size) == 0;
			*at = found;
			return any; }, free);
		return free;
	}

	// As a game first draws. where: the emulator's name, as its other lines have it
	inline void LogFirstFrame(std::string_view where)
	{
		const Free free = Read();
		ps5log::Line("[memory] {}, the game's first frame: direct memory free {} of {} MiB (largest block {} MiB), flexible memory free {} MiB",
			where, free.direct >> 20, free.pool >> 20, free.largest >> 20, free.flexible >> 20);
	}
#endif
}
