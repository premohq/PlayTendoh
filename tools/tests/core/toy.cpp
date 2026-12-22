// SPDX-License-Identifier: GPL-3.0-or-later
// A core file for the loader's host test (tools/tests/test-core-loader.sh), built twice with the same names in it
// (TOY_NUMBER 1 and 2), as two emulators have.
#include <cstdlib>
#include <cstring>
#include <pthread.h>
#include <unistd.h>

// the test's own (test-core-loader.cpp), imported from it
extern "C" void toy_event(int number, const char* what);
// what a thread_local object's constructor calls, and pthread_exit, by the names a core imports them
extern "C" int __cxa_thread_atexit_impl(void (*destructor)(void*), void* object, void* dso) __attribute__((weak));
extern "C" [[noreturn]] void ps5_pthread_exit(void* value);

int g_shared = 100 * TOY_NUMBER; // one name in both cores, each its own
static char s_zeroed[70000];	 // .bss, past the file's own pages

namespace
{
	struct Object
	{
		int value;
		Object() : value(TOY_NUMBER) { toy_event(TOY_NUMBER, "constructed"); }
		~Object() { toy_event(TOY_NUMBER, "destroyed"); }
	};
	Object s_object;

	void* Work(void* argument)
	{
		usleep(150 * 1000);
		*static_cast<int*>(argument) = TOY_NUMBER;
		toy_event(TOY_NUMBER, "thread done");
		return nullptr;
	}
	void AtExit() { toy_event(TOY_NUMBER, "atexit"); }

	// thread_local objects: the second's destructor asks for a third's
	void LocalEnds(void*) { toy_event(TOY_NUMBER, "local ended"); }
	void LocalAsks(void*) { __cxa_thread_atexit_impl(LocalEnds, nullptr, &s_object); }
	void* WorkAndExit(void* argument)
	{
		__cxa_thread_atexit_impl(LocalEnds, nullptr, &s_object);
		*static_cast<int*>(argument) = TOY_NUMBER;
		ps5_pthread_exit(argument);
	}
	void KeyEnds(void*) { toy_event(TOY_NUMBER, "key ended"); }
}

extern "C"
{
	int toy_number() { return s_object.value; }
	int toy_shared(int add) { return g_shared += add; }

	// How many bytes of .bss are not zero, then fills it: a core loaded again must find it zeroed
	int toy_dirty()
	{
		int dirty = 0;
		for (char byte : s_zeroed)
			dirty += byte != 0;
		std::memset(s_zeroed, 0x5a, sizeof(s_zeroed));
		return dirty;
	}

	// Thrown and caught in the core; thrown out of it, for its caller
	int toy_catches(int value)
	{
		try
		{
			throw value;
		}
		catch (int caught)
		{
			return caught + TOY_NUMBER;
		}
	}
	void toy_throws(int value) { throw value; }

	// A thread nobody joins, as PPSSPP's tasks: the core must outlive it
	int toy_thread(int* result)
	{
		pthread_t thread;
		if (pthread_create(&thread, nullptr, Work, result) != 0)
			return -1;
		return pthread_detach(thread);
	}
	int toy_atexit() { return std::atexit(AtExit); }

	// Two thread_local objects in the calling thread, which goes on after the core
	void toy_locals()
	{
		__cxa_thread_atexit_impl(LocalEnds, nullptr, &s_object);
		__cxa_thread_atexit_impl(LocalAsks, nullptr, &s_object);
	}
	// A thread that leaves by pthread_exit, joined: what it gave
	void* toy_exits(int* result)
	{
		pthread_t thread;
		void* value = nullptr;
		return pthread_create(&thread, nullptr, WorkAndExit, result) == 0 && pthread_join(thread, &value) == 0 ? value : nullptr;
	}
	// Keys never deleted, as a C++ library's are, each with a value here: how many could be made
	int toy_keys(int count)
	{
		int made = 0;
		for (pthread_key_t key; made < count && pthread_key_create(&key, KeyEnds) == 0; made++)
			pthread_setspecific(key, &s_object);
		return made;
	}
#ifdef TOY_MISSING
	void toy_not_in_the_app();
	void toy_also_missing();
	void toy_calls_missing() { toy_not_in_the_app(), toy_also_missing(); }
#endif
#ifdef TOY_TLS
	thread_local int toy_local = 3; // the console's loader has no thread-local segment: refused
	int toy_reads_local() { return toy_local; }
#endif
}
