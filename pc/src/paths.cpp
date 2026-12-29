// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: where its data is (port/app/paths.h), and where games, BIOS and keys may be. Everything
// is in one folder of the player's, easy to find and to back up: PlayTendeux in their home folder
// (C:/Users/<name>/PlayTendeux, ~/PlayTendeux), laid out as the consoles' one folder: roms/, saves/, mods/,
// system/, cores/, launcher/. A folder named "PlayTendeux data" beside the program is used instead when it is
// there (a copy to carry on a drive), and PLAYTENDEUX_HOME names any other.
#include "app.h"
#include "../../port/app/paths.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <sys/stat.h>
#include <vector>

namespace
{
	std::string Slashes(std::string path)
	{
#ifdef _WIN32
		std::replace(path.begin(), path.end(), '\\', '/');
#endif
		while (path.size() > 1 && path.back() == '/' && !(path.size() == 3 && path[1] == ':'))
			path.pop_back();
		return path;
	}

	std::string Home()
	{
#ifdef _WIN32
		const char* home = std::getenv("USERPROFILE");
#else
		const char* home = std::getenv("HOME");
#endif
		return home ? Slashes(home) : "";
	}
}

namespace pcapp
{
	std::string DataFolder()
	{
		static const std::string folder = [] {
			if (const char* named = std::getenv("PLAYTENDEUX_HOME"); named && *named)
				return Slashes(named);
			std::error_code ec;
			if (const std::string beside = ProgramFolder() + "/PlayTendeux data"; std::filesystem::is_directory(beside, ec))
				return beside;
			const std::string home = Home();
			return (home.empty() ? ProgramFolder() : home) + "/PlayTendeux";
		}();
		return folder;
	}
}

namespace ps5paths
{
	const char* DesktopDefaultRoot()
	{
		static const std::string root = pcapp::DataFolder();
		return root.c_str();
	}

	const char* DesktopConsoleRoot()
	{
		static const std::string root = pcapp::DataFolder() + "/cores";
		return root.c_str();
	}

	std::string DesktopShown(const std::string& path)
	{
		std::string shown = path;
#ifdef _WIN32
		if (ecam_layout::Full(path) && path[0] != '/')
			std::replace(shown.begin(), shown.end(), '/', '\\');
#endif
		return shown;
	}

	namespace
	{
		namespace fs = std::filesystem;

		bool IsFolder(const std::string& path)
		{
			std::error_code ec;
			return !path.empty() && fs::is_directory(path, ec);
		}

		// a mount point: a folder on another device than the folder it is in
		bool Mounted(const std::string& path)
		{
			struct stat info{}, parent{};
			return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode) && stat(fs::path(path).parent_path().string().c_str(), &parent) == 0 &&
				   info.st_dev != parent.st_dev;
		}

