// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux on a PC, a Mac or a phone (docs/DESKTOP.md): main_ps5.cpp's start, without the console's.
// The app's window opens, its data folder is the platform's (port/desktop/paths.cpp), and the launcher
// runs in the window until a game is chosen; a game plays where its emulator is ported (the checklist
// in docs/DESKTOP.md), and otherwise the launcher says so and opens again.
//
//   playtendeux [--fullscreen] [--window WIDTHxHEIGHT]
#include "platform.h"
#include "../app/catalog.h"
#include "../app/folders.h"
#include "../app/lang.h"
#include "../app/paths.h"
#include "../azahar/library.h"
#include "../eden/library.h"
#include "../frontend/launcher.h"
#include "../frontend/settings.h"
#include "../frontend/shell.h"
#include "../libretro/plays.h"
#include "../melonds/library.h"
#include "../ps5/log.h"
#include "../ps5/pad.h"
#include "../retro/library.h"
#include "../retro/registry.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>
#include <string>

namespace
{
	// The app's folder, with its assets/ beside the program (a build's folder, Windows' and an AppImage's)
	// or in share/playtendeux above it (an install: /usr, a Flatpak's /app); PLAYTENDEUX_APP names another
	std::string AppFolder()
	{
		if (const char* folder = std::getenv("PLAYTENDEUX_APP"); folder && *folder)
			return folder;
		const std::string program = ps5desktop::ProgramFolder();
		std::error_code ec;
		for (const std::string& candidate : {program, program + "/../share/playtendeux", program + "/../Resources"})
			if (std::filesystem::is_directory(candidate + "/assets/ui", ec))
				return std::filesystem::weakly_canonical(candidate, ec).string();
		return program;
	}

	// What a side not ported yet says on its Library (docs/DESKTOP.md's checklist)
	std::string NotYet()
	{
		return ps5lang::Tr("This system's emulator is not in the desktop version of Playtendeux yet. Its games, settings and saves stay as they are.");
	}

	bool Plays(ps5launcher::System system)
	{
		const int side = (int)system;
		return ps5retro::IsRetro(side) && ps5libretro::Plays(side);
	}
}

int main(int argc, char* argv[])
{
	bool fullscreen = false;
	int width = 1600, height = 900;
	for (int i = 1; i < argc; i++)
	{
		if (!std::strcmp(argv[i], "--fullscreen"))
			fullscreen = true;
		else if (!std::strcmp(argv[i], "--window") && i + 1 < argc && std::sscanf(argv[i + 1], "%dx%d", &width, &height) == 2)
			i++;
		else
		{
			std::fprintf(stderr, "playtendeux [--fullscreen] [--window WIDTHxHEIGHT]\n");
			return 2;
		}
	}
	std::string error;
	if (!ps5desktop::Start(fullscreen, width, height, error))
	{
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Playtendeux", ("Playtendeux cannot start: " + error).c_str(), nullptr);
		std::fprintf(stderr, "Playtendeux cannot start: %s\n", error.c_str());
		return 1;
	}

	ps5paths::detail::AppDirSlot() = AppFolder();
	// the one folder (app/folders.h), as the console's start has it: a new install's at once, a move asked for
	// made, before any system's folder is decided
	std::vector<std::string> foldering;
	const ps5folders::Outcome folders = ps5folders::Start(ps5paths::Root(), ps5paths::kDefaultRoot, foldering);
	ps5paths::RefreshFolders();
	ps5paths::DecideSystemRoots();
	for (const std::string& directory : ps5paths::SystemDirectories())
	{
		std::error_code ec;
		std::filesystem::create_directories(directory, ec);
	}
	ps5log::Open(ps5paths::Logs().c_str());
	ps5log::StartWriter();
	ps5log::Line("[main] Playtendeux {} on {} (SDL {}.{}.{}, {})", PS5CEMU_VERSION, SDL_GetPlatform(), SDL_MAJOR_VERSION, SDL_MINOR_VERSION,
		SDL_MICRO_VERSION, SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "no video driver");
	ps5log::Line("[main] app folder {}; data folder {}", ps5paths::AppDir(), ps5paths::Root());
	for (const std::string& line : foldering)
		ps5log::Line("[folders] {}", line);

	ps5settings::Launcher settings = ps5settings::Load();
	ps5settings::ApplyFound(settings);
	ps5lang::Load(settings.ui.language);
	ps5pad::Init();
	ps5pad::SetVibrationEnabled(settings.rumble);

	ps5launcher::Status status;
	status.folders = folders; // what the start did of the one folder, said once (the shell)
	status.diagnostics = {std::string("Playtendeux ") + PS5CEMU_VERSION + " on " + SDL_GetPlatform(), "Data folder: " + ps5paths::Root(),
		"Log: " + ps5paths::Logs()};
	// the sides whose emulators are not here yet say so (the libretro sides' cores come with port/libretro)
	status.notice = status.notice3ds = status.noticeDs = status.noticeSwitch = status.noticeSwitch2 = NotYet();
	for (size_t i = 0; i < ps5retro::kSystems.size(); i++)
		if (!Plays((ps5launcher::System)(ps5retro::kFirst + (int)i)))
			status.noticeRetro[i] = NotYet();

	for (;;)
	{
		std::optional<ps5launcher::Choice> choice;
		const ps5shell::Outcome outcome = ps5shell::Run(settings, status, [&](ps5launcher::System system) {
			if (system == ps5launcher::System::N3ds)
				ps5azahar::StartScan(settings.n3ds.gamesFolder);
			else if (system == ps5launcher::System::Nds)
				ps5melonds::StartScan(settings.nds.gamesFolder);
			else if (system == ps5launcher::System::Switch)
				ps5eden::StartScan(settings.nx.gamesFolder);
			else if (system == ps5launcher::System::Switch2)
				ps5eden::StartScan(settings.nx2.gamesFolder, true);
			else if (ps5retro::IsRetro((int)system))
				ps5retro::StartScan((int)system, settings.retro[ps5retro::Slot((int)system)].gamesFolder);
			else
				status.coreReady = true; // the Wii U side: its (empty) list at once
		}, choice);
		if (outcome != ps5shell::Outcome::Chosen || !choice)
		{
			ps5log::Line("[main] the launcher ended: {}", ps5shell::LastFailure());
			if (outcome == ps5shell::Outcome::Failed || outcome == ps5shell::Outcome::Classic)
				SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Playtendeux", ("The launcher cannot draw: " + ps5shell::LastFailure()).c_str(),
					ps5desktop::Window());
			break;
		}
		ps5log::Line("[main] chosen: {} ({} side)", choice->game.name, ps5launcher::SideTitle(choice->system));
		settings = ps5settings::Load();
		settings.side = ps5launcher::SideName(choice->system);
		// a game whose emulator is not here yet: said once on its side, the launcher back
		const std::string why = NotYet();
		switch (choice->system)
		{
		case ps5launcher::System::WiiU: status.launchError = why; break;
		case ps5launcher::System::N3ds: status.launchError3ds = why; break;
		case ps5launcher::System::Nds: status.launchErrorDs = why; break;
		case ps5launcher::System::Switch: status.launchErrorSwitch = why; break;
		case ps5launcher::System::Switch2: status.launchErrorSwitch2 = why; break;
		default: status.noticeRetro[ps5retro::Slot((int)choice->system)] = why; break;
		}
		ps5settings::Save(settings);
	}
	ps5catalog::Save();
	ps5log::FlushAll();
	ps5desktop::Finish();
	return 0;
}
