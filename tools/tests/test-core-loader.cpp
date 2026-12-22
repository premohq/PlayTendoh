// SPDX-License-Identifier: GPL-3.0-or-later
// port/ps5/core_loader.cpp and core_threads.cpp on a PC, with core files of the test's own
// (tools/tests/core/toy.cpp, tools/tests/test-core-loader.sh)
#include "ps5/core_loader.h"

#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace
{
	int s_failures = 0;
	std::mutex s_mutex;
	std::vector<std::string> s_events;

	void Check(bool ok, const char* what)
	{
		std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
		if (!ok)
		{
			s_failures++;
			if (const char* why = ps5_core_dlerror())
				std::printf("     %s\n", why);
		}
	}

	// how many times a core said so since the last Forget
	int Said(const std::string& event)
	{
		std::lock_guard lock(s_mutex);
		int count = 0;
		for (const std::string& said : s_events)
			count += said == event;
		return count;
	}
	void Forget()
	{
		std::lock_guard lock(s_mutex);
		s_events.clear();
	}

	template<typename Function>
	Function* Of(void* core, const char* name)
	{
		return reinterpret_cast<Function*>(ps5_core_dlsym(core, name));
	}

	bool Refused(const std::string& path, const char* why)
	{
		void* const core = ps5_core_dlopen(path.c_str(), 0);
		const char* const error = ps5_core_dlerror();
		return !core && error && std::strstr(error, why);
	}
}

extern "C" void toy_event(int number, const char* what)
{
	std::lock_guard lock(s_mutex);
	s_events.push_back(std::to_string(number) + " " + what);
}

