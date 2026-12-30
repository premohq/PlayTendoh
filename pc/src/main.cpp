// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC (docs/DESKTOP.md): its start. The app's window opens, its data folder is the player's
// (pc/src/paths.cpp), and the launcher
// runs in the window until a game is chosen; a game plays where its emulator is ported (the checklist
// in docs/DESKTOP.md), and otherwise the launcher says so and opens again.
//
//   playtendeux [--fullscreen] [--window WIDTHxHEIGHT] [--side NAME] [GAME]
//
// GAME is a game's file, started at once: a file opened with the app, or dropped on it. --side names its system
// (nes, snes, gba...) where the file does not say, an archive's.
#include "app.h"
#include "../../port/app/catalog.h"
#include "../../port/app/compatibility.h"
#include "../../port/app/folders.h"
#include "../../port/app/lang.h"
#include "../../port/app/paths.h"
#include "../../port/app/reports.h"
#include "../../port/app/safe_start.h"
#include "../../port/azahar/library.h"
#include "../../port/eden/library.h"
#include "../../port/frontend/launcher.h"
#include "../../port/frontend/look.h"
#include "../../port/frontend/settings.h"
#include "../../port/frontend/shell.h"
#include "../../port/libretro/game.h"
#include "../../port/libretro/plays.h"
#include "../../port/melonds/library.h"
#include "options.h"
#include "../../port/platform/platform.h"
#include "../../port/ps5/crash.h"
#include "../../port/ps5/log.h"
#include "../../port/ps5/pad.h"
#include "../../port/retro/library.h"
#include "../../port/retro/registry.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

namespace
{
	// The app's folder, with its assets/ beside the program (a build's folder, Windows' and an AppImage's)
	// or in share/playtendeux above it (an install: /usr, a Flatpak's /app); PLAYTENDEUX_APP names another
	std::string AppFolder()
	{
		if (const char* folder = std::getenv("PLAYTENDEUX_APP"); folder && *folder)
			return folder;
		const std::string program = pcapp::ProgramFolder();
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

	// The first line of the crash the session before ended in (crash.cpp), empty when it ended well
	std::string LastCrash()
	{
		std::ifstream log(ps5paths::Logs() + "/boot.prev.log");
		for (std::string line; std::getline(log, line);)
			if (line.rfind("[crash] ", 0) == 0)
				return line.substr(8, 160);
		return {};
	}

	// The side a file opened with the app is for, by what its name or its contents say; an archive's, by the library
	// that listed it. -1: none
	int SideOf(const std::string& path)
	{
		if (const int retro = ps5retro::IdentifySystem(path); ps5retro::IsRetro(retro))
			return retro;
		for (int side = 0; side < ps5launcher::kSideCount; side++)
			for (const ps5catalog::Entry& entry : ps5catalog::Games((ps5catalog::System)side))
				if (entry.game.path.string() == path)
					return side;
		std::string ending = std::filesystem::path(path).extension().string();
		for (char& c : ending)
			c = (char)std::tolower((unsigned char)c);
		return ending == ".nds" || ending == ".srl" || ending == ".dsi" ? (int)ps5launcher::System::Nds : -1;
	}

	// A classic's game, from its start to its end, in the window. False, with a reason, when it did not start
	bool PlayClassic(const ps5launcher::Choice& choice, const ps5settings::Launcher& settings, std::string& error)
	{
		const int side = (int)choice.system;
		ps5emu::Game game = choice.game;
		if (!choice.launchPath.empty())
			game.path = choice.launchPath; // an archived game's unpacked copy
		pcapp::SetInGame(true);
		ps5libretro::SetResume(choice.resume);
		ps5libretro::SetSafe(choice.safe);
		const bool started = ps5libretro::LaunchGame(side, game, settings.retro[ps5retro::Slot(side)], error);
		if (started)
			ps5libretro::RunGame();
		pcapp::SetInGame(false);
		pcapp::ForgetNotices();
		pcapp::TakePointer(); // what was clicked during the game is no click in the launcher
		pcapp::LetGoOfCore();
		return started;
	}
}

int main(int argc, char* argv[])
{
	bool fullscreen = false;
	int width = 1600, height = 900;
	std::string gameFile, gameSide;
	for (int i = 1; i < argc; i++)
	{
		if (!std::strcmp(argv[i], "--fullscreen"))
			fullscreen = true;
		else if (!std::strcmp(argv[i], "--window") && i + 1 < argc && std::sscanf(argv[i + 1], "%dx%d", &width, &height) == 2)
			i++;
		else if (!std::strcmp(argv[i], "--side") && i + 1 < argc)
			gameSide = argv[++i];
		else if (argv[i][0] != '-' && gameFile.empty())
			gameFile = argv[i];
		else
		{
			std::fprintf(stderr, "playtendeux [--fullscreen] [--window WIDTHxHEIGHT] [--side NAME] [GAME]\n");
			return 2;
		}
	}
	std::string error;
	if (!pcapp::Start(fullscreen, width, height, error))
	{
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "PlayTendeux", ("PlayTendeux cannot start: " + error).c_str(), nullptr);
		std::fprintf(stderr, "Playtendeux cannot start: %s\n", error.c_str());
		return 1;
	}

