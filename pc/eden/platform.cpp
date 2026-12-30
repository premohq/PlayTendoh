// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: what the app's shared screens (port/eden/ingame.cpp) ask of the system, inside Eden's library:
// the app's answers, through its host (host.h) and the environment it set.
#include "host.h"
#include "menu_host.h"

#include "../../port/app/paths.h"
#include "../../port/app/switch2_layout.h"
#include "../../port/platform/platform.h"
#include "../../port/ps5/log.h"

#include <cstdlib>
#include <string>

namespace
{
	const EdenHost* s_host = nullptr;

	std::string Named(const char* name)
	{
		const char* const value = std::getenv(name);
		return value ? value : "";
	}
}

void SetMenuHost(const EdenHost* host)
{
	s_host = host;
	ps5paths::detail::AppDirSlot() = Named("PLAYTENDEUX_EDEN_APP");
	ps5paths::RefreshFolders();
}

MenuFolders SwitchFolders()
{
	if (Named("PLAYTENDEUX_EDEN_SIDE") == "switch2")
	{
		const auto of = [](const char* part) { return ecam_layout::Switch2Files(ps5paths::Folders(), part); };
		// a player's keys are one file for both consoles: the Switch's where the Switch 2 has none of its own
		const std::string keys = ps5paths::Present(of("keys") + "/prod.keys") ? of("keys") : ecam_layout::SwitchFiles(ps5paths::Folders(), "keys");
		return {keys, of("saves"), of("mods"), ps5paths::Folders().Of("cores/lichii") + "/logs", of("updates"), of("dlc")};
	}
	const auto of = [](const char* part) { return ecam_layout::SwitchFiles(ps5paths::Folders(), part); };
	return {of("keys"), ps5paths::SwitchSaves(), of("mods"), ecam_layout::EdenLogs(ps5paths::Folders(), ps5paths::Eden()), of("updates"), of("dlc")};
}

namespace ps5paths
{
	const char* DesktopDefaultRoot()
	{
		static const std::string root = Named("PLAYTENDEUX_EDEN_ROOT");
		return root.c_str();
	}
	const char* DesktopConsoleRoot()
	{
		static const std::string root = Named("PLAYTENDEUX_EDEN_ROOT") + "/cores";
		return root.c_str();
	}
	std::string DesktopShown(const std::string& path)
	{
		std::string shown = path;
#ifdef _WIN32
		for (char& c : shown)
			if (c == '/')
				c = '\\';
#endif
		return shown;
	}
}

namespace platform
{
	int32_t SystemLanguage() { return s_host ? s_host->language() : -1; }

	const std::string* ButtonPrompts()
	{
		static std::string prompts[11]; // the renderer's thread alone asks
		const char* const* const now = s_host ? s_host->prompts() : nullptr;
		if (!now)
			return nullptr;
		for (int i = 0; i < 11; i++)
			prompts[i] = now[i];
		return prompts;
	}
}

namespace ps5log
{
	void Write(std::string_view line)
	{
		if (s_host)
			s_host->log(std::string(line).c_str());
	}
}