int main(int argc, char** argv)
{
	if (argc < 2)
		return 2;
	const std::string folder = std::string(argv[1]) + "/";
	const std::string one = folder + "one.so", two = folder + "two.so";
	std::setvbuf(stdout, nullptr, _IOLBF, 0); // the last line before a crash
	ps5_core_threads_start();

	// two cores with the same names in them, side by side
	void* first = ps5_core_dlopen(one.c_str(), 0);
	Check(first != nullptr, "a core loads");
	if (!first)
		return 1;
	Check(Said("1 constructed") == 1, "its static objects are constructed");
	void* second = ps5_core_dlopen(two.c_str(), 0);
	Check(second && second != first, "a second core with the same names loads beside it");
	if (!second)
		return 1;
	Check(Of<int()>(first, "toy_number")() == 1 && Of<int()>(second, "toy_number")() == 2, "each core calls its own functions");
	Of<int(int)>(first, "toy_shared")(5);
	Check(Of<int(int)>(first, "toy_shared")(0) == 105 && Of<int(int)>(second, "toy_shared")(0) == 200, "each has its own of a variable both name");
	Check(ps5_core_dlsym(first, "toy_nothing") == nullptr && ps5_core_dlerror(), "a name it does not export is not found");

	// exceptions
	Check(Of<int(int)>(first, "toy_catches")(40) == 41, "a core catches what it throws");
	int caught = 0;
	try
	{
		Of<void(int)>(second, "toy_throws")(7);
	}
	catch (int value)
	{
		caught = value;
	}
	Check(caught == 7, "what a core throws out of itself reaches its caller");

	// where a crash was
	const uintptr_t inside = reinterpret_cast<uintptr_t>(ps5_core_dlsym(second, "toy_number"));
	uintptr_t offset = 0;
	const char* const name = ps5_core_at(inside + 1, &offset);
	Check(name && !std::strcmp(name, "two.so") && offset > 0 && offset < 0x100000, "an address in a core has its name and offset");
	Check(ps5_core_at(reinterpret_cast<uintptr_t>(&main), &offset) == nullptr, "an address of the app's is in no core");

	// the same file is the same core, until its last close
	Check(ps5_core_dlopen(one.c_str(), 0) == first, "the same core again is the same handle");
	Check(ps5_core_dlclose(first) == 0 && Said("1 destroyed") == 0, "closed once, it stays for its other user");

	// unloading: its destructors, last first, then a load that starts afresh
	Check(Of<int()>(first, "toy_dirty")() == 0, "a core's zeroed data is zero");
	Check(Of<int()>(first, "toy_atexit")() == 0, "a core's atexit is its own");
	Check(ps5_core_dlclose(first) == 0 && Said("1 atexit") == 1 && Said("1 destroyed") == 1 && Said("2 destroyed") == 0,
		"closed for the last time, its own atexit and destructors run, not the other core's");
	Check(ps5_core_dlclose(first) == -1, "a core already unloaded is not closed again");
	Forget();
	first = ps5_core_dlopen(one.c_str(), 0);
	Check(first && Said("1 constructed") == 1, "it loads again");
	if (!first)
		return 1;
	Check(Of<int()>(first, "toy_dirty")() == 0 && Of<int(int)>(first, "toy_shared")(0) == 100, "with its memory as new");

	// a thread nobody joins ends before its code goes
	static int s_result = 0;
	Check(Of<int(int*)>(first, "toy_thread")(&s_result) == 0 && ps5_core_threads_live() == 1, "a core's thread starts, and is counted");
	Check(ps5_core_dlclose(first) == 0 && s_result == 1 && Said("1 thread done") == 1 && ps5_core_threads_live() == 0,
		"unloading a core waits for its threads");
	Check(ps5_core_dlclose(second) == 0 && ps5_core_at(inside + 1, &offset) == nullptr, "once unloaded, its addresses are in no core");

	// many games in a row
	bool again = true;
	for (int i = 0; i < 50 && again; i++)
	{
		void* const core = ps5_core_dlopen((i % 2 ? one : two).c_str(), 0);
		again = core && Of<int()>(core, "toy_dirty")() == 0 && Of<int(int)>(core, "toy_catches")(1) == (i % 2 ? 2 : 3) && ps5_core_dlclose(core) == 0;
	}
	Check(again, "fifty loads and unloads in a row");

	// what a core leaves in a thread that goes on without it
	Forget();
	first = ps5_core_dlopen(one.c_str(), 0);
	second = ps5_core_dlopen(two.c_str(), 0);
	if (!first || !second)
		return 1;
	Of<void()>(first, "toy_locals")();
	Of<void()>(second, "toy_locals")();
	ps5_core_dlclose(second);
	Check(Said("2 local ended") == 2 && Said("1 local ended") == 0, "a core's thread_local objects in the app's thread end with the core, not another's");
	Check(Of<void*(int*)>(first, "toy_exits")(&s_result) == &s_result && Said("1 local ended") == 1 && ps5_core_threads_live() == 0,
		"a core's thread that leaves by pthread_exit ends its own, and is counted out");
	ps5_core_dlclose(first);
	Check(Said("1 local ended") == 3, "and the first's end with it");
	again = true;
	for (int i = 0; i < 10 && again; i++)
	{
		void* const core = ps5_core_dlopen(one.c_str(), 0);
		again = core && Of<int(int)>(core, "toy_keys")(200) == 200 && ps5_core_dlclose(core) == 0;
	}
	Check(again && Said("1 key ended") == 0, "the keys a core leaves are free for the next, ten times over");

	// what cannot run says why, and leaves nothing behind
	Check(Refused(folder + "missing.so", "toy_also_missing, toy_not_in_the_app") || Refused(folder + "missing.so", "toy_not_in_the_app, toy_also_missing"),
		"a core that needs what the app lacks is refused, each name told");
	Check(Refused(folder + "tls.so", "TLS"), "a core with a thread-local segment is refused");
	Check(Refused(folder + "short.so", ""), "half a core is refused");
	Check(Refused(folder + "none.so", "open failed"), "a file that is not there is refused");
	Check(Refused(folder + "words.so", "expected PS5 ELF64"), "a file that is no core is refused");
	Forget();
	return s_failures ? 1 : 0;
}
