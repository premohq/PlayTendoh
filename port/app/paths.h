// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PS5Cemu: where things live on the console.
//
//   /data/homebrew/PPSA99360/        the app (eboot.bin, sce_sys, assets) as ShadowMountPlus mounts it
//   /app0/                           the same, read-only, from inside the app's sandbox (AppDir)
//   /data/cemu/                      Wii U games, MLC, keys, packs and Cemu settings
//   /data/azahar/                    3DS games, SD/NAND storage, keys and settings
//   /data/melonds/                   DS games, BIOS/firmware, saves and cheats
//   /data/eden/                      Switch games, keys, firmware, add-ons and user storage
//   /data/playtendeux/                   shared launcher settings, logs, covers and downloads
// An install from before keeps all of them in /data/playtendeux, used there with nothing moved, until it is
// given a folder for each system: renamed into them as the app starts (app/reorganize.h), or copied
// into them on a computer (tools/separate-systems.py).

#pragma once

#include "found_folders.h"
#include "system_layout.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <initializer_list>
#include <string>
#include <utility>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace ecam_layout
{
	// Whether a path says where it is by itself: from /, or on Windows (the PC app) from a drive's letter. (Not in
	// system_layout.h, which is Eden's own copy's word for word.)
	inline bool Full(const std::string& path)
	{
#ifdef _WIN32
		if (path.size() > 2 && path[1] == ':' && path[2] == '/' && ((path[0] | 0x20) >= 'a' && (path[0] | 0x20) <= 'z'))
			return true;
#endif
		return !path.empty() && path[0] == '/';
	}
}

namespace ps5paths
{
	constexpr const char* kTitleId = "PPSA99360";
	constexpr const char* kInstallDir = "/data/homebrew/PPSA99360";
	constexpr const char* kMountedEboot = "/data/homebrew/PPSA99360/eboot.bin";
	// where the PS5 mounts the app it runs, whatever ShadowMountPlus mounted it from (a folder on
	// /data, an extended storage or USB drive, or an image)
	constexpr const char* kSystemMount = "/system_ex/app/PPSA99360";
	// ShadowMountPlus's record of that source: mount.lnk holds the folder's path, mount_img.lnk is
	// there for an image
	constexpr const char* kMountRecord = ECAM_MOUNT_RECORD;
	constexpr const char* kImageMountRecord = "/user/app/PPSA99360/mount_img.lnk";

// where PS5-ECAM writes everything, unless DecideRoot finds a folder of its own on the app's
// drive: on the console /data/playtendeux; the launcher's preview on a PC (tools/preview-shell.sh) gives
// a folder of its own
#ifndef PS5CEMU_DATA
#define PS5CEMU_DATA "/data/playtendeux"
#endif
#ifdef PLAYTENDEUX_DESKTOP
	// On a PC (docs/DESKTOP.md, pc/src/paths.cpp) everything is in one folder of the player's, PlayTendeux in
	// their home folder (DesktopDefaultRoot), laid out as the console's one folder; what the consoles' programs
	// keep in a folder of their own in /data is in its cores/ (DesktopConsoleRoot)
	const char* DesktopConsoleRoot();
	const char* DesktopDefaultRoot();
	// a path as the computer writes it (with a \ between folders on Windows), for the player to read
	std::string DesktopShown(const std::string& path);
	// a drive's or one of DesktopTabs' folder's own name: "Data (D:)", "PlayTendeux"
	std::string DesktopPlaceName(const std::string& path);
	// where the folder browser starts from: the app's folder, the player's, then every drive
	std::vector<std::string> DesktopTabs();
	inline const char* const kDefaultRoot = DesktopDefaultRoot();
	// A computer's drives as the console's USB drives: the disks it has mounted (USB sticks, other disks,
	// a Windows PC's other letters, a Mac's volumes), and the places games, BIOS and keys are kept there:
	// the player's own folders (ROMs, Games, Downloads...), other frontends' (EmuDeck's, RetroDECK's,
	// RetroArch's system folder) and other emulators' keys, each with how deep to look
	struct DesktopPlace
	{
		std::string folder;
		int depth;
	};
	std::vector<std::string> DesktopDrives();
	std::vector<DesktopPlace> DesktopGamePlaces();
#else
	constexpr const char* kDefaultRoot = PS5CEMU_DATA;
#endif

