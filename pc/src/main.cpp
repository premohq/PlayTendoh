// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC (docs/DESKTOP.md): its start. The app's window opens, its data folder is the player's
// (pc/src/paths.cpp), and the launcher
// runs in the window until a game is chosen; a game plays where its emulator is ported (the checklist
// in docs/DESKTOP.md), and otherwise the launcher says so and opens again.
//
//   playtendeux [--fullscreen] [--window WIDTHxHEIGHT] [--at X,Y] [--side NAME] [--safe-start | --as-usual] [GAME]
//
// GAME is a game's file, started at once: a file opened with the app, or dropped on it. --side names its system
// (nes, snes, gba...) where the file does not say, an archive's. --safe-start and --as-usual say how it starts, where
// the launcher would ask (app/safe_start.h).
#include "app.h"
#include "lichii.h"
#include "../../port/app/catalog.h"
#include "../../port/app/compatibility.h"
#include "../../port/app/emulator.h"
#include "../../port/app/folders.h"
#include "../../port/app/lang.h"
#include "../../port/app/mods.h"
#include "../../port/app/pack_updates.h"
#include "../../port/app/paths.h"
#include "../../port/app/reports.h"
#include "../../port/app/safe_start.h"
#include "../../port/azahar/azahar.h"
#include "../../port/azahar/library.h"
#include "../../port/eden/eden_core.h"
#include "../../port/eden/library.h"
#include "../../port/frontend/launcher.h"
#include "../../port/frontend/look.h"
#include "../../port/frontend/settings.h"
#include "../../port/frontend/shell.h"
#include "../../port/libretro/game.h"
#include "../../port/libretro/plays.h"
#include "../../port/melonds/library.h"
#include "../../port/melonds/melonds.h"
#include "options.h"
#include "../../port/platform/platform.h"
#include "../../port/ps5/crash.h"
#include "../../port/ps5/log.h"
#include "../../port/ps5/pad.h"
#include "../../port/ps5/window.h"
#include "../../port/retro/library.h"
#include "../../port/retro/porpoise_core.h"
#include "../../port/retro/registry.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <utility>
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
		return system == ps5launcher::System::WiiU || system == ps5launcher::System::N3ds || system == ps5launcher::System::Nds ||
			(system == ps5launcher::System::Switch && ps5eden::HasCore()) || (system == ps5launcher::System::Switch2 && ps5eglantine::HasCore()) || (ps5retro::IsRetro(side) && ps5libretro::Plays(side)) ||
			ps5porpoise::HasCore(side);
	}

	// Whether an emulator plays one game a run of the app: Cemu and Porpoise X cannot start a second in one process, so
	// the app starts over for it (platform::StartOver)
	bool OncePerRun(ps5launcher::System system) { return system == ps5launcher::System::WiiU || ps5porpoise::HasCore((int)system); }

	// Why a side's game did not start, on that side
	void DidNotStart(ps5launcher::Status& status, ps5launcher::System system, const std::string& why)
	{
		switch (system)
		{
		case ps5launcher::System::N3ds: status.launchError3ds = why; break;
		case ps5launcher::System::Nds: status.launchErrorDs = why; break;
		case ps5launcher::System::Switch: status.launchErrorSwitch = why; break;
		case ps5launcher::System::Switch2: status.launchErrorSwitch2 = why; break;
		default: status.launchError = why; break; // the Wii U's, and every classic's
		}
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
		// one in a side's own folder is that side's, whatever else plays files that end the same
		for (int side = ps5retro::kFirst; side < ps5retro::kSideCount; side++)
			if (const auto& of = ps5retro::Of(side); path.starts_with(ps5paths::RetroGames(of.key, of.games) + "/") && ps5retro::HasExtension(of.key, path))
				return side;
		if (const int retro = ps5retro::IdentifySystem(path); ps5retro::IsRetro(retro))
			return retro;
		for (int side = 0; side < ps5launcher::kSideCount; side++)
			for (const ps5catalog::Entry& entry : ps5catalog::Games((ps5catalog::System)side))
				if (entry.game.path.string() == path)
					return side;
		std::string ending = std::filesystem::path(path).extension().string();
		for (char& c : ending)
			c = (char)std::tolower((unsigned char)c);
		using System = ps5launcher::System;
		static constexpr std::pair<const char*, System> kEndings[] = {{".wua", System::WiiU}, {".wud", System::WiiU}, {".wux", System::WiiU},
			{".wuhb", System::WiiU}, {".rpx", System::WiiU}, {".nds", System::Nds}, {".srl", System::Nds}, {".dsi", System::Nds}, {".3ds", System::N3ds},
			{".cci", System::N3ds}, {".cxi", System::N3ds}, {".3dsx", System::N3ds}, {".z3ds", System::N3ds}, {".zcci", System::N3ds}, {".zcxi", System::N3ds},
			{".z3dsx", System::N3ds}, {".nsp", System::Switch}, {".xci", System::Switch}, {".nro", System::Switch}, {".nup", System::Switch2}};
		for (const auto& [name, system] : kEndings)
			if (ending == name)
				return (int)system;
		return -1;
	}

	// What Settings change in Cemu's (port/main_ps5.cpp's)
	ps5emu::Options CemuOptions(const ps5settings::Launcher& settings)
	{
		ps5emu::Options options{settings.gamesFolder, settings.overlay, settings.volume, settings.upscaleFilter, settings.asyncShaders,
			settings.gamePadSpeaker, settings.shaderNotices,
			{settings.touchpadClick[0], settings.touchpadClick[1], settings.touchpadClick[2], settings.touchpadClick[3]}};
		options.overlayCorner = settings.overlayCorner;
		options.emulatorOptions = settings.cemuOptions;
		return options;
	}

	// A Wii U game, from its start to its end, in the window. Cemu starts one a process (its own End emulation
	// says so: it crashes after a few), so the next has the app start over for it (main)
	bool PlayWiiU(const ps5launcher::Choice& choice, const ps5settings::Launcher& settings, std::string& error)
	{
		ps5emu::Game game = choice.game;
		if (!choice.launchPath.empty())
			game.path = choice.launchPath; // an archived game's unpacked copy
		ps5emu::SetGameSettings(choice.game.titleId, settings); // its own controllers first, for their touchpad clicks
		ps5emu::ApplyOptions(CemuOptions(settings));
		ps5emu::SetReShade(settings.reshade);
		ps5window::Initialize(settings.wiiuOutput);
		ps5emu::SetPacksAside(choice.safe ? choice.game.titleId : 0);
		pcapp::SetInGame(true);
		const bool started = ps5emu::LaunchGame(game, error);
		if (started)
			ps5emu::RunGame(); // one that hangs as it stops starts the app over itself
		ps5emu::SetPacksAside(0); // the launcher shows them as they are
		if (!started)
			ps5emu::UseGameControllers(0, false, false); // the launcher's Controls are every game's
		pcapp::SetInGame(false);
		pcapp::SetTouchScreen(0, 0, 0, 0, 0);
		pcapp::ForgetNotices();
		pcapp::TakePointer();
		return started;
	}

	// A classic's, on its libretro core
	bool PlayClassic(const ps5launcher::Choice& choice, const ps5emu::Game& game, const ps5settings::Launcher& settings, std::string& error)
	{
		const int side = (int)choice.system;
		ps5libretro::SetResume(choice.resume);
		ps5libretro::SetSafe(choice.safe);
		const bool started = ps5libretro::LaunchGame(side, game, settings.retro[ps5retro::Slot(side)], error);
		if (started)
			ps5libretro::RunGame();
		pcapp::LetGoOfCore();
		return started;
	}

	// A Switch or Switch 2 game's: what became of it is in the file Eden or Lichii left (port/eden/eden.h), as on the console, with what its
	// menu changed. Error: why it did not start, or stopped
	bool PlaySwitch(const ps5emu::Game& game, const ps5settings::Launcher& settings, const std::vector<std::string>& copies, bool switch2, std::string& error)
	{
		const ps5cores::Played played = switch2 ? ps5eglantine::PlayInApp(game, settings, copies, error) : ps5eden::PlayInApp(game, settings, copies, {}, error);
		const bool ended = played == ps5cores::Played::Ended;
		const ps5eden::Result result = ps5eden::TakeResult();
		if (const std::string why = ps5eden::ResultMessage(result, switch2); !why.empty())
			error = why; // it says it better
		if (result.found)
			ps5eden::KeepMenuChanges(result);
		return ended;
	}

	// A game of an emulator that starts and ends as often as asked: from its start to its end, in the window.
	// False, with a reason, when it did not start
	bool Play(const ps5launcher::Choice& choice, const ps5settings::Launcher& settings, std::string& error)
	{
		ps5emu::Game game = choice.game;
		if (!choice.launchPath.empty())
			game.path = choice.launchPath; // an archived game's unpacked copy
		pcapp::SetInGame(true);
		bool started = false;
		if (choice.system == ps5launcher::System::Nds)
		{
			ps5melonds::SetResume(choice.resume);
			ps5melonds::SetSafe(choice.safe);
			started = ps5melonds::LaunchGame(game, settings.nds, error);
			if (started)
				ps5melonds::RunGame();
		}
		else if (choice.system == ps5launcher::System::N3ds)
		{
			ps5azahar::SetResume(choice.resume);
			ps5azahar::SetSafe(choice.safe);
			started = ps5azahar::LaunchGame(game, settings.n3ds, error);
			if (started)
				ps5azahar::RunGame();
		}
		else if (choice.system == ps5launcher::System::Switch || choice.system == ps5launcher::System::Switch2)
			started = PlaySwitch(game, settings, choice.launchAddOns, choice.system == ps5launcher::System::Switch2, error);
		else if (ps5porpoise::HasCore((int)choice.system))
			started = ps5porpoise::PlayInApp((int)choice.system, game.path.string(), {}, error) == ps5cores::Played::Ended;
		else
			started = PlayClassic(choice, game, settings, error);
		pcapp::SetInGame(false);
		pcapp::SetTouchScreen(0, 0, 0, 0, 0);
		pcapp::ForgetNotices();
		pcapp::TakePointer(); // what was clicked during the game is no click in the launcher
		return started;
	}
}

