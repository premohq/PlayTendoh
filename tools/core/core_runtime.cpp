/*
 * PS5 RetroArch - core-local C++ destructor ownership.
 *
 * Copyright (C) 2026 Mihawk
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Playtendeux: from Porpoise X (tooling/native/core_cxx_runtime.cpp at 63f4d47), linked into every core file
// (tools/core/ps5-core.ld). A core's static objects and atexit handlers are kept in the core itself, never on
// the app's list: that one runs as the app exits, when the core's code may be long gone. The loader
// (port/ps5/core_loader.cpp) runs a core's .fini_array before its memory goes, and that runs these.
#include <cstdlib>
#include <pthread.h>

namespace
{
	struct Destructor
	{
		void (*callback)(void*);
		void* argument;
		void* dso;
		Destructor* next;
	};
	Destructor* pending = nullptr;
	pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

	void call_atexit_handler(void* handler)
	{
		reinterpret_cast<void (*)()>(handler)();
	}
}

extern "C"
{
	__attribute__((visibility("hidden"))) void* __dso_handle = &__dso_handle;

	int __cxa_atexit(void (*callback)(void*), void* argument, void* dso)
	{
		auto* entry = static_cast<Destructor*>(std::malloc(sizeof(Destructor)));
		if (!entry)
			return -1;
		pthread_mutex_lock(&lock);
		*entry = {callback, argument, dso, pending};
		pending = entry;
		pthread_mutex_unlock(&lock);
		return 0;
	}

	// Last registered first; a destructor may register another, so the list is read afresh each time
	void __cxa_finalize(void* dso)
	{
		for (;;)
		{
			pthread_mutex_lock(&lock);
			Destructor** slot = &pending;
			while (*slot && dso && (*slot)->dso != dso)
				slot = &(*slot)->next;
			Destructor* entry = *slot;
			if (entry)
				*slot = entry->next;
			pthread_mutex_unlock(&lock);
			if (!entry)
				break;
			const Destructor run = *entry;
			std::free(entry);
			run.callback(run.argument);
		}
	}

	// C's atexit belongs to the core too
	int atexit(void (*handler)())
	{
		return __cxa_atexit(call_atexit_handler, reinterpret_cast<void*>(handler), &__dso_handle);
	}
}

__attribute__((destructor)) static void finish_core()
{
	__cxa_finalize(nullptr);
	pthread_mutex_destroy(&lock);
}