	// A folder standing for the console's /, where the app runs somewhere else: the desktop's own folder
	// (above), the launcher's preview's stand-in (tools/preview-shell.sh's PREVIEW_CONSOLE); on the
	// console, none
	inline std::string ConsoleRoot()
	{
#if defined(PLAYTENDEUX_DESKTOP)
		return DesktopConsoleRoot();
#elif defined(PS5CEMU_LAUNCHER_PREVIEW)
		const char* root = std::getenv("PREVIEW_CONSOLE");
		return root ? root : "";
#else
		return {};
#endif
	}

	// A path on the console's /data (a system's folder: "/data/PS5NES/games") where it is on this one: the
	// same path on the console, in ConsoleRoot's folder elsewhere. Any other path is one already
	inline std::string OnConsole(const std::string& path)
	{
		const std::string root = ConsoleRoot();
		// (no starts_with: melonDS's own build, whose frontend has this header, is C++17)
#ifdef PLAYTENDEUX_DESKTOP
		return path.compare(0, 6, "/data/") == 0 ? root + path.substr(5) : path;
#else
		return !root.empty() && (path == "/data" || path.compare(0, 6, "/data/") == 0) ? root + path : path;
#endif
	}
	// A folder as the player reads it: as it is, or as Windows writes one
	inline std::string Shown(const std::string& path)
	{
#ifdef PLAYTENDEUX_DESKTOP
		return DesktopShown(path);
#else
		return path;
#endif
	}
	// The folder Playtendeux makes for the player's games, BIOS and keys, and as it names it to them
	inline std::string DropFolder()
	{
#ifdef PLAYTENDEUX_DESKTOP
		return kDefaultRoot;
#else
		return ConsoleRoot() + "/data/playtendeux";
#endif
	}
	inline std::string DropFolderName()
	{
#ifdef PLAYTENDEUX_DESKTOP
		return DesktopShown(kDefaultRoot);
#else
		return "/data/playtendeux";
#endif
	}
	// the data folder's name at the top of the app's drive (DecideRoot): the app's name before 5.0.0,
	// kept, as /data/playtendeux is, so the data people have there stays theirs
	constexpr const char* kDriveRoot = ecam_layout::kDriveData;

	namespace detail
	{
		inline std::string& RootSlot()
		{
			static std::string root = kDefaultRoot;
			return root;
		}
	}

	namespace detail
	{
		struct SystemRoots
		{
			bool decided = false;
			std::string azahar, melonds, eden;
		};
		inline SystemRoots& SelectedSystems() { static SystemRoots roots; return roots; }
	}

	// The data folder: kDefaultRoot until main has decided it (DecideRoot), then the one decided
	inline const std::string& Root() { return detail::RootSlot(); }

	// 6.0's one folder (app/folders.h): the data folder's folders.txt, read for the data folder decided, and
	// again after a start's move (RefreshFolders, from main before any thread)
	namespace detail
	{
		inline ecam_layout::Folders& FoldersSlot()
		{
			static ecam_layout::Folders folders;
			return folders;
		}
	}
	inline const ecam_layout::Folders& Folders()
	{
		ecam_layout::Folders& folders = detail::FoldersSlot();
		if (folders.root != Root())
			folders = ecam_layout::ReadFolders(Root());
		return folders;
	}
	inline void RefreshFolders() { detail::FoldersSlot() = ecam_layout::ReadFolders(Root()); }
	// Whether the install has chosen the one folder (a new one has): its parts are where Part says
	inline bool OneFolder() { return Folders().decided; }
	// A part of the one folder ("saves/wiiu"): in the tree, or where folders.txt keeps it; before an install
	// has chosen, legacy, where it was
	inline std::string Part(const std::string& part, const std::string& legacy) { return OneFolder() ? Folders().Of(part) : legacy; }
	// The launcher's own files (settings, logs, covers, caches, themes, music, amiibo...): launcher/ in the
	// one folder, the data folder itself before
	inline std::string Launcher() { return Part("launcher", Root()); }

