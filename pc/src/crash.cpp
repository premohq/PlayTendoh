// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: a crash's lines in the log (port/ps5/crash.h), as the console's has them: what happened, and
// where in the program or the emulator's library. The next start reads the first (main.cpp), so a game that crashes
// again and again is offered a safe start (port/app/safe_start.h). The system's own handling follows it.
#include "../../port/ps5/crash.h"
#include "../../port/ps5/log.h"

#include <atomic>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#include <execinfo.h>
#include <unistd.h>
#endif

namespace
{
	std::atomic<bool> s_told{false};

	void Say(const char* line)
	{
		static const bool flushed = (ps5log::Flush(200), true);
		(void)flushed;
		ps5log::WriteRaw("[crash] ", 8);
		ps5log::WriteRaw(line, std::strlen(line));
		ps5log::WriteRaw("\n", 1);
	}

	const char* FileName(const char* path)
	{
		const char* name = path;
		for (const char* c = path; *c; c++)
			if (*c == '/' || *c == '\\')
				name = c + 1;
		return name;
	}

	// "libretro.dll+0x1234": the file's name alone, no folder of the player's
	void Place(char* out, size_t size, const void* address)
	{
#ifdef _WIN32
		HMODULE module = nullptr;
		char path[MAX_PATH] = {};
		if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)address, &module) &&
			GetModuleFileNameA(module, path, sizeof(path) - 1))
			std::snprintf(out, size, "%s+0x%llx", FileName(path), (unsigned long long)((uintptr_t)address - (uintptr_t)module));
#else
		Dl_info info{};
		if (dladdr(address, &info) && info.dli_fname)
			std::snprintf(out, size, "%s+0x%llx", FileName(info.dli_fname), (unsigned long long)((uintptr_t)address - (uintptr_t)info.dli_fbase));
#endif
		else
			std::snprintf(out, size, "0x%llx", (unsigned long long)(uintptr_t)address);
	}

	void SayFrame(const void* address)
	{
		char place[320], line[352];
		Place(place, sizeof(place), address);
		std::snprintf(line, sizeof(line), "  %s", place);
		Say(line);
	}

	// an exception nothing caught: what it says, then the abort that follows is the crash
	void Uncaught()
	{
		char line[352] = "an exception nothing caught";
		try
		{
			if (std::current_exception())
				std::rethrow_exception(std::current_exception());
		}
		catch (const std::exception& e)
		{
			std::snprintf(line, sizeof(line), "an exception nothing caught: %s", e.what());
		}
		catch (...)
		{
		}
		if (!s_told.exchange(true))
			Say(line);
		std::abort();
	}

#ifdef _WIN32
	const char* Name(DWORD code)
	{
		switch (code)
		{
		case EXCEPTION_ACCESS_VIOLATION: return "access violation";
		case EXCEPTION_ILLEGAL_INSTRUCTION: return "illegal instruction";
		case EXCEPTION_STACK_OVERFLOW: return "stack overflow";
		case EXCEPTION_INT_DIVIDE_BY_ZERO: return "division by zero";
		default: return "exception";
		}
	}

	LONG WINAPI Unhandled(EXCEPTION_POINTERS* crash)
	{
		if (s_told.exchange(true))
			return EXCEPTION_CONTINUE_SEARCH;
		char place[320], line[448];
		Place(place, sizeof(place), crash->ExceptionRecord->ExceptionAddress);
		std::snprintf(line, sizeof(line), "%s (0x%08lx) at %s", Name(crash->ExceptionRecord->ExceptionCode), crash->ExceptionRecord->ExceptionCode, place);
		Say(line);
#ifdef __x86_64__
		CONTEXT context = *crash->ContextRecord;
		for (int frame = 0; frame < 24 && context.Rip; frame++)
		{
			SayFrame((const void*)context.Rip);
			DWORD64 base = 0, establisher = 0;
			void* handler = nullptr;
			if (RUNTIME_FUNCTION* function = RtlLookupFunctionEntry(context.Rip, &base, nullptr))
				RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, context.Rip, function, &context, &handler, &establisher, nullptr);
			else if (frame == 0 && !IsBadReadPtr((const void*)context.Rsp, 8)) // a call to nowhere: who made it
				context.Rip = *(const DWORD64*)context.Rsp, context.Rsp += 8;
			else
				break; // an emulator's own compiled code, which has no tables to unwind by
		}
#endif
		return EXCEPTION_CONTINUE_SEARCH;
	}

	void Aborted(int)
	{
		if (!s_told.exchange(true))
		{
			Say("the program stopped itself (abort)");
			void* frames[24];
			const int count = CaptureStackBackTrace(0, 24, frames, nullptr);
			for (int i = 0; i < count; i++)
				SayFrame(frames[i]);
		}
	}
#else
	void Signalled(int number, siginfo_t* info, void*)
	{
		if (!s_told.exchange(true))
		{
			char line[96];
			std::snprintf(line, sizeof(line), "signal %d (%s) at address 0x%llx", number,
				number == SIGSEGV ? "SIGSEGV" : number == SIGBUS ? "SIGBUS" : number == SIGILL ? "SIGILL" : number == SIGFPE ? "SIGFPE" : "SIGABRT",
				(unsigned long long)(uintptr_t)info->si_addr);
			Say(line);
			void* frames[24];
			const int count = backtrace(frames, 24);
			for (int i = 0; i < count; i++)
				SayFrame(frames[i]);
		}
		signal(number, SIG_DFL);
		raise(number);
	}
#endif
}

namespace ps5crash
{
	void Install()
	{
		std::set_terminate(Uncaught);
#ifdef _WIN32
		SetUnhandledExceptionFilter(Unhandled);
		signal(SIGABRT, Aborted);
#else
		void* warm[1];
		(void)backtrace(warm, 1); // its library loaded now, not in a crash
		static char stack[64 * 1024];
		stack_t other{};
		other.ss_sp = stack, other.ss_size = sizeof(stack);
		sigaltstack(&other, nullptr);
		struct sigaction action{};
		action.sa_sigaction = Signalled;
		action.sa_flags = SA_SIGINFO | SA_ONSTACK;
		for (const int number : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT})
			sigaction(number, &action, nullptr);
#endif
	}
}
