// SPDX-License-Identifier: GPL-3.0-or-later
#include "porpoise_core.h"
#include "launch.h"
#include "library.h"
#include "../app/lang.h"
#include "../app/paths.h"

#include <cstdio>
#include <filesystem>
#include <string_view>
#include <vector>

namespace ps5porpoise
{
	using ps5cores::Played;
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
	}

	bool HasCore(int side)
	{
		std::error_code error;
		return ps5retro::IsRetro(side) && std::string_view(ps5retro::Of(side).runtime) == "retro/porpoise/eboot.bin" &&
			std::filesystem::is_regular_file(CoreFile(side), error);
	}

	Played PlayInApp(int side, const std::string& rom, const ps5cores::Host& host, std::string& error)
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

		const std::string folder = Folder(side);
		// a request its program never took, which would be played in place of this game
		std::remove((folder + "/ecam-request.txt").c_str());
		const Played played = ps5cores::Play({"Porpoise", CoreFile(side), ps5retro::Of(side).runtime, arguments, {{"PORPOISE_APP_FOLDER", folder}}}, host, error);
		if (played == Played::Failed && error.empty())
			error = rom.empty() ? Tr("The emulator could not be started.") : Tr("The game could not be started.");
		return played;
	}
}