	inline std::string CemuFolder() { return ecam_layout::Sibling(Root(), "cemu"); }
	inline std::string Azahar()
	{
		const auto& s = detail::SelectedSystems();
		return s.decided ? s.azahar : Part("cores/azahar", ecam_layout::System(Root(), "azahar"));
	}
	inline std::string MelonDs()
	{
		const auto& s = detail::SelectedSystems();
		return s.decided ? s.melonds : Part("cores/melonds", ecam_layout::System(Root(), "melonds"));
	}
	// Eden's separate process shares this exact selection algorithm (ecam_layout::Eden, folders.txt): on /data,
	// or beside the data folder on the drive the app is installed on. Before DecideSystemRoots, /data's.
	inline std::string Eden()
	{
		const auto& s = detail::SelectedSystems();
		return s.decided ? s.eden : Part("cores/eden", ecam_layout::System(kDefaultRoot, "eden"));
	}
	inline std::string EdenRequestFile() { return Eden() + "/launch-request.txt"; }
	inline std::string& EdenSessionOverride() { static std::string path; return path; }
	inline bool SetEdenSessionFile(std::string path)
	{
		if (path.empty() || path.front() != '/' || path.size() > 4096 || path.find_first_of("\r\n\\") != std::string::npos)
			return false;
		for (std::size_t start = 1; start <= path.size();)
		{
			const std::size_t end = path.find('/', start);
			const std::string part = path.substr(start, end == std::string::npos ? std::string::npos : end - start);
			if (part.empty() || part == "." || part == "..") return false;
			if (end == std::string::npos) break;
			start = end + 1;
		}
		if (path.size() < 16 || path.compare(path.size() - 16, 16, "ecam-session.txt") != 0)
			return false;
		EdenSessionOverride() = std::move(path);
		return true;
	}
	inline std::string EdenSessionFile() { return EdenSessionOverride().empty() ? Eden() + "/ecam-session.txt" : EdenSessionOverride(); }
	inline std::string EdenResultFile()
	{
		const std::string& session = EdenSessionOverride();
		return session.empty() ? Eden() + "/ecam-result.txt" : session.substr(0, session.size() - 16) + "ecam-result.txt";
	}
	inline bool Present(const std::string& path) { return ecam_layout::Present(path); }
	namespace detail
	{
		inline std::string FindCemuRoot(const std::string& root) { return ecam_layout::Cemu(root); }
	}
	inline const std::string& CemuRoot()
	{
		// Used only after DecideRoot and elevation. Cemu's own paths are fixed for the process.
		static const std::string folder = Part("cores/cemu", detail::FindCemuRoot(Root()));
		return folder;
	}
	// Main calls this after elevation and DecideRoot, before any thread. Early settings reads
	// can discover defaults without fixing a choice while the process is still in its sandbox.
	inline void DecideSystemRoots()
	{
		auto& s = detail::SelectedSystems();
		if (s.decided) return;
		if (OneFolder())
		{
			s.azahar = Folders().Of("cores/azahar");
			s.melonds = Folders().Of("cores/melonds");
			s.eden = Folders().Of("cores/eden");
			(void)CemuRoot();
			s.decided = true;
			return;
		}
		s.azahar = ecam_layout::System(Root(), "azahar");
		s.melonds = ecam_layout::System(Root(), "melonds");
		// the Switch's beside the others on the app's drive, unless the console's has its files already;
		// chosen there, it is marked, so a file put in the console's later does not take the Switch
		// side, and its saves, back to it
		const std::string drive = ecam_layout::DriveData(kMountRecord);
		s.eden = ecam_layout::Eden(kDefaultRoot, drive);
		if (!drive.empty() && s.eden == ecam_layout::Sibling(drive, "eden"))
			ecam_layout::Activate(s.eden);
		(void)CemuRoot();
		s.decided = true;
	}
	inline std::string Mlc() { return CemuRoot() + "/mlc01"; }
	inline std::string Games() { return Part("roms/wiiu", CemuFolder() + "/games"); }
	inline std::string CemuCache() { return CemuRoot() + "/cache"; }

