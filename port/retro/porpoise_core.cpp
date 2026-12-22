// SPDX-License-Identifier: GPL-3.0-or-later
#include "porpoise_core.h"
#include "launch.h"
#include "library.h"
#include "runtime/playtendoh_core.h"
#include "../app/lang.h"
#include "../app/paths.h"
#include "../ps5/core_loader.h"

#include <cfenv>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <vector>

extern char** environ;

namespace ps5porpoise
{
	using ps5lang::Tr;

	namespace
	{
		std::string Folder(int side)
		{
			return (std::filesystem::path(ps5paths::AppDir()) / ps5retro::Of(side).runtime).parent_path().string();
		}
		std::string CoreFile(int side)
		{
			return Folder(side) + "/porpoise_core.so";
		}

		// What a program of its own takes with it when it ends, and a core would leave behind in the app's,
		// put back as it was: the variables it set (the driver's, its menus'), what answers a fault (Dolphin's
		// handler, in code that is unloaded: the crash report's again), and how this thread rounds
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

		const CoreHost* s_host = nullptr;
		void Log(const char* line) { s_host->log(line ? line : ""); }
		int VideoOut() { return s_host->videoOut(); }
		void FirstPicture() { s_host->firstPicture(); }
		void Module(const char* name, uintptr_t base, size_t size) { ps5_core_note(name, base, size); }
	}

	bool HasCore(int side)
	{
		std::error_code error;
		return ps5retro::IsRetro(side) && std::string_view(ps5retro::Of(side).runtime) == "retro/porpoise/eboot.bin" &&
			std::filesystem::is_regular_file(CoreFile(side), error);
	}

	Played PlayInApp(int side, const std::string& rom, const CoreHost& host, std::string& error)
	{
		if (!HasCore(side))
			return Played::NoCore;
		std::vector<std::string> arguments;
		if (rom.empty())
			arguments = {"--ecam-library", "--ecam-return", ps5paths::Eboot()};
		else if (!ps5retro::CanLaunch(side, rom, error))
			return Played::Failed;
		else
			arguments = ps5retro::LaunchArguments(side, rom, ps5paths::Eboot());
		if (arguments.empty())
		{
			error = Tr("This game's folder or name can't be used. Move or rename it.");
			return Played::Failed;
		}
		ps5retro::FinishScans();

		const Process process;
		const std::string folder = Folder(side), file = CoreFile(side);
		// (read as the file loads: runtime/playtendoh_core.h)
		setenv("PORPOISE_APP_FOLDER", folder.c_str(), 1);
		// a request its program never took, which would be played in place of this game
		std::remove((folder + "/ecam-request.txt").c_str());

		ps5_core_threads_start();
		void* const core = ps5_core_dlopen(file.c_str(), 0);
		if (!core)
		{
			const char* const why = ps5_core_dlerror();
			host.log("Porpoise's core file did not load, its program starts instead: " + std::string(why ? why : "no reason given"));
			return Played::NoCore;
		}
		const auto version = reinterpret_cast<int (*)()>(ps5_core_dlsym(core, "playtendoh_core_version"));
		const auto run = reinterpret_cast<int (*)(const PlaytendohHost*, int, char**)>(ps5_core_dlsym(core, "playtendoh_core_run"));
		const auto failure = reinterpret_cast<const char* (*)()>(ps5_core_dlsym(core, "playtendoh_core_error"));
		if (!version || !run || !failure || version() != PLAYTENDOH_CORE_VERSION)
		{
			host.log("Porpoise's core file is of another version, its program starts instead");
			ps5_core_dlclose(core);
			return Played::NoCore;
		}

		std::vector<std::string> words = {ps5retro::Of(side).runtime};
		words.insert(words.end(), arguments.begin(), arguments.end());
		std::vector<char*> argv;
		for (std::string& word : words)
			argv.push_back(word.data());
		argv.push_back(nullptr);
		s_host = &host;
		const PlaytendohHost services = {PLAYTENDOH_CORE_VERSION, Log, VideoOut, FirstPicture, Module};
		host.take();
		const int status = run(&services, (int)words.size(), argv.data());
		host.giveBack();
		if (status != 0)
		{
			const char* const why = failure();
			error = why && *why ? why : rom.empty() ? Tr("The emulator could not be started.") : Tr("The game could not be started.");
		}
		ps5_core_dlclose(core);
		s_host = nullptr;
		return status == 0 ? Played::Ended : Played::Failed;
	}
}
