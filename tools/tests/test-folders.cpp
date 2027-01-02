// SPDX-License-Identifier: GPL-3.0-or-later
// app/folders.cpp on a PC: 6.0's one folder, in a folder of its own as /data (PS5CEMU_DATA, its playtendeux as
// /data/playtendeux). Each layout from before moved in (every file where it should be, nothing lost or changed,
// a dropped game, a chosen folder and the folders other apps read left where they are), Put back giving the same
// files again, Keep moving nothing, a file in the way keeping its console where it was, a new install given the
// one folder at once, a power cut after each rename finished by the next start, and ps5paths answering from
// folders.txt. One scenario a run (ps5paths keeps some answers for its process): tools/tests/test-folders.sh.
// Prints PASS lines; exits 1 on a failure.
#include "app/folders.h"
#include "app/paths.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;

#ifdef REFUSED_LSTAT
// /data as ShadowMountPlus 1.7 mounts it into an app without a HEN: every lstat refused with EPERM, stat answered
extern "C" int __wrap_lstat(const char*, struct stat*)
{
	errno = EPERM;
	return -1;
}
#endif

// a power cut: the move stops before the rename after the next cut ones (app/folders.cpp's PS5FOLDERS_TEST)
struct Cut
{
};
static int s_cut = -1;
void FoldersTestStep()
{
	if (s_cut >= 0 && s_cut-- == 0)
		throw Cut{};
}

static void Check(bool ok, const std::string& what)
{
	if (!ok)
		throw std::runtime_error(what);
	std::cout << "PASS  " << what << '\n';
}

static void Put(const fs::path& path, const std::string& text)
{
	fs::create_directories(path.parent_path());
	std::ofstream(path) << text;
}

static std::string Read(const fs::path& path)
{
	std::ifstream file(path);
	std::stringstream text;
	text << file.rdbuf();
	return text.str();
}

// every file under base, by its path in it, with what it holds (the move's own files left out)
static std::map<std::string, std::string> Files(const fs::path& base)
{
	std::map<std::string, std::string> files;
	for (const auto& entry : fs::recursive_directory_iterator(base))
	{
		const std::string name = entry.path().filename().string();
		if (entry.is_regular_file() && name != "folders.txt" && name != "folders-moving.txt" && name != "folders-request.txt")
			files[fs::relative(entry.path(), base).string()] = Read(entry.path());
	}
	return files;
}

// The same files, wherever they are: what a move may not change
static std::multiset<std::string> Contents(const std::map<std::string, std::string>& files)
{
	std::multiset<std::string> contents;
	for (const auto& [path, text] : files)
		contents.insert(text);
	return contents;
}