	// Each part of the one folder, by console, as each emulator is given it; before an install has chosen,
	// where it was, in its emulator's folder. The Wii U's:
	inline std::string WiiUUpdates() { return Part("roms/wiiu/updates", CemuRoot() + "/updates"); }
	inline std::string WiiUDlc() { return Part("roms/wiiu/dlc", CemuRoot() + "/dlc"); }
	// the games' saves and the accounts: what Cemu keeps in its MLC's usr/save
	inline std::string WiiUSaves() { return Part("saves/wiiu", Mlc() + "/usr/save"); }
	// the graphic packs: the community's (downloadedGraphicPacks), mods (mods/), the player's own
	inline std::string WiiUMods() { return Part("mods/wiiu", CemuRoot() + "/graphicPacks"); }
	inline std::string ReShade() { return Part("mods/wiiu/reshade", CemuRoot() + "/reshade"); }
	// keys.txt, otp.bin, seeprom.bin
	inline std::string WiiUSystem() { return Part("system/wiiu", CemuRoot()); }
	inline std::string DiscKeys() { return WiiUSystem() + "/keys.txt"; }
	// The 3DS's
	inline std::string N3dsGames() { return Part("roms/3ds", Azahar() + "/games"); }
	inline std::string N3dsUpdates() { return Part("roms/3ds/updates", Azahar() + "/updates"); }
	inline std::string N3dsDlc() { return Part("roms/3ds/dlc", Azahar() + "/dlc"); }
	// the games' save data and extra data, as the 3DS keeps them on its SD card: Nintendo 3DS/<ID>/<ID>/title
	// and extdata (patches/azahar), with the games installed there left in sdmc
	inline std::string N3dsSaves() { return Part("saves/3ds", Azahar() + "/sdmc"); }
	inline std::string N3dsStates() { return Part("saves/3ds/states", Azahar() + "/states"); }
	// mods/<title ID> and textures/<title ID> (Azahar's load folder), and the cheats
	inline std::string N3dsMods() { return Part("mods/3ds", Azahar() + "/load"); }
	inline std::string N3dsCheats() { return Part("mods/3ds/cheats", Azahar() + "/cheats"); }
	inline std::string N3dsSysData() { return Part("system/3ds", Azahar() + "/sysdata"); }
	// The DS's
	inline std::string NdsGames() { return Part("roms/ds", MelonDs() + "/games"); }
	inline std::string NdsSaves() { return Part("saves/ds", MelonDs() + "/saves"); }
	inline std::string NdsSlot2Saves() { return Part("saves/ds/slot2", MelonDs() + "/slot2-saves"); }
	// the GBA games for Slot-2, <the DS game's file>.gba (and the .sav it came with)
	inline std::string NdsSlot2() { return Part("roms/ds/slot2", MelonDs() + "/slot2"); }
	inline std::string NdsStates() { return Part("saves/ds/states", MelonDs() + "/states"); }
	inline std::string NdsCheats() { return Part("mods/ds/cheats", MelonDs() + "/cheats"); }
	inline std::string NdsBios() { return Part("system/ds", MelonDs() + "/bios"); }
	// The Switch's saves: Eden's save folder (its SaveDir: user/save, the games', and system/save), its NAND
	// before. The user profiles stay in the NAND (Eden reads them there). Its game files: ps5eden::Files
	inline std::string SwitchSaves() { return Part("saves/switch", Eden() + "/user/nand"); }
	// the Switch side's own games folder (its game files folder's roms/, when that is Eden's own)
	inline std::string SwitchGames() { return Part("roms/switch", Eden() + "/roms"); }
	// Lichii's own folder on the consoles, a part of the data folder as the others' on a PC
	inline std::string Switch2Games()
	{
#ifdef PLAYTENDEUX_DESKTOP
		return Part("roms/switch2", Root() + "/lichii/roms");
#else
		return "/data/eglantineps5/roms";
#endif
	}
	// A classic's (a libretro side's, ps5retro::kSystems' key): games, saves, states, BIOS and cheats; legacy,
	// its registry folders (data: its data folder, games: its games folder, in the console's /data: OnConsole)
	inline std::string RetroGames(const std::string& key, const std::string& games) { return Part("roms/" + key, OnConsole(games)); }
	inline std::string RetroSaves(const std::string& key, const std::string& data) { return Part("saves/" + key, OnConsole(data) + "/saves"); }
	inline std::string RetroStates(const std::string& key, const std::string& data) { return Part("saves/" + key + "/states", OnConsole(data) + "/states"); }
	inline std::string RetroSystem(const std::string& key, const std::string& data) { return Part("system/" + key, OnConsole(data) + "/system"); }
	inline std::string RetroCheats(const std::string& key, const std::string& data) { return Part("mods/" + key + "/cheats", OnConsole(data) + "/cheats"); }

