// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux on the Switch 2: the PS5's own system calls the app's code makes (port/ps5/kernel.h and the
// few its files declare where they use them), answered as port/desktop/system.cpp answers them on a
// computer, with libounce. Each keeps the PS5's meaning: microseconds, the system's language by the
// PS5's numbers.
#include "../ps5/kernel.h"

#include <switch.h>

#include <cstdio>

extern "C"
{
	uint64_t sceKernelGetProcessTime()
	{
		static const u64 s_started = armGetSystemTick();
		return armTicksToNs(armGetSystemTick() - s_started) / 1000;
	}

	int32_t sceKernelUsleep(uint32_t microseconds)
	{
		svcSleepThread((s64)microseconds * 1000);
		return 0;
	}

	// none: the C library reads a folder with readdir here, and the launcher's folder browser does too
	// (ListEntries)
	int32_t sceKernelGetdents(int, char*, int) { return -1; }

	// the PS5's notifications: the log has them on the Switch 2 (the launcher's own toasts say what matters)
	int32_t sceKernelSendNotificationRequest(int32_t, SceNotificationRequest* request, size_t, int32_t)
	{
		if (request)
			std::fprintf(stderr, "[notify] %s\n", request->message);
		return 0;
	}

	int32_t sceSystemServiceHideSplashScreen() { return 0; }

	// The console's language, as the PS5 numbers it (parameter 1), for app/lang.cpp's table
	int32_t sceSystemServiceParamGetInt(int32_t paramId, int32_t* value)
	{
		if (!value)
			return -1;
		if (paramId != 1)
		{
			*value = 0;
			return 0;
		}
		*value = 18; // English (United Kingdom), the app's own
		u64 code = 0;
		SetLanguage language = SetLanguage_ENGB;
		if (R_SUCCEEDED(setInitialize()))
		{
			if (R_FAILED(setGetSystemLanguage(&code)) || R_FAILED(setMakeLanguage(code, &language)))
				language = SetLanguage_ENGB;
			setExit();
		}
		switch (language)
		{
		case SetLanguage_JA: *value = 0; break;
		case SetLanguage_ENUS: *value = 1; break;
		case SetLanguage_FR: *value = 2; break;
		case SetLanguage_ES: *value = 3; break;
		case SetLanguage_DE: *value = 4; break;
		case SetLanguage_IT: *value = 5; break;
		case SetLanguage_NL: *value = 6; break;
		case SetLanguage_PT: *value = 7; break;
		case SetLanguage_RU: *value = 8; break;
		case SetLanguage_KO: *value = 9; break;
		case SetLanguage_ZHTW: case SetLanguage_ZHHANT: *value = 10; break;
		case SetLanguage_ZHCN: case SetLanguage_ZHHANS: *value = 11; break;
		case SetLanguage_PTBR: *value = 17; break;
		case SetLanguage_ES419: *value = 20; break;
		case SetLanguage_FRCA: *value = 22; break;
		default: break;
		}
		return 0;
	}

	// a game is started with the console's own launch (main.cpp), not LoadExec
	int32_t sceSystemServiceLoadExec(const char*, char* const[]) { return -1; }

	// the C library declares sync and has none: the SD card has a file's writes as it closes
	void sync(void) {}

	// the threads' priorities: the console's scheduler's own
	void* scePthreadSelf() { return nullptr; }
	int scePthreadGetprio(void*, int* priority)
	{
		if (priority)
			*priority = 700;
		return 0;
	}
	int scePthreadSetprio(void*, int) { return 0; }
}
