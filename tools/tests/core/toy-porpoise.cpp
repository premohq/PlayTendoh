// SPDX-License-Identifier: GPL-3.0-or-later
// Porpoise's part for the host test of games in the app (tools/tests/test-porpoise-core.sh), and Eden's
// (tools/tests/test-eden-core.sh): a core file with its interface (port/retro/runtime/playtendoh_core.h), which
// leaves behind what the real one does.
#include "retro/runtime/playtendoh_core.h"

#include <cfenv>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <pthread.h>
#include <unistd.h>

// the test's own, imported from it
extern "C" void toy_event(int number, const char* what);

// the variable its folder is in
#ifndef TOY_FOLDER
#define TOY_FOLDER "PORPOISE_APP_FOLDER"
#endif

namespace
{
	struct Object
	{
		~Object() { toy_event(1, "destroyed"); }
	} s_object;
	// (read as the file loads, as Porpoise's paths are)
	char s_folder[512];
	const bool s_read = [] {
		const char* const folder = getenv(TOY_FOLDER);
		std::strncpy(s_folder, folder ? folder : "", sizeof(s_folder) - 1);
		return true;
	}();
	const char* s_error = "";
	void Fault(int) {}
	void* Linger(void*)
	{
		usleep(2600 * 1000);
		toy_event(1, "lingered");
		return nullptr;
	}
}

extern "C" __attribute__((visibility("default"))) int playtendoh_core_version()
{
	return PLAYTENDOH_CORE_VERSION + TOY_AHEAD;
}

extern "C" __attribute__((visibility("default"))) const char* playtendoh_core_error() { return s_error; }

extern "C" __attribute__((visibility("default"))) int playtendoh_core_run(const PlaytendohHost* host, int argc, char** argv)
{
	host->log(s_folder);
	for (int i = 0; i < argc; i++)
		host->log(argv[i]);
	if (argv[argc])
		return 1;
	char line[] = "output 0";
	line[7] = char('0' + host->video_out());
	host->log(line);
	setenv("RADV_THREADED_RECORDING", "0", 1);
	setenv("TOY_WAS_SET", "changed", 1);
	unsetenv("TOY_WAS_THERE");
	signal(SIGSEGV, Fault);
	std::fesetround(FE_UPWARD);
	const char* const game = argc > 2 ? argv[2] : "";
	if (std::strstr(game, "fails"))
	{
		s_error = std::strstr(game, "silent") ? "" : "Dolphin could not read this disc.";
		return 2;
	}
	host->module("/somewhere/cores/dolphin_libretro.so", 0x100000, 0x1000);
	host->first_picture();
	if (std::strstr(game, "lingers"))
	{
		pthread_t thread;
		if (pthread_create(&thread, nullptr, Linger, nullptr) == 0)
			pthread_detach(thread);
	}
	else
		host->module("/somewhere/cores/dolphin_libretro.so", 0x100000, 0);
	return 0;
}