	inline std::vector<std::string> GameFolders(const std::vector<std::string>& configured)
	{
		std::vector<std::string> folders;
		auto add = [&](const std::string& folder) {
			if (std::find(folders.begin(), folders.end(), folder) == folders.end())
				folders.push_back(folder);
		};
		const std::string legacy = Root() + "/games";
		for (const std::string& folder : configured.empty() ? std::vector<std::string>{Games()} : configured)
		{
			if (folder == Games() || folder == legacy || folder == Root() + "/cemu/games")
			{
				add(Games());
				// (an install from before: both its folders; in the one folder, roms/wiiu alone)
				if (Present(legacy) && !ecam_layout::Activated(CemuFolder()) && !OneFolder())
					add(legacy);
				if (Present(Root() + "/cemu/games") && !ecam_layout::Activated(CemuFolder()) && !OneFolder())
					add(Root() + "/cemu/games");
			}
			else
				add(folder); // custom local, USB and network paths remain explicit choices
		}
		// and where Playtendeux found Wii U games by itself (app/found_folders.h: only while the folder is the
		// side's own), the games played where they are
		for (const std::string& found : ps5found::Of("wiiu"))
		{
			bool covered = false;
			for (const std::string& folder : folders)
				covered = covered || ps5found::detail::Inside(found, folder);
			if (!covered)
				add(found);
		}
		return folders;
	}
	// Native input and storage directories, made at startup without inventing unsupported content.
	inline std::vector<std::string> SystemDirectories()
	{
		std::vector<std::string> directories{Games()};
		auto add = [&](const std::string& base, std::initializer_list<const char*> names) {
			for (const char* name : names) directories.push_back(base + "/" + name);
		};
		if (OneFolder())
		{
			// (the Switch's, Eden's game files folder's, are made by its side as it scans)
			for (const std::string& folder : {WiiUUpdates(), WiiUDlc(), WiiUSaves(), WiiUMods(), N3dsGames(), N3dsUpdates(), N3dsDlc(),
					 N3dsSaves(), N3dsMods(), N3dsCheats(), N3dsSysData(), NdsGames(), NdsSaves(), NdsStates(), NdsCheats(), NdsBios()})
				directories.push_back(folder);
			add(CemuRoot(), {"mlc01", "controllerProfiles"});
			add(Azahar(), {"nand", "sdmc"});
			add(Eden(), {"user", "config"});
			return directories;
		}
		add(CemuRoot(), {"updates", "dlc", "mlc01", "graphicPacks", "controllerProfiles"});
		add(Azahar(), {"games", "updates", "dlc", "sysdata", "nand", "sdmc", "cheats", "load"});
		add(MelonDs(), {"games", "bios", "saves", "states", "cheats"});
		add(Eden(), {"roms", "updates", "keys", "firmware", "mods", "user", "config"});
		return directories;
	}
	inline std::string Cache() { return Launcher() + "/cache"; }
	inline std::string RadvCache() { return Launcher() + "/cache/radv"; }
	inline std::string Logs() { return Launcher() + "/logs"; }
	inline std::string LauncherSettings() { return Launcher() + "/ps5cemu.json"; }
	inline std::string SafeStarts() { return Launcher() + "/crashes.txt"; } // which games keep crashing (app/safe_start.h)
	inline std::string Covers() { return Launcher() + "/covers"; }

	// Whether path is folder or inside it. (No starts_with: melonDS's own build, whose frontend has this
	// header, is C++17.)
	inline bool Within(const std::string& path, const std::string& folder)
	{
#ifdef _WIN32
		if (folder.size() == 3 && folder[1] == ':') // a PC's drive, C:/
			return path.compare(0, 3, folder) == 0;
#endif
		return path.compare(0, folder.size(), folder) == 0 && (path.size() == folder.size() || path[folder.size()] == '/');
	}

	// The data folders' names before Playtendeux (6.0), which MoveRenamedFolders moves into the new ones
	inline constexpr const char* kRootBefore = "/data/ps5cemu";
	inline constexpr const char* kDriveRootBefore = "PS5CEMU-HAR-data";

	// A path saved under those names (a folder setting, Cemu's MLC, a home screen tile's game), under the
	// names they have now: /data/ps5cemu/... in kDefaultRoot, a drive's PS5CEMU-HAR-data/... in its kDriveRoot
	inline std::string Renamed(const std::string& path)
	{
		if (Within(path, kRootBefore))
			return std::string(kDefaultRoot) + path.substr(std::strlen(kRootBefore));
		const std::string before = std::string("/") + kDriveRootBefore;
		const size_t at = path.find(before);
		const size_t end = at + before.size();
		if (at != std::string::npos && path.compare(0, 5, "/mnt/") == 0 && (end == path.size() || path[end] == '/'))
			return path.substr(0, at) + "/" + kDriveRoot + path.substr(end);
		return path;
	}