	ps5paths::detail::AppDirSlot() = AppFolder();
	// the app's folder laid out (pc/src/folders.cpp), before any system's place in it is decided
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
	ps5crash::Install();
	ps5log::Line("[main] Playtendeux {} on {} (SDL {}.{}.{}, {})", PS5CEMU_VERSION, SDL_GetPlatform(), SDL_MAJOR_VERSION, SDL_MINOR_VERSION,
		SDL_MICRO_VERSION, SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "no video driver");
	ps5log::Line("[main] app folder {}; data folder {}", ps5paths::AppDir(), ps5paths::Root());
	for (const std::string& line : foldering)
		ps5log::Line("[folders] {}", line);

	pcapp::LoadOptions();
	pcapp::ApplyOptions();
	ps5settings::Launcher settings = ps5settings::Load();
	ps5settings::ApplyFound(settings);
	ps5lang::SetButtonNames(pcapp::ButtonNames());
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
	status.lastCrash = LastCrash();
	if (!status.lastCrash.empty())
		ps5log::Line("[main] the last session ended in a crash: {}", status.lastCrash);
	// the game it ended in, when nothing has said how (app/safe_start.h)
	ps5safestart::Ended(ps5paths::SafeStarts(), !status.lastCrash.empty());
	if (!gameFile.empty())
	{
		std::error_code ec;
		const std::string path = std::filesystem::absolute(gameFile, ec).lexically_normal().generic_string();
		int side = SideOf(path);
		for (int i = 0; i < ps5launcher::kSideCount; i++)
			if (gameSide == ps5launcher::SideName((ps5launcher::System)i))
				side = i;
		if (!ec && side >= 0 && std::filesystem::exists(path, ec))
		{
			status.autoLaunch = path;
			status.autoLaunchSide = (ps5launcher::System)side;
		}
		else
			ps5log::Line("[main] {} is no game this app knows", path);
	}

	for (;;)
	{
		// the site's newest word on how games run, once a start (the launcher's badges)
		ps5compat::StartFetch();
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
		ps5compat::StopFetch(); // nothing of the launcher's runs beside a game
		if (outcome != ps5shell::Outcome::Chosen || !choice)
		{
			ps5log::Line("[main] the launcher ended: {}", ps5shell::LastFailure());
			if (outcome == ps5shell::Outcome::Failed || outcome == ps5shell::Outcome::Classic)
				SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "PlayTendeux", ("The launcher cannot draw: " + ps5shell::LastFailure()).c_str(),
					pcapp::Window());
			break;
		}
		ps5log::Line("[main] chosen: {} ({} side)", choice->game.name, ps5launcher::SideTitle(choice->system));
		settings = ps5settings::Load();
		settings.side = ps5launcher::SideName(choice->system);
		// the in-game menus and the loading screen look as the launcher left it
		ps5launcher::ApplyLook(settings.ui);
		if (Plays(choice->system) && !choice->game.path.empty())
		{
			const char* side = ps5launcher::SideName(choice->system);
			const uint64_t titleId = choice->game.titleId;
			ps5settings::Save(settings); // a start that crashes comes back to this side
			const ps5settings::Launcher forGame = choice->safe ? ps5settings::Plain(settings, side, titleId) : ps5settings::ForGame(settings, side, titleId);
			ps5safestart::Begin(ps5paths::SafeStarts(), ps5settings::GameKey(side, titleId), choice->safe);
			ps5pad::SetTurbo(ps5pad::ButtonNamed(ps5settings::Handheld(forGame, side).turbo));
			for (int player = 0; player < ps5pad::kMaxPlayers; player++)
				ps5pad::SetTouchpadButton(player, false);
			std::string why;
			const bool played = PlayClassic(*choice, forGame, why);
			ps5pad::SetTurbo(0); // the game's turbo button is not the launcher's
			ps5safestart::Ended(ps5paths::SafeStarts(), false); // one that did not start is not one that crashed
			settings = ps5settings::Load(); // the game's menu may have changed some
			settings.side = side;
			if (played)
				ps5log::Line("[main] {} played for {} min", choice->game.name, ps5catalog::Ended((ps5catalog::System)(int)choice->system, titleId, std::time(nullptr)));
			else
			{
				ps5log::Line("[main] {} did not start: {}", choice->game.name, why);
				status.launchError = why;
			}
			ps5catalog::Save();
			ps5settings::Save(settings);
			if (pcapp::Closed())
				break;
			continue;
		}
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
	pcapp::Finish();
	return 0;
}
