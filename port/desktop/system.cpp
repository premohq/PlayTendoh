// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux on the desktop: the PS5's own system calls the app's code makes (port/ps5/kernel.h and the
// few its files declare where they use them), answered as a desktop would. Each keeps the PS5's meaning:
// microseconds, the system's language by the PS5's numbers, a directory's entries as the C library's
// struct dirent lays them out.
#include "../ps5/kernel.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

#ifdef __linux__
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace
{
	const auto kStarted = std::chrono::steady_clock::now();

	// the PS5's language numbers (SCE_SYSTEM_PARAM_LANG_*), from the desktop's first preferred locale
	int32_t LanguageNumber()
	{
		int count = 0;
		SDL_Locale** locales = SDL_GetPreferredLocales(&count);
		std::string language = locales && count > 0 && locales[0]->language ? locales[0]->language : "en";
		std::string country = locales && count > 0 && locales[0]->country ? locales[0]->country : "";
		SDL_free(locales);
		struct Number
		{
			const char* language;
			const char* country; // empty: any
			int32_t number;
		};
		static constexpr Number kNumbers[] = {{"ja", "", 0}, {"en", "US", 1}, {"fr", "CA", 22}, {"fr", "", 2}, {"es", "419", 20}, {"es", "MX", 20},
			{"es", "", 3}, {"de", "", 4}, {"it", "", 5}, {"nl", "", 6}, {"pt", "BR", 17}, {"pt", "", 7}, {"ru", "", 8}, {"ko", "", 9},
			{"zh", "TW", 10}, {"zh", "HK", 10}, {"zh", "", 11}, {"fi", "", 12}, {"sv", "", 13}, {"da", "", 14}, {"nb", "", 15}, {"no", "", 15},
			{"pl", "", 16}, {"en", "", 18}, {"tr", "", 19}, {"ar", "", 21}, {"cs", "", 23}, {"hu", "", 24}, {"el", "", 25}, {"ro", "", 26},
			{"th", "", 27}, {"vi", "", 28}, {"id", "", 29}, {"uk", "", 30}};
		for (const Number& n : kNumbers)
			if (language == n.language && (!*n.country || country == n.country))
				return n.number;
		return 18; // English (United Kingdom), the app's own
	}
}

extern "C"
{
	uint64_t sceKernelGetProcessTime()
	{
		return (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - kStarted).count();
	}

	int32_t sceKernelUsleep(uint32_t microseconds)
	{
		std::this_thread::sleep_for(std::chrono::microseconds(microseconds));
		return 0;
	}

	int32_t sceKernelGetdents(int fd, char* buffer, int length)
	{
#ifdef __linux__
		// Linux's getdents64 records are laid out as its struct dirent, which the launcher reads them as
		return (int32_t)syscall(SYS_getdents64, fd, buffer, length);
#else
		// elsewhere none: the launcher's folder browser then lists with std::filesystem (ListEntries' other way)
		(void)fd, (void)buffer, (void)length;
		return -1;
#endif
	}

	// the PS5's notifications: the log has them on the desktop (the launcher's own toasts say what matters)
	int32_t sceKernelSendNotificationRequest(int32_t, SceNotificationRequest* request, size_t, int32_t)
	{
		if (request)
			std::fprintf(stderr, "[notify] %s\n", request->message);
		return 0;
	}

	int32_t sceSystemServiceHideSplashScreen() { return 0; }

	int32_t sceSystemServiceParamGetInt(int32_t paramId, int32_t* value)
	{
		if (!value)
			return -1;
		*value = paramId == 1 ? LanguageNumber() : 0; // 1: the system's language
		return 0;
	}

	int32_t sceSystemServiceLoadExec(const char*, char* const[]) { return -1; } // a child process instead (docs/DESKTOP.md)

	// the threads' priorities: the desktop's scheduler's own
	void* scePthreadSelf() { return nullptr; }
	int scePthreadGetprio(void*, int* priority)
	{
		if (priority)
			*priority = 700;
		return 0;
	}
	int scePthreadSetprio(void*, int) { return 0; }
}