	// A path saved before the one folder's move (a folder setting, Cemu's MLC, a tile's game), where the move
	// put it: by folders.txt's renames, the deepest that holds it (a game in /data/cemu/games went to
	// roms/wiiu, not with the rest of /data/cemu to cores/cemu); as it is otherwise
	inline std::string Followed(const std::string& path)
	{
		return OneFolder() ? Folders().Followed(path) : path;
	}

	// A path in kDefaultRoot, in Root() instead when the data is elsewhere: a folder setting saved
	// while the data was in /data follows the data to the drive it was moved to (#52)
	inline std::string Relocated(const std::string& saved)
	{
		if (const std::string followed = Followed(Renamed(saved)); followed != Renamed(saved))
			return followed;
		const std::string path = Renamed(saved);
		if (Root() != kDefaultRoot)
			for (const char* system : {"cemu", "azahar", "melonds"})
			{
				const std::string old = ecam_layout::Sibling(kDefaultRoot, system);
				if (Within(path, old))
					return ecam_layout::Sibling(Root(), system) + path.substr(old.size());
			}
		const size_t length = std::strlen(kDefaultRoot);
		if (Root() == kDefaultRoot || path.compare(0, length, kDefaultRoot) != 0 || (path.size() > length && path[length] != '/'))
			return path;
		return Root() + path.substr(length);
	}

	// Cemu's own files and folders, at the top of the data folder in an install from before: what
	// app/reorganize.h moves into CemuFolder(). (title_list_cache.xml stays: Cemu makes it again from
	// where the games are now.)
	inline constexpr const char* kCemuItems[] = {"settings.xml", "network_services.xml", "controllerProfiles", "gameProfiles",
		"graphicPacks", "reshade", "mlc01", "keys.txt", "otp.bin", "seeprom.bin", "shareddata.bin", "sdcard", "games", "updates", "dlc",
		"log.txt", "screenshots", "dump", "crashdump", "icons", "cafeLibs", "memorySearcher", "debugger", "resources", "cache/shaderCache"};

	// A path saved before the systems had folders of their own (a home screen tile's game, a games
	// folder setting), where app/reorganize.h moved it; as it is while it is still there
	inline std::string Moved(const std::string& saved)
	{
		const std::string path = Followed(Renamed(saved));
		if (!ecam_layout::Full(path) || Present(path))
			return path;
		std::string moved;
		auto under = [&](const std::string& old, const std::string& now) {
			if (!Within(path, old))
				return false;
			moved = now + path.substr(old.size());
			return true;
		};
		if (ecam_layout::Activated(CemuFolder()))
			for (const char* item : kCemuItems)
				if (under(Root() + "/" + item, CemuFolder() + "/" + item))
					return moved;
		for (const char* system : {"azahar", "melonds"})
			if (ecam_layout::Activated(ecam_layout::Sibling(Root(), system)) && under(Root() + "/" + system, ecam_layout::Sibling(Root(), system)))
				return moved;
		const std::string eden = ecam_layout::Sibling(kDefaultRoot, "eden");
		if (ecam_layout::Activated(eden) && under(std::string(kDefaultRoot) + "/eden", eden))
			return moved;
		return path;
	}

	// The folder ShadowMountPlus mounted the running app from, by its record (kMountRecord), when it
	// holds the app; empty without one. image: whether the app was mounted from an image instead,
	// whose files can't be replaced one by one.
	inline std::string MountSource(bool* image = nullptr)
	{
		struct stat info{};
		if (image)
			*image = stat(kImageMountRecord, &info) == 0;
		return ecam_layout::MountSource(kMountRecord); // as Eden's program reads it
	}

	// The drives whose homebrew folders the app is installed in (#40 tried /mnt/ext1/homebrew)
	inline constexpr const char* kInstallDrives[] = {"/mnt/ext0", "/mnt/ext1", "/mnt/usb0", "/mnt/usb1", "/mnt/usb2", "/mnt/usb3"};

