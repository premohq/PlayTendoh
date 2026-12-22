/*
 * PS5 RetroArch - create a core's threads from a stack without core frames.
 *
 * Copyright (C) 2026 Mihawk
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The console's libkernel attributes a new thread to the module that asked for
 * it: pthread_create walks the caller's frame-pointer chain, takes a return
 * address two frames up, looks it up in the table of loaded modules and reads
 * the record without checking for a miss (pthread_get_specificarray_np+0x3b
 * from pthread_create_name_np, fault address 0x70). This title loads cores
 * itself, into anonymous memory that is not a registered module, so a core that
 * creates a thread directly - PPSSPP's thread pool does, through std::thread -
 * hands libkernel an address it cannot resolve and the title dies. Every thread
 * creation the title itself makes succeeds, including ones whose entry point is
 * core code.
 *
 * So a core's pthread_create is bound here (tools/core-imports.py) and forwarded
 * to one factory thread the title starts before any core loads: the factory calls
 * the real pthread_create from its own stack, which holds title frames only, and
 * hands back the result. Attributes and the start routine pass through unchanged;
 * the caller waits, so the pointers it passes stay valid until the factory is done.
 */
// Playtendeux: from Porpoise X (src/core_threads_ps5.cpp at 63f4d47), for the app's core loader
// (core_loader.h). The factory's pthread_create is the app's (port/ps5/threads.cpp, __wrap_pthread_create),
// so a core's threads are placed as the app's are; Porpoise's own processor mask and sampler stay there.
// A core's thread_local destructors and keys are kept here too, apart from the app's: its code goes, and the
// app's threads that ran it, the main one among them, go on.

#include "core_loader.h"

#include <atomic>
#include <cerrno>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <mutex>
#include <vector>

#include <pthread.h>

namespace
{
	/* A core thread's smallest stack. The console's default is far smaller than a desktop's, and
	 * PPSSPP's shader workers run glslang's parser, whose recursion overflowed it (yyparse faulting
	 * below its stack). Stacks come out of the title's small flexible-memory budget, and PPSSPP
	 * starts about 32 threads: 8 MiB each left too little for its 144 MB guest memory, so the
	 * minimum is 2 MiB. Asked-for sizes above it are kept. */
	constexpr size_t core_minimum_stack = 2u * 1024u * 1024u;

	/* Core threads alive: started through the trampoline below and not yet returned from their
	 * start routine. A core's code must stay mapped while any of them runs -- PPSSPP detaches the
	 * threads of its dedicated tasks, so nothing joins them before the core is closed -- and the
	 * loader asks before it unmaps one (core_loader.cpp). */
	std::atomic<unsigned> live_core_threads{0};

	struct Start
	{
		void* (*start)(void*);
		void* argument;
	};

	/* The thread_local destructors cores' code has asked for, each thread's own, last asked for first. */
	struct Destructor
	{
		void (*destructor)(void*);
		void* object;
		Destructor* next;
	};
	pthread_key_t destructors_key, core_thread_key; // the second: set in a thread the trampoline started
	pthread_once_t keys_once = PTHREAD_ONCE_INIT;
	bool keys_ready = false;

	/* This thread's whose code is in [base, base + size), from the top again after each, as one may ask
	 * for another. */
	void run_destructors(uintptr_t base, size_t size)
	{
		for (;;)
		{
			auto* const first = static_cast<Destructor*>(pthread_getspecific(destructors_key));
			Destructor *entry = first, *before = nullptr;
			while (entry && reinterpret_cast<uintptr_t>(entry->destructor) - base >= size)
			{
				before = entry;
				entry = entry->next;
			}
			if (!entry)
				return;
			if (before)
				before->next = entry->next;
			else
				pthread_setspecific(destructors_key, entry->next);
			const Destructor run = *entry;
			std::free(entry);
			run.destructor(run.object);
		}
	}

	void run_all(void* list)
	{
		pthread_setspecific(destructors_key, list);
		run_destructors(0, SIZE_MAX);
	}

	void make_keys()
	{
		// (the first's destructor is for a thread that is neither a core's nor there when the core goes)
		keys_ready = pthread_key_create(&destructors_key, run_all) == 0 && pthread_key_create(&core_thread_key, nullptr) == 0;
	}