// An install from 5.x: each system in its own folder in /data, the classics' beside them, the launcher's in
// playtendeux with a game the player dropped there
static void Separate(const fs::path& data)
{
	const fs::path cemu = data / "cemu", azahar = data / "azahar", melonds = data / "melonds", eden = data / "eden";
	for (const fs::path& folder : {cemu, azahar, melonds, eden})
		Put(folder / ecam_layout::kMarker, ecam_layout::kVersion);
	Put(cemu / "games/Zelda.wua", "wua");
	Put(cemu / "updates/Zelda-update/meta/meta.xml", "update");
	Put(cemu / "mlc01/usr/save/00050000/101c9400/user/80000001/game.sav", "wiiu save");
	Put(cemu / "mlc01/usr/save/system/act/80000001/account.dat", "account");
	Put(cemu / "mlc01/sys/title/0005001b/10056000/content/x", "system title");
	Put(cemu / "mlc01/usr/title/0005000e/101c9400/content/y", "installed update");
	Put(cemu / "graphicPacks/downloadedGraphicPacks/BotW/rules.txt", "pack");
	Put(cemu / "keys.txt", "# disc keys\nabc");
	Put(cemu / "otp.bin", "otp");
	Put(cemu / "settings.xml", "<content><mlc_path>" + (cemu / "mlc01").string() + "</mlc_path></content>");
	Put(cemu / "log.txt", "cemu log");
	const std::string ids = "sdmc/Nintendo 3DS/00000000000000000000000000000000/00000000000000000000000000000000";
	Put(azahar / "games/Pokemon.3ds", "3ds");
	Put(azahar / (ids + "/title/00040000/00055d00/data/00000001/main"), "3ds save");
	Put(azahar / (ids + "/title/00040000/00055d00/content/00000000.app"), "installed 3ds game");
	Put(azahar / (ids + "/extdata/00000000/00000a9b/data"), "extdata");
	Put(azahar / "states/0004000000055D00.01.cst", "3ds state");
	Put(azahar / "load/mods/0004000000055D00/romfs/x", "3ds mod");
	Put(azahar / "cheats/0004000000055D00.txt", "3ds cheat");
	Put(azahar / "sysdata/aes_keys.txt", "aes");
	Put(azahar / "nand/data/00000000000000000000000000000000/sysdata/x", "3ds system save");
	Put(melonds / "games/Mario.nds", "nds");
	Put(melonds / "saves/Mario.sav", "ds save");
	Put(melonds / "states/Mario.ml1", "ds state");
	Put(melonds / "bios/bios7.bin", "bios7");
	Put(melonds / "cheats/Mario.mch", "ds cheat");
	Put(melonds / "slot2/Mario.gba", "slot-2 cartridge");
	Put(eden / "roms/Mario Odyssey.nsp", "nsp");
	Put(eden / "updates/Mario Odyssey v1.3.nsp", "switch update");
	Put(eden / "keys/prod.keys", "prod");
	Put(eden / "firmware/a.nca", "firmware");
	Put(eden / "user/nand/user/save/0000000000000000/0123456789ABCDEF0123456789ABCDEF/0100000000010000/save.bin", "switch save");
	Put(eden / "user/nand/system/save/8000000000000010/su/avators/profiles.dat", "profiles");
	Put(eden / "user/nand/system/save/8000000000000050/x", "switch system save");
	Put(eden / "config/prosperoeden.json", "{\"theme\": 1}");
	Put(eden / "mods/0100000000010000/60fps/exefs/x", "switch mod");
	Put(eden / "covers/12345678.tga", "switch cover");
	Put(eden / "logs/stderr.log", "switch log");
	Put(data / "PS5SNES/games/Mario World.sfc", "sfc");
	Put(data / "PS5SNES/saves/Mario World.srm", "snes save");
	Put(data / "PS5SNES/states/Mario World.state", "snes state");
	Put(data / "PS5SNES/system/BS-X.bin", "bsx");
	Put(data / "PS5GBC/games/Tetris.gb", "gb");
	Put(data / "PS5GBC/saves/Tetris.srm", "gb save");
	Put(data / "PS5iQue/games/Sin and Punishment.z64", "ique");
	Put(data / "porpoise/games/GameCube/Melee.iso", "iso");
	Put(data / "playtendeux/ps5cemu.json", "{}");
	Put(data / "playtendeux/logs/boot.log", "boot");
	Put(data / "playtendeux/covers/1.tga", "cover");
	Put(data / "playtendeux/cache/radv/x", "radv");
	Put(data / "playtendeux/my games/Splatoon.wua", "dropped");
}

// An install from before 5.0: Cemu's files at the top of the launcher's folder, the others in it
static void Legacy(const fs::path& data)
{
	const fs::path root = data / "playtendeux";
	Put(root / "settings.xml", "<content><mlc_path>/data/ps5cemu/mlc01</mlc_path></content>");
	Put(root / "mlc01/usr/save/00050000/101c9400/user/80000001/game.sav", "wiiu save");
	Put(root / "mlc01/sys/title/x", "system title");
	Put(root / "games/Zelda.wua", "wua");
	Put(root / "keys.txt", "keys");
	Put(root / "graphicPacks/x/rules.txt", "pack");
	Put(root / "cache/shaderCache/transferable/x.bin", "shaders");
	Put(root / "cache/radv/y", "radv");
	Put(root / "azahar/games/Pokemon.3ds", "3ds");
	Put(root / "melonds/saves/Mario.sav", "ds save");
	Put(root / "eden/roms/Odyssey.xci", "xci");
	Put(root / "ps5cemu.json", "{}");
}