	// The folders the app may be installed in, the usual one first: /data/homebrew's and the drives'
	inline std::vector<std::string> InstallFolders()
	{
		std::vector<std::string> folders{kInstallDir};
		for (const char* drive : kInstallDrives)
			folders.push_back(std::string(drive) + "/homebrew/" + kTitleId);
		return folders;
	}

	// The running app's eboot.bin as this process sees it: /app0's while it is there, else the PS5's
	// mount of the app; empty when it sees neither
	inline std::string RunningEboot()
	{
		struct stat info{};
		for (const std::string& eboot : {std::string("/app0/eboot.bin"), std::string(kSystemMount) + "/eboot.bin"})
			if (stat(eboot.c_str(), &info) == 0 && S_ISREG(info.st_mode))
				return eboot;
		return {};
	}

	// Whether folder holds the copy of the app that is running: its eboot.bin the same as running's,
	// by size and time. True when running cannot be read, as nothing then tells two copies apart. An
	// older copy left in /data/homebrew beside an app on a drive is not it: a restart or an update
	// there started or updated that old copy instead (#72, "the PS5 started the old one").
	inline bool RunsFrom(const std::string& folder, const std::string& running = RunningEboot())
	{
		struct stat mine{}, there{};
		if (running.empty() || stat(running.c_str(), &mine) != 0)
			return true;
		return stat((folder + "/eboot.bin").c_str(), &there) == 0 && there.st_size == mine.st_size && there.st_mtime == mine.st_mtime;
	}

	// The app's own folder. The sandbox mounts it as /app0, but a process the HEN has jailbroken
	// sees the console's root, which has no /app0: there the app is read where the PS5 mounts it,
	// which follows ShadowMountPlus wherever it found the app (an install on a USB drive with an older
	// copy left in /data/homebrew included), else where it is usually installed, or where the sandbox
	// mounts it from (as ProsperoEden's storage_paths.h finds its own).
	inline std::string FindAppDir()
	{
		auto holdsApp = [](const std::string& folder) {
			struct stat info{};
			return stat((folder + "/eboot.bin").c_str(), &info) == 0 && S_ISREG(info.st_mode);
		};
		for (const char* candidate : {"/app0", kSystemMount, kInstallDir, "/mnt/sandbox/PPSA99360_000/app0"})
			if (holdsApp(candidate))
				return std::string(candidate);
		// none of those: the folder ShadowMountPlus recorded (MountSource checks it holds the app),
		// then the homebrew folders on the drives people install to
		if (std::string source = MountSource(); !source.empty())
			return source;
		for (const char* drive : kInstallDrives)
			if (std::string folder = std::string(drive) + "/homebrew/" + kTitleId; holdsApp(folder))
				return folder;
		return std::string(kInstallDir);
	}

	namespace detail
	{
		inline std::string& AppDirSlot()
		{
			static std::string directory;
			return directory;
		}
	}

	// FindAppDir's answer, decided on first use (after ps5privilege::Acquire) and again by RefindAppDir
	inline const std::string& AppDir()
	{
		std::string& directory = detail::AppDirSlot();
		if (directory.empty())
			directory = FindAppDir();
		return directory;
	}

	// The app's folder looked for again, by the elevation helper's callers, before any thread starts:
	// the helper takes the process out of the sandbox, to the console's root, where the /app0 found
	// before is gone (3.5.0 then read its launcher's font from there, and on a console whose drives
	// the HEN leaves out the launcher never started, #34). Whether it moved.
	inline bool RefindAppDir()
	{
		std::string& directory = detail::AppDirSlot();
		if (directory.empty())
			return false;
		std::string found = FindAppDir();
		if (found == directory)
			return false;
		directory = std::move(found);
		return true;
	}

	// The app's own download0, which its sandbox mounts as /download0 and a process the HEN or the
	// elevation helper has taken out of it sees at /mnt/sandbox/PPSA99360_000/download0: the Switch
	// side's program keeps its trace there until it reaches /data (patches/eden)
	inline std::string SandboxDownload()
	{
		struct stat info{};
		if (stat("/download0", &info) == 0 && S_ISDIR(info.st_mode))
			return "/download0";
		return std::string("/mnt/sandbox/") + kTitleId + "_000/download0";
	}

	// The USB drive or extended storage a path is on ("/mnt/usb0" for "/mnt/usb0/homebrew/PPSA99360");
	// empty for any other place
	inline std::string DriveOf(const std::string& path)
	{
		return ecam_layout::DriveOf(path); // as Eden's program finds the app's drive
	}

