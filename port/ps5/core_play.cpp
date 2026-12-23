// SPDX-License-Identifier: GPL-3.0-or-later
#include "core_play.h"
#include "core_loader.h"
#include "../retro/runtime/playtendeux_core.h"

#include <cfenv>
#include <csignal>
#include <cstdlib>
#include <iterator>

extern char** environ;

namespace ps5cores
{
	namespace
	{
		// What a program of its own takes with it when it ends, and a core would leave behind in the app's,
		// put back as it was: the variables it set (the driver's, its menus'), what answers a fault (a
		// recompiler's handler, in code that is unloaded: the crash report's again), and how this thread rounds
		constexpr int kFaults[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP, SIGABRT};
		class Process
		{
		public:
			Process()
			{
				for (char** entry = environ; entry && *entry; entry++)
					m_kept.emplace_back(*entry);
				for (size_t i = 0; i < std::size(kFaults); i++)
					sigaction(kFaults[i], nullptr, &m_faults[i]);
				std::fegetenv(&m_rounding);
			}
			~Process()
			{
				std::fesetenv(&m_rounding);
				for (size_t i = 0; i < std::size(kFaults); i++)
					sigaction(kFaults[i], &m_faults[i], nullptr);
				std::vector<std::string> now;
				for (char** entry = environ; entry && *entry; entry++)
					now.emplace_back(*entry);
				for (const std::string& entry : now)
					unsetenv(entry.substr(0, entry.find('=')).c_str());
				for (const std::string& entry : m_kept)
					if (const size_t equals = entry.find('='); equals != std::string::npos)
						setenv(entry.substr(0, equals).c_str(), entry.c_str() + equals + 1, 1);
			}

		private:
			std::vector<std::string> m_kept;
			struct sigaction m_faults[std::size(kFaults)]{};
			std::fenv_t m_rounding{};
		};

		const Host* s_host = nullptr;
		void Log(const char* line) { s_host->log(line ? line : ""); }
		int VideoOut() { return s_host->videoOut(); }
		void FirstPicture() { s_host->firstPicture(); }
		void Module(const char* name, uintptr_t base, size_t size) { ps5_core_note(name, base, size); }
	}

	Played Play(const Core& core, const Host& host, std::string& error)
	{
		error.clear();
		const Process process;
		for (const auto& [name, value] : core.environment)
			setenv(name.c_str(), value.c_str(), 1);

		ps5_core_threads_start();
		void* const file = ps5_core_dlopen(core.file.c_str(), 0);
		if (!file)
		{
			const char* const why = ps5_core_dlerror();
			host.log(core.name + "'s core file did not load, its program starts instead: " + std::string(why ? why : "no reason given"));
			return Played::NoCore;
		}
		// its three functions by Playtendeux's name, or by the name a core built before it has them by
		// (playtendeux_core.h)
		auto find = [file](const char* name) {
			void* const named = ps5_core_dlsym(file, (std::string("playtendeux_core_") + name).c_str());
			return named ? named : ps5_core_dlsym(file, (std::string("playtendoh_core_") + name).c_str());
		};
		const auto version = reinterpret_cast<int (*)()>(find("version"));
		const auto run = reinterpret_cast<int (*)(const PlaytendeuxHost*, int, char**)>(find("run"));
		const auto failure = reinterpret_cast<const char* (*)()>(find("error"));
		if (!version || !run || !failure || version() != PLAYTENDEUX_CORE_VERSION)
		{
			host.log(core.name + "'s core file is of another version, its program starts instead");
			ps5_core_dlclose(file);
			return Played::NoCore;
		}

		std::vector<std::string> words = {core.program};
		words.insert(words.end(), core.arguments.begin(), core.arguments.end());
		std::vector<char*> argv;
		for (std::string& word : words)
			argv.push_back(word.data());
		argv.push_back(nullptr);
		s_host = &host;
		const PlaytendeuxHost services = {PLAYTENDEUX_CORE_VERSION, Log, VideoOut, FirstPicture, Module};
		host.take();
		const int status = run(&services, (int)words.size(), argv.data());
		host.giveBack();
		if (status != 0)
			if (const char* const why = failure(); why)
				error = why;
		ps5_core_dlclose(file);
		s_host = nullptr;
		return status == 0 ? Played::Ended : Played::Failed;
	}
}
