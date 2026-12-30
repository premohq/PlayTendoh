// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: what the shared code asks of the system (port/platform/platform.h), as a computer
// answers it: the C++ clock, the signed-in user's name, the system's language, its notifications.
#include "app.h"
#include "../../port/platform/platform.h"
#include "../../port/ps5/log.h"
#include "../../port/ps5/notify.h"

#include <chrono>
#include <cstdlib>
#include <string>
#include <thread>
#ifndef _WIN32
#include <csignal>
#include <dirent.h>
#include <unistd.h>
#endif

namespace
{
	const auto kStarted = std::chrono::steady_clock::now();

	// the language's number (app/lang.cpp's table, the PS5's numbers), from the first locale the player prefers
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

namespace pcapp
{
	void End()
	{
#ifdef _WIN32
		TerminateProcess(GetCurrentProcess(), 0); // (ExitProcess takes the emulators' libraries apart, their threads gone)
#endif
		std::_Exit(0);
	}
}

namespace platform
{
	uint64_t Microseconds()
	{
		return (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - kStarted).count();
	}

	bool Turn()
	{
		const bool open = pcapp::PumpEvents();
		pcapp::NameButtons(); // the in-game menu's words name the buttons of what is in hand
		return open;
	}
	bool Wait(uint32_t microseconds)
	{
		const uint64_t until = Microseconds() + microseconds;
		while (Turn())
		{
			const uint64_t now = Microseconds();
			if (now >= until)
				return true;
			// woken by whatever comes next, a controller's report too, so that a game reads it at once
			SDL_WaitEventTimeout(nullptr, (int)std::max<uint64_t>((until - now) / 1000, 1));
		}
		return false;
	}

	void StartOver(const std::vector<std::string>& arguments)
	{
		std::vector<std::string> all = pcapp::WindowArguments();
		all.insert(all.end(), arguments.begin(), arguments.end());
		const bool started = pcapp::StartAgain(all);
		ps5log::Line("[main] {}", started ? "started again: this one ends" : "the app could not be started again");
		ps5log::FlushAll();
		pcapp::End();
	}

	void WindowSize(uint32_t& width, uint32_t& height) { pcapp::SizeInPixels(width, height); }
	void TouchScreenAt(float left, float top, float width, float height, int turns) { pcapp::SetTouchScreen(left, top, width, height, turns); }

	void Sleep(uint32_t microseconds) { std::this_thread::sleep_for(std::chrono::microseconds(microseconds)); }

	int32_t SystemLanguage() { return LanguageNumber(); }

	std::string UserName(int)
	{
		for (const char* name : {"USERNAME", "USER"})
			if (const char* user = std::getenv(name); user && *user)
				return user;
		return {};
	}

	void NetworkStart() {} // there from the start
	void HideSplash() {}   // the window is its own

	int RaiseThread(int, int* was)
	{
		if (was)
			*was = 0;
		// Windows and macOS give any thread a higher priority; Linux may refuse, and the scheduler's own does
		SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);
		return 0;
	}

#ifndef _WIN32 // (Windows': windows.cpp)
	bool ReadFolder(const std::string& path, std::vector<FolderEntry>& entries)
	{
		using Kind = FolderEntry::Kind;
		DIR* folder = opendir(path.c_str());
		if (!folder)
			return false;
		while (const dirent* entry = readdir(folder))
			if (const std::string name = entry->d_name; name != "." && name != "..")
				entries.push_back({name, entry->d_type == DT_DIR ? Kind::Folder : entry->d_type == DT_REG ? Kind::File :
					entry->d_type == DT_UNKNOWN || entry->d_type == DT_LNK ? Kind::Unknown : Kind::Other});
		closedir(folder);
		return true;
	}
#endif
}

#ifndef _WIN32 // (Windows': windows.cpp)
namespace pcapp
{
	bool StartAgain(const std::vector<std::string>& arguments)
	{
		std::error_code ec;
		std::vector<std::string> all = {std::filesystem::read_symlink("/proc/self/exe", ec).string(), "--after", std::to_string(getpid())};
		all.insert(all.end(), arguments.begin(), arguments.end());
		std::vector<const char*> command;
		for (const std::string& argument : all)
			command.push_back(argument.c_str());
		command.push_back(nullptr);
		return SDL_CreateProcess(command.data(), false) != nullptr;
	}

	void WaitFor(const std::string& process)
	{
		const pid_t id = (pid_t)std::atoi(process.c_str());
		for (int waited = 0; id > 1 && waited < 1000 && getppid() == id && kill(id, 0) == 0; waited++)
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
}
#endif

namespace
{
	struct Notice
	{
		std::string text;
		uint64_t shownAt; // 0: not yet
	};
	std::mutex s_noticesMutex;
	std::vector<Notice> s_notices;
}

namespace ps5notify
{
	// over a game, drawn by the in-game menu's layer (platform::Notices); the launcher has toasts of its own
	void Send(const std::string& message)
	{
		ps5log::Line("[notify] {}", message);
		if (!pcapp::InGame())
			return;
		std::lock_guard lock(s_noticesMutex);
		s_notices.push_back({message, 0});
		if (s_notices.size() > 3)
			s_notices.erase(s_notices.begin());
	}
}

namespace platform
{
	std::vector<std::pair<std::string, float>> Notices()
	{
		std::lock_guard lock(s_noticesMutex);
		std::vector<std::pair<std::string, float>> up;
		if (s_notices.empty())
			return up;
		const uint64_t now = Microseconds();
		std::erase_if(s_notices, [now](const Notice& notice) { return notice.shownAt && (now - notice.shownAt) / 1e6f >= kNoticeSeconds; });
		for (Notice& notice : s_notices)
		{
			if (!notice.shownAt)
				notice.shownAt = std::max<uint64_t>(now, 1); // counted from when it is first seen
			up.emplace_back(notice.text, (now - notice.shownAt) / 1e6f);
		}
		return up;
	}
}

namespace pcapp
{
	void ForgetNotices()
	{
		std::lock_guard lock(s_noticesMutex);
		s_notices.clear();
	}
}