	// The data folder, decided once by main, when the process sees the console's drives (after the
	// elevation helper): a Playtendeux-data folder at the top of the drive the app is installed on
	// (where ShadowMountPlus mounted it from, else the app's folder) holds everything, and nothing is
	// made in /data (#52). A first start on a drive, with no /data/playtendeux yet, makes that folder; an
	// app that has kept its data in /data goes on doing so until the folder is made (the guide's
	// "Everything on the app's drive" says how to move it). An app in /data, or mounted from an
	// image, keeps kDefaultRoot. Not a drive's ps5cemu folder: that one holds Wii U mods (app/mods.h),
	// and the app's backups and logs on a drive are Playtendeux-saves and Playtendeux-logs-... already.
	namespace detail
	{
		// from's entries into to, each renamed (the same drive: nothing copied): one already in to stays where
		// it was, and a folder in both has what is missing moved in, a level down at most
		inline void MergeInto(const std::string& from, const std::string& to, int depth, std::vector<std::string>& lines)
		{
			struct stat info{};
			if (ecam_layout::Status(from, info) != 0 || !S_ISDIR(info.st_mode))
				return;
			if (!ecam_layout::Present(to) && std::rename(from.c_str(), to.c_str()) == 0)
			{
				lines.push_back(from + " is now " + to);
				return;
			}
			mkdir(to.c_str(), 0777);
			std::vector<std::string> names;
			if (DIR* dir = opendir(from.c_str()))
			{
				while (const dirent* entry = readdir(dir))
					if (std::strcmp(entry->d_name, ".") != 0 && std::strcmp(entry->d_name, "..") != 0)
						names.push_back(entry->d_name);
				closedir(dir);
			}
			int moved = 0, kept = 0;
			for (const std::string& name : names)
			{
				const std::string source = from + "/" + name, target = to + "/" + name;
				struct stat there{};
				if (!ecam_layout::Present(target))
					moved += std::rename(source.c_str(), target.c_str()) == 0;
				else if (depth < 1 && ecam_layout::Status(source, info) == 0 && S_ISDIR(info.st_mode) &&
						 ecam_layout::Status(target, there) == 0 && S_ISDIR(there.st_mode))
					MergeInto(source, target, depth + 1, lines);
				else
					kept++;
			}
			const bool emptied = rmdir(from.c_str()) == 0;
			lines.push_back(from + ": " + std::to_string(moved) + " moved into " + to + (kept ? ", " + std::to_string(kept) + " already there kept where it was" : "") +
							(emptied ? ", its folder removed" : ""));
		}
	}

	// The data folders under the app's names before Playtendeux, moved into the new ones at each start before
	// anything opens them (main, before DecideRoot): /data/ps5cemu into kDefaultRoot, and each drive's
	// PS5CEMU-HAR-data into its kDriveRoot. Nothing is copied, written over or deleted, and a start after a
	// power cut finishes it. lines: what it did, for the boot log once it is open.
	inline void MoveRenamedFolders(std::vector<std::string>& lines, const std::string& before = kRootBefore, const std::string& now = kDefaultRoot,
		const std::string& drives = "/mnt")
	{
		detail::MergeInto(before, now, 0, lines);
		for (const char* drive : {"usb0", "usb1", "usb2", "usb3", "usb4", "usb5", "usb6", "usb7", "ext0", "ext1"})
			detail::MergeInto(drives + "/" + drive + "/" + kDriveRootBefore, drives + "/" + drive + "/" + kDriveRoot, 0, lines);
	}

	inline const std::string& DecideRoot()
	{
		std::string& root = detail::RootSlot();
		std::string drive = DriveOf(MountSource());
		if (drive.empty())
			drive = DriveOf(AppDir());
		if (drive.empty())
			return root;
		const std::string folder = drive + "/" + kDriveRoot;
		struct stat info{};
		const bool there = stat(folder.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
		const bool inData = stat(kDefaultRoot, &info) == 0;
		if (there || (!inData && mkdir(folder.c_str(), 0777) == 0))
			root = folder;
		return root;
	}

	inline std::string Eboot() { return AppDir() + "/eboot.bin"; }
	inline std::string Assets() { return AppDir() + "/assets"; }
	// Cemu's read-only data (gameProfiles, resources)
	inline std::string CemuData() { return Assets() + "/cemu"; }
}
