// SPDX-License-Identifier: GPL-3.0-or-later
// PS5-ECAM: the Switch side's games, which Eden plays in a program of its own (eden/eboot.bin in
// the app's folder: ProsperoEdenX, premohq's fork of Sword's ProsperoEden, built by
// tools/build-eden.sh), for the launcher.
//
// Eden's data is where its program keeps it, /data/eden: keys/ (prod.keys, title.keys),
// firmware/, roms/ (the games: .nsp and .xci files, alone or in a folder per game with its update
// and DLC), updates/, mods/, covers/ and config/prosperoeden.json. Its game files folder may be
// another (prosperoeden.json's game_files, or a standalone ProsperoEden's /data/prosperoeden while
// ours has no keys): GameFilesFolder finds it as Eden does.
//
// With the player's keys the launcher reads each file as Eden does (nx_files.h): its title ID, whether
// it is a game, an update or DLC, its own name and its icon, which it keeps where Eden keeps its own
// (covers/, keyed by the file's path in roms/), so both show them. What it read of each file is kept in
// cache/switch-games.txt until the file changes. Without keys, or for a file they do not open, a game
// is named by its file, and its title ID is the one in its name ("Game [0100ABCD12345000].nsp"), else
// one made from its path (kIdTag). Its GameTDB ID (gameId: box art, the About page) is the game
// GameTDB has by its name, else by its file's (gameinfo.h, FindByTitle).

#pragma once

#include "../app/emulator.h"
#include "../app/game_archives.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ps5eden
{
	// Eden's data folder (keys/, firmware/, roms/, covers/, config/), as its program has it
	std::string DataFolder();
	// Eden's covers and logs: in DataFolder before an install has chosen the one folder, with the launcher's in it
	// (ecam_layout::EdenCovers, EdenLogs, as Eden's program has them)
	std::string CoversFolder();
	std::string LogsFolder();
	// The Switch side's default games folder: Eden's roms/
	std::string DefaultGamesFolder(bool switch2Side = false);
	// The game files folder Eden uses (keys/, firmware/, roms/): its saved choice, else ours, else a
	// standalone ProsperoEden's when only that has keys
	// In the one folder (app/folders.h), unless one was chosen: system/switch, where its keys/ and firmware/ are
	std::string GameFilesFolder();
	std::string GameFilesFolder(bool switch2Side);
	// A child of the game files folder ("keys", "roms", "updates", "mods", "cheats/0100..."): where it is, in the
	// one folder each in its part (ecam_layout::SwitchFiles), else in the game files folder
	std::string Files(const std::string& child, bool switch2Side = false);
	// Lichii's own /data/eglantineps5, for Switch 2 keys, firmware, updates, DLC and games
	std::string Switch2FilesFolder();
	// The games folder a scan of folder looks in: Eden's roms/ for the default one
	std::string ScanFolder(const std::string& folder, bool switch2Side = false);
	// The folder the Switch side lists a game from: its games folder (folder, as in its settings), or one
	// Playtendeux found by itself (app/found_folders.h). And the game's own folder there, whose mods, cheats and
	// post-processing are its own; empty for a game directly in it (addons.h)
	std::string ListedFrom(const std::string& game, const std::string& folder);
	std::string OwnFolder(const std::string& game, const std::string& folder);
	bool KeysFound();	  // prod.keys in Eden's keys/
	bool FirmwareFound(); // anything in Eden's firmware/
	// Where Eden loads Lossless Scaling's frame generation from, the player's own copy of the
	// program's Lossless.dll (its user/lossless/, #81); and whether it is there
	std::string LosslessFile();
	bool LosslessFound();
	// Whether the app has the Switch side's program (eden/eboot.bin in its folder)
	bool Available();

	// Switch packages the shared scanner discovers: .nsp and .xci for Switch, .nup for Switch 2
	bool IsSwitchFile(const std::string& name);
	// A game folder's ExeFS main ("<game>/exefs/main", exefs/ in any case, main.npdm beside it in the
	// folder): how a Switch 2 title is played (eden-nx2, patches/eden 0022). Its folder is the game's,
	// with its RomFS in romfs/; its title ID is main.npdm's, its format "Switch 2" (or "ExeFS", a Switch
	// game dumped so).
	bool IsExeFsMain(const std::string& path);
	// The title IDs made for games whose names have none: their top byte, which no Switch title has
	constexpr uint64_t kIdTag = 0x5Aull << 56;
	inline bool IsMadeId(uint64_t titleId) { return (titleId >> 56) == (kIdTag >> 56); }

	// Looks for games in a folder (the files in it, and those in its folders: a folder per game), on a
	// thread of its own
	void StartScan(const std::string& folder, bool switch2Side = false);
	bool Scanning();
	// What the last scan found, sorted by name
	std::vector<ps5emu::Game> ListGames(bool switch2Only = false);
	// The update and DLC files the last scan gave a game, in its games folder (Eden's updates/ and dlc/
	// it reads by itself), updates first: '|' between them, at most maxLength characters (addons.h)
	std::vector<std::string> AddOnFiles(const ps5emu::Game& game, size_t maxLength);
	// The files of a game that are on a network share, which its program cannot read: to copy to the PS5
	// before it starts (ps5archive::Copy, #101). The game's own first, when it is there, then on the Switch
	// side the mods, cheats and post-processing in its own folder, its newest update and its DLC (Lichii takes
	// those from its own folders). folder: the side's games
	// folder, whose list may be its last look's. Empty: the game starts from where it is
	std::vector<ps5archive::Shared> SharedFiles(const ps5emu::Game& game, const std::string& folder, bool switch2Side);
	// The games in a folder, as the scan finds them: -1 when it cannot be read
	int CountGames(const std::string& folder, bool switch2Only = false);

	// A game's cover as Eden keeps it (a TGA in its covers/), once it or the launcher has read the
	// game's icon; else empty
	std::string CoverPath(const ps5emu::Game& game);
	// How many covers the launcher has read from games' files since the start: the Switch side looks
	// for its games' covers again when it changes (a scan reads them after listing the games)
	uint32_t CoverArrivals();
	// A picture of the game's own beside it (<its name>.png or .jpg, or cover.png or .jpg in its
	// folder), the box art the launcher shows; else empty
	std::string BoxArt(const ps5emu::Game& game);

	// Where the app runs on a Switch 2 (docs/SWITCH2.md) the console plays the Switch's games and its own:
	// the two sides list those it has installed (port/switch2/installed.cpp), each by its title ID
	// ("installed:/0100ABCD12345000"), named as the console names it and with its icon as its cover, and
	// start them as the console's HOME Menu does, with no keys and no Eden or Lichii. Elsewhere there are none
#ifdef PLAYTENDEUX_SWITCH2
	constexpr bool kConsoleGames = true;
#else
	constexpr bool kConsoleGames = false;
#endif
	constexpr const char* kInstalled = "installed:/";
	inline bool ConsolePlays(const ps5emu::Game& game) { return kConsoleGames && game.path.string().rfind(kInstalled, 0) == 0; }
#ifdef PLAYTENDEUX_SWITCH2
	struct InstalledGame
	{
		ps5emu::Game game;
		std::vector<uint8_t> icon; // a JPEG
	};
	std::vector<InstalledGame> InstalledGames();
#endif
}