	/* A core thread's end: its thread_local destructors, the core's code, then the count. Here rather than
	 * from libkernel's key destructors, which run in no set order, and emulated TLS frees a thread's
	 * storage from one of them. */
	void end_core_thread()
	{
		ps5_core_thread_done(0, SIZE_MAX);
		if (!keys_ready || !pthread_getspecific(core_thread_key))
			return;
		pthread_setspecific(core_thread_key, nullptr);
		live_core_threads.fetch_sub(1, std::memory_order_acq_rel);
	}

	void* core_thread_trampoline(void* opaque)
	{
		const Start run = *static_cast<Start*>(opaque);
		std::free(opaque);
		pthread_once(&keys_once, make_keys);
		const bool marked = keys_ready && pthread_setspecific(core_thread_key, &live_core_threads) == 0;
		void* const result = run.start(run.argument);
		end_core_thread();
		if (!marked)
			live_core_threads.fetch_sub(1, std::memory_order_acq_rel);
		return result;
	}

	/* The attributes a core's thread is created with: the core's own, with the stack raised to the
	 * minimum. */
	int create_core_thread(pthread_t* thread, const pthread_attr_t* attributes, void* (*core_start)(void*), void* core_argument)
	{
		auto* const run = static_cast<Start*>(std::malloc(sizeof(Start)));
		if (run == nullptr)
			return EAGAIN;
		*run = {core_start, core_argument};
		void* (*const start)(void*) = core_thread_trampoline;
		void* const argument = run;
		live_core_threads.fetch_add(1, std::memory_order_acq_rel);
		pthread_attr_t own;
		if (attributes != nullptr)
			own = *attributes;
		else if (pthread_attr_init(&own) != 0)
		{
			const int result = pthread_create(thread, nullptr, start, argument);
			if (result != 0)
			{
				live_core_threads.fetch_sub(1, std::memory_order_acq_rel);
				std::free(run);
			}
			return result;
		}
		size_t stack = 0;
		if (pthread_attr_getstacksize(&own, &stack) != 0 || stack < core_minimum_stack)
			pthread_attr_setstacksize(&own, core_minimum_stack);
		/* EAGAIN is the console saying the stack could not be had right now: the title's flexible
		 * memory is small, and other threads hold large transient pieces of it (the Vulkan driver's
		 * 32 MiB shader-compile stack among them). PPSSPP's thread pool starts while the frontend
		 * compiles its first shaders, and std::thread turns a refusal into a C++ terminate, which
		 * killed about one launch in three. A refusal is retried for up to two seconds before it is
		 * passed on. */
		int result = pthread_create(thread, &own, start, argument);
		for (int attempt = 0; result == EAGAIN && attempt < 200; ++attempt)
		{
			const timespec pause = {0, 10 * 1000 * 1000};
			nanosleep(&pause, nullptr);
			result = pthread_create(thread, &own, start, argument);
		}
		if (attributes == nullptr)
			pthread_attr_destroy(&own);
		if (result != 0)
		{
			live_core_threads.fetch_sub(1, std::memory_order_acq_rel);
			std::free(run);
		}
		return result;
	}

	struct Request
	{
		pthread_t* thread = nullptr;
		const pthread_attr_t* attributes = nullptr;
		void* (*start)(void*) = nullptr;
		void* argument = nullptr;
		int result = 0;
		bool pending = false;
		bool done = false;
	};

	// Never destroyed: the factory waits on them for as long as the app runs, its exit included, where
	// destroying a condition variable somebody waits on would hang it.
	std::mutex& callers = *new std::mutex; // one request at a time
	std::mutex& lock = *new std::mutex;
	std::condition_variable& wake = *new std::condition_variable;
	Request request;
	bool factory_running = false;

	std::mutex& keys_lock = *new std::mutex;
	std::vector<pthread_key_t>& core_keys = *new std::vector<pthread_key_t>;

	void* factory(void*)
	{
		std::unique_lock<std::mutex> guard(lock);
		for (;;)
		{
			wake.wait(guard, [] { return request.pending; });
			request.pending = false;
			request.result = create_core_thread(request.thread, request.attributes, request.start, request.argument);
			request.done = true;
			wake.notify_all();
		}
		return nullptr;
	}
}

