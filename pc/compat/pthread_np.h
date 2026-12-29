// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux on the desktop: FreeBSD's pthread_np.h, which the PS5's system has and the app's code names
// its threads with, as Linux, macOS and Windows name theirs (the Switch 2's build takes it too: its threads
// keep their names).
#pragma once

#include <pthread.h>
#include <string.h>

static inline void pthread_set_name_np(pthread_t thread, const char* name)
{
#if defined(__APPLE__)
	// a Mac names only the thread that asks
	if (pthread_equal(thread, pthread_self()))
		pthread_setname_np(name);
#elif defined(__linux__)
	// Linux's names are 15 characters at most
	char shortened[16];
	strncpy(shortened, name, sizeof(shortened) - 1);
	shortened[sizeof(shortened) - 1] = '\0';
	pthread_setname_np(thread, shortened);
#else
	(void)thread, (void)name;
#endif
}
