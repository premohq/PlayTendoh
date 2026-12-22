// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux on the Switch 2 (docs/SWITCH2.md): main_ps5.cpp's start, without the PS5's, as
// port/desktop/main.cpp is a computer's. The app is homebrew (playtendeux.nro, switch2/CMakeLists.txt),
// started from the Homebrew Menu; its data is where the PS5 keeps it, on the SD card (/data/playtendeux and
// the systems' folders beside it), and the launcher runs until a game is chosen. The Switch's and the
// Switch 2's games are the console's own: the console starts the one chosen as the app ends
// (switch2/installed.cpp). Any other plays where its emulator is ported (the checklist in
// docs/SWITCH2.md), and otherwise the launcher says so and opens again.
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
#include "../ps5/privilege.h"
#include "../retro/library.h"
#include "../retro/registry.h"

#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace
{
	// What a side not ported yet says on its Library (docs/SWITCH2.md's checklist)
	std::string NotYet()
	{
		return ps5lang::Tr("This system's emulator is not in the Switch 2 version of Playtendeux yet. Its games, settings and saves stay as they are.");
	}

	bool Plays(ps5launcher::System system)
	{
		const int side = (int)system;
		return ps5retro::IsRetro(side) && ps5libretro::Plays(side);
	}
}

int main(int, char**)
{
	std::string error;
	if (!ps5switch2::Start(error))
	{
		std::fprintf(stderr, "Playtendeux cannot start: %s\n", error.c_str());
		return 1;
	}

	ps5paths::detail::AppDirSlot() = ps5switch2::ProgramFolder();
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
	ps5log::Line("[main] Playtendeux {} on the Switch 2, firmware {}: {}", PS5CEMU_VERSION, ps5switch2::Firmware(), ps5privilege::Current().summary);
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
	status.diagnostics = {std::string("Playtendeux ") + PS5CEMU_VERSION + " on the Switch 2", ps5lang::TrF("Firmware {0}", ps5switch2::Firmware()),
		"Data folder: " + ps5paths::Root(), "Log: " + ps5paths::Logs()};
	// the sides whose emulators are not here yet say so (the libretro sides' cores come with port/libretro);
	// the Switch's and the Switch 2's games are the console's own (switch2/installed.cpp)
	status.notice = status.notice3ds = status.noticeDs = NotYet();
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
			break;
		}
		ps5log::Line("[main] chosen: {} ({} side)", choice->game.name, ps5launcher::SideTitle(choice->system));
		settings = ps5settings::Load();
		settings.side = ps5launcher::SideName(choice->system);
		// one of the console's own games: the console starts it once the app has ended
		if (ps5eden::ConsolePlays(choice->game))
		{
			const bool switch2 = choice->system == ps5launcher::System::Switch2;
			std::string error;
			if (ps5switch2::StartGame(choice->game.titleId, error))
			{
				ps5log::Line("[main] the console starts {:016X}; the app ends", choice->game.titleId);
				ps5settings::Save(settings);
				break;
			}
			ps5log::Line("[main] the console did not start {:016X}: {}", choice->game.titleId, error);
			(switch2 ? status.launchErrorSwitch2 : status.launchErrorSwitch) =
				switch2 ? ps5lang::TrF("The Switch 2 game did not start or stopped: {0}", error) : ps5lang::TrF("The Switch game did not start or stopped: {0}", error);
			ps5settings::Save(settings);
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
	ps5switch2::Finish();
	return 0;
}