		void Children(const std::string& folder, std::vector<std::string>& out, bool mountedOnly)
		{
			std::error_code ec;
			for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec))
				if (it->is_directory(ec) && (!mountedOnly || Mounted(it->path().string())))
					out.push_back(it->path().string());
		}
	}

	std::vector<std::string> DesktopDrives()
	{
		std::vector<std::string> drives;
#if defined(_WIN32)
		// every letter but the system's, which the player's folders below cover
		const char* system = std::getenv("SystemDrive");
		for (char letter = 'A'; letter <= 'Z'; letter++)
		{
			const std::string drive = std::string(1, letter) + ":/";
			if (IsFolder(drive) && !(system && std::toupper((unsigned char)system[0]) == letter))
				drives.push_back(drive);
		}
#elif defined(__APPLE__)
		// /Volumes' disks, but the startup disk's link to /
		std::vector<std::string> volumes;
		Children("/Volumes", volumes, false);
		std::error_code ec;
		for (const std::string& volume : volumes)
			if (!fs::is_symlink(volume, ec))
				drives.push_back(volume);
#elif defined(__ANDROID__)
		// the SD card and USB drives (a phone's own storage is /storage/emulated)
		std::vector<std::string> volumes;
		Children("/storage", volumes, false);
		for (const std::string& volume : volumes)
			if (volume != "/storage/emulated" && volume != "/storage/self")
				drives.push_back(volume);
#else
		// what the desktop mounted for the player (udisks: /run/media/USER, /media/USER), and other disks
		// mounted in /media and /mnt
		const char* user = std::getenv("USER");
		if (user && *user)
			for (const std::string& base : {std::string("/run/media/") + user, std::string("/media/") + user})
				Children(base, drives, true);
		Children("/media", drives, true);
		Children("/mnt", drives, true);
#endif
		std::sort(drives.begin(), drives.end());
		drives.erase(std::unique(drives.begin(), drives.end()), drives.end());
		return drives;
	}

	std::string DesktopPlaceName(const std::string& path)
	{
		if (const std::string label = pcapp::VolumeLabel(path); !label.empty())
			return label;
		const std::string name = path.substr(path.find_last_of('/') + 1);
		return name.empty() ? DesktopShown(path) : name;
	}

	std::vector<std::string> DesktopTabs()
	{
		std::vector<std::string> tabs{DesktopDefaultRoot()};
		if (const std::string home = Home(); IsFolder(home))
			tabs.push_back(home);
#ifdef _WIN32
		for (char letter = 'A'; letter <= 'Z'; letter++)
			if (const std::string drive = std::string(1, letter) + ":/"; IsFolder(drive))
				tabs.push_back(drive);
#else
		tabs.push_back("/");
		for (const std::string& drive : DesktopDrives())
			tabs.push_back(drive);
#endif
		return tabs;
	}

	std::vector<DesktopPlace> DesktopGamePlaces()
	{
		std::vector<DesktopPlace> places;
		const std::string home = Home();
		auto add = [&](const std::string& folder, int depth) {
			if (IsFolder(folder))
				places.push_back({folder, depth});
		};
		if (home.empty())
			return places;
		// the player's own folders, named as players name them
		for (const char* name : {"ROMs", "Roms", "roms", "ROMS", "Games", "games", "Emulation", "Emulators", "emulation", "retrodeck"})
			add(home + "/" + name, 5);
		for (const char* name : {"Downloads", "Documents", "Desktop"})
			add(home + "/" + name, 3);
		// other frontends' and emulators' folders: BIOS (RetroArch's system folder) and keys (Eden's, yuzu's and
		// its other forks', Ryujinx's), Cemu's keys.txt
#if defined(_WIN32)
		const std::string config = std::getenv("APPDATA") ? Slashes(std::getenv("APPDATA")) : home + "/AppData/Roaming";
		add("C:/RetroArch-Win64/system", 1);
		add(config + "/RetroArch/system", 1);
		for (const char* name : {"eden/keys", "yuzu/keys", "suyu/keys", "citron/keys", "Ryujinx/system", "Cemu"})
			add(config + "/" + name, 1);
#elif defined(__APPLE__)
		const std::string support = home + "/Library/Application Support";
		for (const char* name : {"RetroArch/system", "eden/keys", "yuzu/keys", "citron/keys", "Ryujinx/system", "Cemu"})
			add(support + "/" + name, 1);
#elif defined(__ANDROID__)
		add("/storage/emulated/0/ROMs", 5);
		add("/storage/emulated/0/Download", 3);
		add("/storage/emulated/0/RetroArch/system", 1);
#else
		const char* xdgConfig = std::getenv("XDG_CONFIG_HOME");
		const char* xdgData = std::getenv("XDG_DATA_HOME");
		const std::string config = xdgConfig && *xdgConfig ? xdgConfig : home + "/.config";
		// in a Flatpak XDG_DATA_HOME is its own: the host's is still ~/.local/share
		const std::string data = home + "/.local/share";
		(void)xdgData;
		add(config + "/retroarch/system", 1);
		add(home + "/.config/retroarch/system", 1);
		add(home + "/.var/app/org.libretro.RetroArch/config/retroarch/system", 1);
		for (const char* name : {"eden/keys", "yuzu/keys", "suyu/keys", "citron/keys", "Cemu"})
			add(data + "/" + name, 1);
		add(config + "/Ryujinx/system", 1);
		add(home + "/.config/Ryujinx/system", 1);
		for (const char* app : {"dev.eden_emu.eden/data/eden/keys", "org.yuzu_emu.yuzu/data/yuzu/keys", "io.github.ryubing.Ryujinx/config/Ryujinx/system",
				 "org.ryujinx.Ryujinx/config/Ryujinx/system", "info.cemu.Cemu/data/Cemu"})
			add(home + "/.var/app/" + app, 1);
#endif
		// the same folder named twice (a config folder that is ~/.config): once
		std::vector<DesktopPlace> unique;
		for (const DesktopPlace& place : places)
			if (std::none_of(unique.begin(), unique.end(), [&](const DesktopPlace& kept) { return kept.folder == place.folder; }))
				unique.push_back(place);
		return unique;
	}
}