int main(int argc, char* argv[])
{
	bool fullscreen = false;
	int width = 1600, height = 900, atX = 0, atY = 0;
	bool placed = false;
	std::optional<bool> gameSafe;
	std::string gameFile, gameSide;
	for (int i = 1; i < argc; i++)
	{
		if (!std::strcmp(argv[i], "--fullscreen"))
			fullscreen = true;
		else if (!std::strcmp(argv[i], "--window") && i + 1 < argc && std::sscanf(argv[i + 1], "%dx%d", &width, &height) == 2)
			i++;
		else if (!std::strcmp(argv[i], "--at") && i + 1 < argc && std::sscanf(argv[i + 1], "%d,%d", &atX, &atY) == 2)
			placed = true, i++;
		else if (!std::strcmp(argv[i], "--after") && i + 1 < argc)
			pcapp::WaitFor(argv[++i]); // the app started over (platform::StartOver): the one before has its files and the GPU
		else if (!std::strcmp(argv[i], "--safe-start") || !std::strcmp(argv[i], "--as-usual"))
			gameSafe = !std::strcmp(argv[i], "--safe-start");
		else if (!std::strcmp(argv[i], "--side") && i + 1 < argc)
			gameSide = argv[++i];
		else if (argv[i][0] != '-' && gameFile.empty())
			gameFile = argv[i];
		else
		{
			std::fprintf(stderr, "playtendeux [--fullscreen] [--window WIDTHxHEIGHT] [--at X,Y] [--side NAME] [--safe-start | --as-usual] [GAME]\n");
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

	if (placed)
		pcapp::Place(atX, atY);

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
	// a place for every system's games from the first start: an empty folder there is an empty library, and none an error
	{
		std::error_code ec;
		for (const char* side : {"wiiu", "3ds", "ds", "switch", "switch2"})
			std::filesystem::create_directories(ps5settings::DefaultGamesFolder(side), ec);
		for (const ps5retro::System& system : ps5retro::kSystems)
			std::filesystem::create_directories(ps5settings::DefaultGamesFolder(system.key), ec);
		for (const bool switch2 : {false, true}) // and for what a Switch is asked for first
			for (const char* child : {"keys", "firmware"})
				std::filesystem::create_directories(ps5eden::Files(child, switch2), ec);
	}
	ps5lang::SetButtonNames(pcapp::ButtonNames());
	ps5lang::Load(settings.ui.language);
	ps5pad::Init();
	ps5pad::SetVibrationEnabled(settings.rumble);

	ps5launcher::Status status;
	status.folders = folders; // what the start did of the one folder, said once (the shell)
	status.diagnostics = {std::string("Playtendeux ") + PS5CEMU_VERSION + " on " + SDL_GetPlatform(), "Data folder: " + ps5paths::Root(),
		"Log: " + ps5paths::Logs()};
	// the sides whose emulators are not here yet say so
	for (const auto& [system, notice] : {std::pair{ps5launcher::System::N3ds, &status.notice3ds}, {ps5launcher::System::Nds, &status.noticeDs},
			 {ps5launcher::System::Switch, &status.noticeSwitch}, {ps5launcher::System::Switch2, &status.noticeSwitch2}})
		if (!Plays(system))
			*notice = NotYet();
	for (size_t i = 0; i < ps5retro::kSystems.size(); i++)
		if (!Plays((ps5launcher::System)(ps5retro::kFirst + (int)i)))
			status.noticeRetro[i] = NotYet();
	// what has played its one game: the next of it starts the app over, which the launcher's animation leaves to it. (The
	// GameCube's and the Wii's is one emulator)
	bool wiiuPlayed = false, porpoisePlayed = false;
	const auto spent = [&](ps5launcher::System system) { return OncePerRun(system) && (system == ps5launcher::System::WiiU ? wiiuPlayed : porpoisePlayed); };
	status.leaves = [&spent](const ps5launcher::Choice& choice) { return spent(choice.system); };
	// a game that could not start after its renderer did, and the app was started over to say so
	if (!settings.launchError.empty())
	{
		const std::string why = std::exchange(settings.launchError, {});
		auto system = ps5launcher::System::WiiU;
		for (int i = 0; i < ps5launcher::kSideCount; i++)
			if (settings.side == ps5launcher::SideName((ps5launcher::System)i))
				system = (ps5launcher::System)i;
		DidNotStart(status, system, why);
		ps5settings::Save(settings);
	}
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
			// one from outside its system's games folder: its own is looked through too, until the app is closed
			const std::string folder = std::filesystem::path(path).parent_path().generic_string();
			if (!ps5found::detail::Inside(folder, ps5settings::DefaultGamesFolder(ps5launcher::SideName((ps5launcher::System)side))))
				ps5found::Opened(ps5launcher::SideName((ps5launcher::System)side), folder);
			status.autoLaunch = path;
			status.autoLaunchSide = (ps5launcher::System)side;
			status.autoLaunchSafe = gameSafe;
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
			else if (!status.coreReady && !status.coreStarting)
			{
				// Cemu's library loads on a thread of its own, and the launcher asks how it is (ps5emu::CoreStarted)
				status.coreStarting = true;
				ps5emu::StartCore(CemuOptions(settings));
			}
		}, choice);
		// nothing of the launcher's runs beside a game
		ps5emu::FinishCoreStart();
		ps5compat::StopFetch();
		ps5packs::Stop();
		ps5mods::Stop();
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
			const bool wiiu = choice->system == ps5launcher::System::WiiU;
			if (spent(choice->system))
			{
				ps5log::Line("[main] a second {} game: the app starts over for it", ps5launcher::SideTitle(choice->system));
				ps5settings::Save(settings);
				ps5catalog::Save();
				platform::StartOver({"--side", ps5launcher::SideName(choice->system), choice->safe ? "--safe-start" : "--as-usual", choice->game.path.string()});
			}
			const char* side = ps5launcher::SideName(choice->system);
			const uint64_t titleId = choice->game.titleId;
			ps5settings::Save(settings); // a start that crashes comes back to this side
			const ps5settings::Launcher forGame = choice->safe ? ps5settings::Plain(settings, side, titleId) : ps5settings::ForGame(settings, side, titleId);
			ps5safestart::Begin(ps5paths::SafeStarts(), ps5settings::GameKey(side, titleId), choice->safe);
			ps5pad::SetTurbo(ps5pad::ButtonNamed(ps5settings::Handheld(forGame, side).turbo));
			for (int player = 0; player < ps5pad::kMaxPlayers; player++)
				ps5pad::SetTouchpadButton(player, false);
			std::string why;
			const bool played = wiiu ? PlayWiiU(*choice, forGame, why) : Play(*choice, forGame, why);
			ps5pad::SetTurbo(0); // the game's turbo button is not the launcher's
			ps5safestart::Ended(ps5paths::SafeStarts(), false); // one that did not start is not one that crashed
			settings = ps5settings::Load(); // the game's menu may have changed some
			settings.side = side;
			if (played)
				ps5log::Line("[main] {} played for {} min", choice->game.name, ps5catalog::Ended((ps5catalog::System)(int)choice->system, titleId, std::time(nullptr)));
			else
			{
				ps5log::Line("[main] {} did not start: {}", choice->game.name, why);
				DidNotStart(status, choice->system, why);
			}
			ps5catalog::Save();
			if (wiiu)
				wiiuPlayed = ps5emu::RendererStarted() || played;
			else if (OncePerRun(choice->system))
				porpoisePlayed = true;
			if (!played)
			{
				const bool halfStarted = wiiu ? wiiuPlayed : choice->system == ps5launcher::System::N3ds && ps5azahar::CoreTouched();
				if (halfStarted)
				{
					// an emulator is half started: why, from a fresh process
					settings.launchError = why;
					ps5settings::Save(settings);
					platform::StartOver();
				}
			}
			ps5settings::Save(settings);
			if (pcapp::Closed())
				break;
			continue;
		}
		// a game whose emulator is not here yet: said once on its side, the launcher back
		DidNotStart(status, choice->system, NotYet());
		ps5settings::Save(settings);
	}
	ps5catalog::Save();
	ps5emu::FinishCoreStart(); // its settings are written
	ps5log::FlushAll();
	if (!wiiuPlayed) // Cemu's renderer has the window's Vulkan yet
		pcapp::Finish();
	// everything is saved as it changes: nothing of the emulators' is taken apart, with threads of theirs running
	pcapp::End();
}