// How many core threads are still running their start routine.
extern "C" unsigned ps5_core_threads_live()
{
	return live_core_threads.load(std::memory_order_acquire);
}

extern "C" void ps5_core_threads_start()
{
	std::lock_guard<std::mutex> guard(lock);
	if (factory_running)
		return;
	pthread_t thread;
	if (pthread_create(&thread, nullptr, factory, nullptr) == 0)
	{
		pthread_detach(thread);
		factory_running = true;
	}
	else
		std::fputs("core threads: the factory thread could not start; cores create their own\n", stderr);
}

// The pthread_create a core is bound to.
extern "C" int ps5_core_pthread_create(pthread_t* thread, const pthread_attr_t* attributes, void* (*start)(void*), void* argument)
{
	std::lock_guard<std::mutex> one_at_a_time(callers);
	std::unique_lock<std::mutex> guard(lock);
	if (!factory_running)
	{
		guard.unlock();
		return create_core_thread(thread, attributes, start, argument);
	}
	request.thread = thread;
	request.attributes = attributes;
	request.start = start;
	request.argument = argument;
	request.done = false;
	request.pending = true;
	wake.notify_all();
	wake.wait(guard, [] { return request.done; });
	return request.result;
}

/* The same lookup runs in libkernel's thread-specific-data calls: a core's std::thread start routine
 * calls pthread_setspecific itself, and the console faulted there, with the core's return address as
 * the unresolvable one (__thread_proxy+0x2a). These wrappers make a title frame the caller libkernel
 * inspects. They must stay real calls - a tail call would leave the core's return address in place -
 * hence disable_tail_calls. */
#if defined(__clang__)
#define PS5_CORE_WRAPPER extern "C" __attribute__((noinline, disable_tail_calls))
#else
#define PS5_CORE_WRAPPER extern "C" __attribute__((noinline, optimize("no-optimize-sibling-calls")))
#endif

PS5_CORE_WRAPPER int ps5_core_pthread_key_create(pthread_key_t* key, void (*destructor)(void*))
{
	const int result = pthread_key_create(key, destructor);
	if (result == 0)
	{
		std::lock_guard<std::mutex> guard(keys_lock);
		core_keys.push_back(*key);
	}
	return result;
}

PS5_CORE_WRAPPER int ps5_core_pthread_key_delete(pthread_key_t key)
{
	{
		std::lock_guard<std::mutex> guard(keys_lock);
		std::erase(core_keys, key);
	}
	return pthread_key_delete(key);
}

// The keys cores made and left, once none is loaded: a key's destructor is the core's code, and a process
// has a few hundred keys in all (a core's C++ library makes some each time it loads).
extern "C" void ps5_core_keys_done()
{
	std::lock_guard<std::mutex> guard(keys_lock);
	for (const pthread_key_t key : core_keys)
		(void)pthread_key_delete(key);
	core_keys.clear();
}

// What a core's __cxa_thread_atexit_impl is bound to.
extern "C" int ps5_core_thread_atexit(void (*destructor)(void*), void* object, void*)
{
	pthread_once(&keys_once, make_keys);
	auto* const entry = keys_ready ? static_cast<Destructor*>(std::malloc(sizeof(Destructor))) : nullptr;
	if (!entry)
		return -1;
	*entry = {destructor, object, static_cast<Destructor*>(pthread_getspecific(destructors_key))};
	if (pthread_setspecific(destructors_key, entry) != 0)
	{
		std::free(entry);
		return -1;
	}
	return 0;
}

// This thread is done with the core at BASE: the core's thread_local objects in it go now.
extern "C" void ps5_core_thread_done(uintptr_t base, size_t size)
{
	pthread_once(&keys_once, make_keys);
	if (keys_ready)
		run_destructors(base, size);
}

// The pthread_exit a core is bound to.
extern "C" void ps5_core_pthread_exit(void* value)
{
	end_core_thread();
	pthread_exit(value);
}

PS5_CORE_WRAPPER void* ps5_core_pthread_getspecific(pthread_key_t key)
{
	return pthread_getspecific(key);
}

PS5_CORE_WRAPPER int ps5_core_pthread_setspecific(pthread_key_t key, const void* value)
{
	return pthread_setspecific(key, value);
}