static bool Exists(const fs::path& path)
{
	std::error_code ec;
	return fs::exists(fs::symlink_status(path, ec));
}

static std::vector<std::string> s_log;
static ps5folders::Outcome Start(const fs::path& data)
{
	s_log.clear();
	return ps5folders::Start((data / "playtendeux").string(), (data / "playtendeux").string(), s_log);
}

// After a move from Separate: every file where it should be
static void Moved(const fs::path& data, const std::string& what)
{
	const fs::path root = data / "playtendeux";
	const std::string ids = "Nintendo 3DS/00000000000000000000000000000000/00000000000000000000000000000000";
	const std::map<std::string, std::string> want = {
		{"roms/wiiu/Zelda.wua", "wua"},
		{"roms/wiiu/updates/Zelda-update/meta/meta.xml", "update"},
		{"saves/wiiu/00050000/101c9400/user/80000001/game.sav", "wiiu save"},
		{"saves/wiiu/system/act/80000001/account.dat", "account"},
		{"cores/cemu/mlc01/sys/title/0005001b/10056000/content/x", "system title"},
		{"cores/cemu/mlc01/usr/title/0005000e/101c9400/content/y", "installed update"},
		{"mods/wiiu/downloadedGraphicPacks/BotW/rules.txt", "pack"},
		{"system/wiiu/keys.txt", "# disc keys\nabc"},
		{"system/wiiu/otp.bin", "otp"},
		{"cores/cemu/log.txt", "cemu log"},
		{"roms/3ds/Pokemon.3ds", "3ds"},
		{"saves/3ds/" + ids + "/title/00040000/00055d00/data/00000001/main", "3ds save"},
		{"cores/azahar/sdmc/" + ids + "/title/00040000/00055d00/content/00000000.app", "installed 3ds game"},
		{"saves/3ds/" + ids + "/extdata/00000000/00000a9b/data", "extdata"},
		{"saves/3ds/states/0004000000055D00.01.cst", "3ds state"},
		{"mods/3ds/mods/0004000000055D00/romfs/x", "3ds mod"},
		{"mods/3ds/cheats/0004000000055D00.txt", "3ds cheat"},
		{"system/3ds/aes_keys.txt", "aes"},
		{"cores/azahar/nand/data/00000000000000000000000000000000/sysdata/x", "3ds system save"},
		{"roms/ds/Mario.nds", "nds"},
		{"saves/ds/Mario.sav", "ds save"},
		{"saves/ds/states/Mario.ml1", "ds state"},
		{"system/ds/bios7.bin", "bios7"},
		{"mods/ds/cheats/Mario.mch", "ds cheat"},
		{"roms/ds/slot2/Mario.gba", "slot-2 cartridge"},
		{"roms/switch/Mario Odyssey.nsp", "nsp"},
		{"roms/switch/updates/Mario Odyssey v1.3.nsp", "switch update"},
		{"system/switch/keys/prod.keys", "prod"},
		{"system/switch/firmware/a.nca", "firmware"},
		{"saves/switch/user/save/0000000000000000/0123456789ABCDEF0123456789ABCDEF/0100000000010000/save.bin", "switch save"},
		{"cores/eden/user/nand/system/save/8000000000000010/su/avators/profiles.dat", "profiles"},
		{"saves/switch/system/save/8000000000000050/x", "switch system save"},
		{"mods/switch/0100000000010000/60fps/exefs/x", "switch mod"},
		{"launcher/covers/switch/12345678.tga", "switch cover"},
		{"launcher/logs/eden/stderr.log", "switch log"},
		{"roms/snes/Mario World.sfc", "sfc"},
		{"saves/snes/Mario World.srm", "snes save"},
		{"saves/snes/states/Mario World.state", "snes state"},
		{"system/snes/BS-X.bin", "bsx"},
		{"roms/ique/Sin and Punishment.z64", "ique"},
		{"launcher/ps5cemu.json", "{}"},
		{"launcher/logs/boot.log", "boot"},
		{"launcher/covers/1.tga", "cover"},
		{"launcher/cache/radv/x", "radv"},
		{"my games/Splatoon.wua", "dropped"},
	};
	bool all = true;
	for (const auto& [path, text] : want)
		if (!Exists(root / path) || Read(root / path) != text)
		{
			std::cout << "      missing or changed: " << path << '\n';
			all = false;
		}
	Check(all, what + ": every file where it should be in the one folder, as it was");
	Check(!Exists(data / "cemu") && !Exists(data / "azahar") && !Exists(data / "melonds") && !Exists(data / "eden") && !Exists(data / "PS5SNES") &&
			  !Exists(data / "PS5iQue"),
		what + ": the systems' own folders and the classics' Playtendeux made are gone from /data");
	Check(Read(data / "PS5GBC/games/Tetris.gb") == "gb" && Read(data / "PS5GBC/saves/Tetris.srm") == "gb save" &&
			  Read(data / "porpoise/games/GameCube/Melee.iso") == "iso",
		what + ": the folders other apps read (PS5GBC, porpoise) left where they are");
}

