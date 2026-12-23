// SPDX-License-Identifier: GPL-3.0-or-later
#include "eden_core.h"
#include "../app/lang.h"
#include "../app/paths.h"

#include <cstdio>
#include <filesystem>

namespace ps5eden
{
	using ps5cores::Played;

	namespace
	{
		std::string Folder()
		{
			return ps5paths::AppDir() + "/eden";
		}
		std::string CoreFile()
		{
			return Folder() + "/eden_core.so";
		}
	}

	bool HasCore()
	{
		std::error_code error;
		return std::filesystem::is_regular_file(CoreFile(), error);
	}

	Played PlayInApp(const ps5emu::Game& game, const ps5settings::Launcher& forGame, const std::vector<std::string>& copies, const ps5cores::Host& host, std::string& error)
	{
		if (!HasCore())
			return Played::NoCore;
		if (!CanStart(game, error))
			return Played::Failed;
		// (a tile's game that closes the app after it is the app's to close, and Eden's stop that hangs starts
		// the app again by --return, as it does its program's: patches/eden 0007)
		std::vector<std::string> arguments = GameArguments(game, forGame, copies, false);
		arguments.insert(arguments.end(), {"--return", ps5paths::Eboot()});
		// a request its program never took, which would be played in place of this game
		std::remove(RequestFile().c_str());
		const Played played = ps5cores::Play({"Eden", CoreFile(), Folder() + "/eboot.bin", arguments, {{"EDEN_APP_FOLDER", Folder()}}}, host, error);
		if (played == Played::Failed && error.empty())
			error = ps5lang::Tr("The game could not be started.");
		return played;
	}
}
