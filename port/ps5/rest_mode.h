// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PS5-ECAM: whether the console has been in rest mode since the app started. The console keeps the app through it
// and goes on with it after, and nothing says so: the GPU's context, the sound port and every connection are from
// before. Players' games did not start then, on any side, until the app was closed; so a game chosen after a rest
// starts from a fresh process, as one does after a Wii U game (main_ps5.cpp's startsOver).
//
// Told by the wall clock: a thread that asks for two seconds of sleep and finds minutes gone was not running.
#pragma once

#include "log.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>

namespace ps5rest
{
	inline constexpr int64_t kLookSeconds = 2;
	// longer than a busy game keeps a thread waiting, or the console's clock is put right by
	inline constexpr int64_t kGapSeconds = 30;

	// How long the console rested, of the seconds the wall clock went on while a thread slept kLookSeconds; 0: it did not
	constexpr int64_t Rested(int64_t gone)
	{
		return gone >= kLookSeconds + kGapSeconds ? gone - kLookSeconds : 0;
	}
	static_assert(Rested(kLookSeconds) == 0 && Rested(20) == 0 && Rested(-3600) == 0 && Rested(3602) == 3600);

	inline std::atomic<int> s_rests{0};

	inline bool HasRested()
	{
		return s_rests.load() > 0;
	}

	// Once, when the elevation helper is done with the process (it must find it single-threaded)
	inline void Watch()
	{
		std::thread([] {
			using namespace std::chrono;
			for (;;)
			{
				const auto wall = system_clock::now();
				const auto steady = steady_clock::now();
				std::this_thread::sleep_for(seconds(kLookSeconds));
				if (const int64_t rested = Rested(duration_cast<seconds>(system_clock::now() - wall).count()); rested > 0)
				{
					s_rests++;
					ps5log::Line("[rest] the console was in rest mode for {} min {} s (the steady clock counted {} s of it): the next game starts "
								 "from a fresh process",
						rested / 60, rested % 60, duration_cast<seconds>(steady_clock::now() - steady).count());
				}
			}
		}).detach();
	}
}