static void Scenario(const std::string& mode, const fs::path& data)
{
	const fs::path root = data / "playtendeux";
	const std::string rootText = root.string();
	if (mode == "fresh")
	{
		// a new install's first start: not even the data folder yet
		const auto outcome = Start(data);
		Check(outcome.decided && ecam_layout::ReadFolders(rootText).decided, "a new install: the one folder at its first start, unasked");
		Check(ecam_layout::ReadFolders(rootText).at.empty(), "nothing kept elsewhere");
		ps5paths::DecideSystemRoots();
		Check(ps5paths::CemuRoot() == rootText + "/cores/cemu" && ps5paths::Azahar() == rootText + "/cores/azahar" &&
				  ps5paths::MelonDs() == rootText + "/cores/melonds" && ps5paths::Eden() == rootText + "/cores/eden",
			"each emulator's own files in cores/<emulator>");
		Check(ps5paths::Games() == rootText + "/roms/wiiu" && ps5paths::WiiUSaves() == rootText + "/saves/wiiu" &&
				  ps5paths::WiiUMods() == rootText + "/mods/wiiu" && ps5paths::DiscKeys() == rootText + "/system/wiiu/keys.txt",
			"the Wii U's games, saves, graphic packs and keys in roms/, saves/, mods/, system/");
		Check(ps5paths::N3dsSaves() == rootText + "/saves/3ds" && ps5paths::NdsStates() == rootText + "/saves/ds/states" &&
				  ps5paths::SwitchSaves() == rootText + "/saves/switch" && ps5paths::RetroSaves("snes", "/data/PS5SNES") == rootText + "/saves/snes",
			"every console's saves in saves/<console>");
		Check(ps5paths::LauncherSettings() == rootText + "/launcher/ps5cemu.json" && ps5paths::Logs() == rootText + "/launcher/logs",
			"the launcher's own in launcher/");
		Check(ecam_layout::SwitchFiles(ps5paths::Folders(), "keys/prod.keys") == rootText + "/system/switch/keys/prod.keys" &&
				  ecam_layout::SwitchFiles(ps5paths::Folders(), "updates") == rootText + "/roms/switch/updates" &&
				  ecam_layout::SwitchFiles(ps5paths::Folders(), "cheats") == rootText + "/mods/switch/cheats",
			"the Switch's game files (Eden's program reads the same) in system/, roms/, mods/");
		Check(ecam_layout::EdenCovers(ps5paths::Folders(), ps5paths::Eden()) == rootText + "/launcher/covers/switch" &&
				  ecam_layout::EdenLogs(ps5paths::Folders(), ps5paths::Eden()) == rootText + "/launcher/logs/eden" && ps5paths::NdsSlot2() == rootText + "/roms/ds/slot2",
			"Eden's covers and logs with the launcher's, the DS's Slot-2 games with its games");
	}
	else if (mode == "scaffolding")
	{
		// 6.0 nightly's new installs: the four systems' empty folders in the data folder (DefaultTogether), nothing else
		for (const char* folder : {"cemu", "azahar/games", "melonds/saves", "eden/keys"})
			fs::create_directories(root / folder);
		fs::create_directories(data / "PS5SNES/saves");
		const auto outcome = Start(data);
		Check(outcome.decided, "an install with nothing to move: the one folder at once, unasked");
		Check(!Exists(root / "cemu") && !Exists(root / "azahar") && !Exists(root / "melonds") && !Exists(root / "eden") && !Exists(data / "PS5SNES"),
			"the empty folders earlier starts made, removed");
	}
	else if (mode == "launcher-only")
	{
		// the same with the launcher's own settings and logs: something to move, so asked first
		for (const char* folder : {"cemu", "azahar/games", "melonds/saves", "eden/keys"})
			fs::create_directories(root / folder);
		Put(root / "ps5cemu.json", "{}");
		Put(root / "logs/boot.log", "boot");
		auto outcome = Start(data);
		Check(!outcome.decided && !ecam_layout::ReadFolders(rootText).decided && Read(root / "ps5cemu.json") == "{}" && Exists(root / "cemu"),
			"the launcher's own files alone to move: nothing moved, nothing decided, until asked");
		Check(ps5folders::Look(rootText, rootText).Moves(false), "Look: there is something to move (the sheet asks)");
		ps5folders::Ask(rootText, ps5folders::Request::Move);
		outcome = Start(data);
		Check(outcome.decided && Read(root / "launcher/ps5cemu.json") == "{}" && Read(root / "launcher/logs/boot.log") == "boot" && !Exists(root / "cemu"),
			"Move: the launcher's own files in launcher/, the empty folders removed");
	}
	else if (mode == "separate")
	{
		Separate(data);
		const auto before = Files(data);
		auto outcome = Start(data);
		Check(!outcome.decided && !ecam_layout::ReadFolders(rootText).decided && Files(data) == before,
			"an install from before, not asked yet: nothing moved, nothing decided");
		const ps5folders::Plan plan = ps5folders::Look(rootText, rootText);
		Check(plan.Moves(false) && plan.Shared(), "Look: there is something to move, and folders other apps read");
		Check(ps5folders::Ask(rootText, ps5folders::Request::Move), "Move asked for");
		outcome = Start(data);
		Check(outcome.decided && !outcome.moved.empty(), "the next start moves");
		Moved(data, "Move");
		const auto after = Files(data);
		Check(Contents(after) == Contents(before) && after.size() == before.size(), "Move: no file lost, added or changed");
		const ecam_layout::Folders folders = ecam_layout::ReadFolders(rootText);
		Check(folders.Of("saves/gb") == (data / "PS5GBC/saves").string() && folders.Of("roms/gbc") == (data / "PS5GBC/games").string() &&
				  folders.Of("saves/gbc") == (data / "PS5GBC/saves").string(),
			"the Game Boy's and the Game Boy Color's kept in the folder PS5GBCX reads too");
		Check(folders.Followed((data / "cemu/games/Zelda.wua").string()) == rootText + "/roms/wiiu/Zelda.wua" &&
				  folders.Followed((data / "cemu/mlc01").string()) == rootText + "/cores/cemu/mlc01" &&
				  folders.Followed((data / "eden").string()) == rootText + "/cores/eden",
			"a path saved before follows the rename that took it (games to roms/, the MLC with Cemu)");
		ps5paths::DecideSystemRoots();
		Check(ps5paths::Moved((data / "cemu/games").string()) == rootText + "/roms/wiiu" &&
				  ps5paths::Relocated((data / "azahar/games").string()) == rootText + "/roms/3ds",
			"the games folders saved in the settings follow (ps5paths::Moved, ::Relocated)");
		Check(ps5paths::WiiUSaves() == rootText + "/saves/wiiu" && ps5paths::RetroSaves("gbc", (data / "PS5GBC").string()) == (data / "PS5GBC/saves").string(),
			"ps5paths answers from folders.txt: the tree, and what it keeps");
		// Put back: the same files where they were
		Check(ps5folders::Ask(rootText, ps5folders::Request::PutBack), "Put back asked for");
		outcome = Start(data);
		Check(outcome.blocked.empty() && Files(data) == before, "Put back: every file where it was, as it was");
		Check(!Exists(root / "roms") && !Exists(root / "saves") && !Exists(root / "cores"), "Put back: the tree's empty folders removed");
		const ecam_layout::Folders back = ecam_layout::ReadFolders(rootText);
		Check(back.decided && back.moved.empty() && back.Of("cores/cemu") == (data / "cemu").string() &&
				  back.Of("saves/switch") == (data / "eden/user/nand").string() && back.Of("launcher") == rootText,
			"after Put back, every part kept where it is");
		// and moved again, from where folders.txt keeps them
		Check(ps5folders::Ask(rootText, ps5folders::Request::Move), "Move asked for again");
		outcome = Start(data);
		Moved(data, "Move after Put back");
	}
	else if (mode == "legacy")
	{
		Legacy(data);
		const auto before = Files(data);
		ps5folders::Ask(rootText, ps5folders::Request::Move);
		Start(data);
		Check(Read(root / "saves/wiiu/00050000/101c9400/user/80000001/game.sav") == "wiiu save" &&
				  Read(root / "cores/cemu/mlc01/sys/title/x") == "system title" && Read(root / "cores/cemu/settings.xml").find("mlc_path") != std::string::npos &&
				  Read(root / "roms/wiiu/Zelda.wua") == "wua" && Read(root / "system/wiiu/keys.txt") == "keys" &&
				  Read(root / "mods/wiiu/x/rules.txt") == "pack",
			"before 5.0: Cemu's files at the top, each to its place");
		Check(Read(root / "cores/cemu/cache/shaderCache/transferable/x.bin") == "shaders" && Read(root / "launcher/cache/radv/y") == "radv",
			"before 5.0: Cemu's shader cache with Cemu, the launcher's with the launcher");
		Check(Read(root / "roms/3ds/Pokemon.3ds") == "3ds" && Read(root / "saves/ds/Mario.sav") == "ds save" &&
				  Read(root / "roms/switch/Odyssey.xci") == "xci" && Read(root / "launcher/ps5cemu.json") == "{}",
			"before 5.0: the 3DS's, the DS's and the Switch's from the data folder's own");
		Check(Contents(Files(data)) == Contents(before), "before 5.0: no file lost, added or changed");
		Check(ecam_layout::ReadFolders(rootText).Followed("/data/ps5cemu/mlc01") == "/data/ps5cemu/mlc01" &&
				  ps5paths::Relocated(rootText + "/mlc01") == rootText + "/cores/cemu/mlc01",
			"Cemu's MLC saved under the data folder follows it");
		ps5folders::Ask(rootText, ps5folders::Request::PutBack);
		Start(data);
		Check(Files(data) == before, "before 5.0: Put back gives every file back where it was");
	}
	else if (mode == "blocked")
	{
		Separate(data);
		Put(root / "roms/wiiu", "a file where the Wii U's games would go");
		const auto before = Files(data);
		ps5folders::Ask(rootText, ps5folders::Request::Move);
		const auto outcome = Start(data);
		Check(std::find(outcome.kept.begin(), outcome.kept.end(), "wiiu") != outcome.kept.end() && Read(data / "cemu/games/Zelda.wua") == "wua" &&
				  Read(data / "cemu/mlc01/usr/save/00050000/101c9400/user/80000001/game.sav") == "wiiu save",
			"a file in the way: the Wii U's stays whole where it was");
		const ecam_layout::Folders folders = ecam_layout::ReadFolders(rootText);
		Check(folders.Of("cores/cemu") == (data / "cemu").string() && folders.Of("saves/wiiu") == (data / "cemu/mlc01/usr/save").string() &&
				  folders.Of("system/wiiu") == (data / "cemu").string(),
			"and folders.txt keeps it there");
		Check(Read(root / "roms/3ds/Pokemon.3ds") == "3ds" && Read(root / "saves/switch/user/save/0000000000000000/0123456789ABCDEF0123456789ABCDEF/0100000000010000/save.bin") == "switch save",
			"the others moved");
		Check(Contents(Files(data)) == Contents(before), "no file lost, added or changed");
	}
	else if (mode == "keep")
	{
		Separate(data);
		const auto before = Files(data);
		ps5folders::Ask(rootText, ps5folders::Request::Keep);
		const auto outcome = Start(data);
		Check(outcome.decided && Files(data) == before, "Keep: decided, nothing moved");
		ps5paths::DecideSystemRoots();
		Check(ps5paths::CemuRoot() == (data / "cemu").string() && ps5paths::Games() == (data / "cemu/games").string() &&
				  ps5paths::WiiUSaves() == (data / "cemu/mlc01/usr/save").string() && ps5paths::DiscKeys() == (data / "cemu/keys.txt").string(),
			"Keep: the Wii U's where they were");
		Check(ps5paths::N3dsSaves() == (data / "azahar/sdmc").string() && ps5paths::NdsSaves() == (data / "melonds/saves").string() &&
				  ps5paths::SwitchSaves() == (data / "eden/user/nand").string() && ps5paths::Launcher() == rootText,
			"Keep: the 3DS's, the DS's, the Switch's and the launcher's where they were");
		Check(ps5paths::NdsSlot2Saves() == rootText + "/saves/ds/slot2" && ps5paths::RetroSaves("nes", (data / "PS5NES").string()) == rootText + "/saves/nes",
			"Keep: what was not there yet goes in the one folder");
	}
	else if (mode == "shared")
	{
		Separate(data);
		ps5folders::Ask(rootText, ps5folders::Request::MoveShared);
		Start(data);
		const ecam_layout::Folders folders = ecam_layout::ReadFolders(rootText);
		Check(Read(root / "roms/gb/Tetris.gb") == "gb" && Read(root / "saves/gb/Tetris.srm") == "gb save" && !Exists(data / "PS5GBC"),
			"Move with the folders other apps read: PS5GBC moved in too");
		Check(folders.Of("saves/gbc") == rootText + "/saves/gb" && folders.Of("roms/gbc") == rootText + "/roms/gb",
			"the Game Boy Color's, which it shared, kept with the Game Boy's");
		Check(Read(data / "porpoise/games/GameCube/Melee.iso") == "iso", "Porpoise X's folder never moved");
	}
	else if (mode == "chosen")
	{
		Separate(data);
		const fs::path chosen = data / "usb0/switch";
		Put(chosen / "roms/Zelda.xci", "chosen");
		Put(chosen / "keys/prod.keys", "chosen keys");
		Put(data / "eden/config/prosperoeden.json", "{\"game_files\": \"" + chosen.string() + "\"}");
		ps5folders::Ask(rootText, ps5folders::Request::Move);
		Start(data);
		Check(Read(chosen / "roms/Zelda.xci") == "chosen" && Read(chosen / "keys/prod.keys") == "chosen keys" && !Exists(root / "roms/switch") &&
				  !Exists(root / "system/switch"),
			"a Switch game files folder chosen elsewhere: untouched, and nothing of it taken for the one folder's");
		Check(Read(root / "cores/eden/roms/Mario Odyssey.nsp") == "nsp" && Read(root / "cores/eden/config/prosperoeden.json").find(chosen.string()) != std::string::npos,
			"Eden's folder whole in cores/eden, its setting still naming the chosen folder");
		Check(Read(root / "saves/switch/user/save/0000000000000000/0123456789ABCDEF0123456789ABCDEF/0100000000010000/save.bin") == "switch save",
			"and the Switch's saves moved");
	}
	else if (mode == "cut")
	{
		// a power cut before each rename in turn, then a start: the same as a move that was never cut
		const fs::path reference = data / "reference";
		Separate(reference);
		{
			s_log.clear();
			ps5folders::Ask((reference / "playtendeux").string(), ps5folders::Request::Move);
			ps5folders::Start((reference / "playtendeux").string(), (reference / "playtendeux").string(), s_log);
		}
		const auto want = Files(reference);
		const std::string record = Read(reference / "playtendeux/folders.txt");
		int cuts = 0;
		for (int at = 0;; at++)
		{
			const fs::path cut = data / ("cut-" + std::to_string(at));
			Separate(cut);
			const std::string cutRoot = (cut / "playtendeux").string();
			ps5folders::Ask(cutRoot, ps5folders::Request::Move);
			s_cut = at;
			bool stopped = false;
			try
			{
				ps5folders::Start(cutRoot, cutRoot, s_log);
			}
			catch (const Cut&)
			{
				stopped = true;
			}
			s_cut = -1;
			if (!stopped)
				break;
			Check(Exists(cut / "playtendeux/folders-moving.txt"), "cut before rename " + std::to_string(at) + ": the journal is there");
			ps5folders::Start(cutRoot, cutRoot, s_log);
			// (Cemu's settings.xml names its folder: the reference's in the reference)
			auto files = Files(cut);
			for (auto& [path, text] : files)
				for (size_t at = text.find(cut.string()); at != std::string::npos; at = text.find(cut.string()))
					text.replace(at, cut.string().size(), reference.string());
			if (files != want || Read(cut / "playtendeux/folders.txt") != record || Exists(cut / "playtendeux/folders-moving.txt"))
				throw std::runtime_error("cut before rename " + std::to_string(at) + ": the next start did not finish as a move that was never cut");
			cuts++;
			fs::remove_all(cut);
		}
		Check(cuts >= 30, "a power cut before any of the " + std::to_string(cuts) + " renames: the next start finishes, every file where an uncut move puts it");
	}
	else if (mode == "other-cemu")
	{
		// the standalone Cemu PS5's data in /data/cemu, and no install of this app before: never ours to take
		Put(data / "cemu/config/settings.xml", "<content/>");
		Put(data / "cemu/data-folder.txt", (data / "cemu").string());
		Put(data / "cemu/games/Zelda.wua", "wua");
		Put(data / "cemu/keys.txt", "abc");
		Put(data / "cemu/mlc01/usr/save/00050000/101c9400/user/80000001/game.sav", "its save");
		const auto before = Files(data);
		Check(ecam_layout::Cemu(rootText) == rootText + "/cemu", "Cemu PS5's folder is not taken for an older version's");
		const auto outcome = Start(data);
		Check(outcome.decided && ecam_layout::ReadFolders(rootText).decided, "a new install beside it gets the one folder without being asked");
		const auto after = Files(data);
		for (const auto& [path, text] : before)
			Check(after.count(path) && after.at(path) == text, "Cemu PS5 keeps " + path);
		Check(!fs::exists(data / "cemu" / ecam_layout::kMarker), "and no mark of ours is in its folder");
	}
	else
		throw std::runtime_error("no scenario " + mode);
}

int main(int argc, char** argv)
{
	if (argc != 3)
	{
		std::cerr << "usage: test-folders <scenario> <empty folder, as /data>\n";
		return 2;
	}
	try
	{
		Scenario(argv[1], argv[2]);
	}
	catch (const std::exception& error)
	{
		std::cout << "FAIL  " << error.what() << '\n';
		for (const std::string& line : s_log)
			std::cout << "      [folders] " << line << '\n';
		return 1;
	}
	return 0;
}
