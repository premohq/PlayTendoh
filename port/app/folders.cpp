// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux 6.0: one folder for everything (folders.h).

#include "folders.h"

#include "paths.h"
#include "retro/registry.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <map>
#include <sys/stat.h>
#include <unistd.h>

#ifdef PS5FOLDERS_TEST
void FoldersTestStep();
#endif

namespace ps5folders
{
	namespace
	{
		constexpr const char* kRequest = "folders-request.txt";
		constexpr const char* kJournal = "folders-moving.txt";
		// The tree's folders at the top of the data folder
		constexpr const char* kTop[] = {"roms", "saves", "mods", "system", "cores", "launcher"};
		// The classics' data folders other apps read too: Yahballon's PS5N64X, PS5NESX, PS5GBCX and PS5GBAX
		// (tools/retro/sources.json). Moved only when the player asks
		constexpr const char* kShared[] = {"PS5N64", "PS5NES", "PS5GBC", "PS5GBA"};
		// The launcher's own files and folders at the top of the data folder, which go in launcher/ (whatever
		// else is there, a game dropped there included, stays)
		constexpr const char* kLauncherItems[] = {"ps5cemu.json", "ps5cemu.json.tmp", "ps5cemu.json.broken", "logs", "covers", "cache", "themes",
			"music", "amiibo", "figures", "es-de", "reports", "archives.bin", "library.json", "network-shares.txt", "retroachievements.json",
			"saves-before", "previous-version", "update-installed.txt",
			"files-opened", "got-range.txt", "restart.txt", "restart-refused.txt"};
		// Cemu's own files at the top of an install from before 5.0 (ps5paths::kCemuItems) but for those that
		// are parts of their own (games, updates, DLC, graphic packs, ReShade's, keys): its folder's in cores/cemu
		constexpr const char* kCemuOwn[] = {"settings.xml", "network_services.xml", "controllerProfiles", "gameProfiles", "mlc01",
			"shareddata.bin", "sdcard", "log.txt", "screenshots", "dump", "crashdump", "icons", "cafeLibs", "memorySearcher", "debugger",
			"resources", "cache/shaderCache"};
		// The Switch's user profiles, a system save Eden reads in its NAND, where it stays
		constexpr const char* kSwitchProfiles = "8000000000000010";

		bool Present(const std::string& path) { return ecam_layout::Present(path); }
		Group Made(const std::string& name, const std::vector<std::string>& consoles)
		{
			Group group;
			group.name = name;
			group.consoles = consoles;
			return group;
		}
		bool IsFolder(const std::string& path)
		{
			struct stat info{};
			return ecam_layout::Status(path, info) == 0 && S_ISDIR(info.st_mode);
		}
		bool IsFile(const std::string& path)
		{
			struct stat info{};
			return ecam_layout::Status(path, info) == 0 && !S_ISDIR(info.st_mode);
		}
		// Whether a path holds something to move: a file, or a folder with a file somewhere in it (the empty
		// folders earlier starts made do not count). Present first: where lstat is refused, HoldsFiles takes a
		// path that is not there for one that holds
		bool Holds(const std::string& path) { return Present(path) && ecam_layout::HoldsFiles(path); }

		std::vector<std::string> Names(const std::string& folder)
		{
			std::vector<std::string> names;
			if (DIR* dir = opendir(folder.c_str()))
			{
				while (const dirent* entry = readdir(dir))
					if (std::strcmp(entry->d_name, ".") != 0 && std::strcmp(entry->d_name, "..") != 0)
						names.push_back(entry->d_name);
				closedir(dir);
			}
			std::sort(names.begin(), names.end());
			return names;
		}

		// A folder and those above it, open to every user as the app's folders are (app/file_modes.h)
		void MakeFolders(const std::string& path)
		{
			struct stat info{};
			if (path.empty() || path == "/" || stat(path.c_str(), &info) == 0)
				return;
			MakeFolders(ecam_layout::Parent(path));
			if (mkdir(path.c_str(), 0777) == 0)
				chmod(path.c_str(), 0777);
		}

		// Empty folders under path, and path once it is one, removed: never a file
		bool RemoveEmpty(const std::string& path, int depth = 0)
		{
			struct stat info{};
			if (ecam_layout::Status(path, info) != 0)
				return errno == ENOENT;
			if (!S_ISDIR(info.st_mode) || depth > 16)
				return false;
			bool empty = true;
			for (const std::string& name : Names(path))
				empty = RemoveEmpty(path + "/" + name, depth + 1) && empty;
			return empty && rmdir(path.c_str()) == 0;
		}

		// Whether from can be renamed to to: nothing there yet and the same drive (a rename moves nothing across
		// drives), or a folder there whose files from's do not meet
		bool Check(const std::string& from, const std::string& to, Group& group)
		{
			struct stat source{}, target{};
			if (ecam_layout::Status(from, source) != 0)
				return true;
			if (ecam_layout::Status(to, target) != 0)
			{
				std::string parent = ecam_layout::Parent(to);
				struct stat there{};
				while (stat(parent.c_str(), &there) != 0 && parent != "/")
					parent = ecam_layout::Parent(parent);
				if (there.st_dev == source.st_dev)
					return true;
				group.blocked = to;
				group.otherDrive = true;
				return false;
			}
			if (S_ISDIR(source.st_mode) && S_ISDIR(target.st_mode))
			{
				for (const std::string& name : Names(from))
					if (!Check(from + "/" + name, to + "/" + name, group))
						return false;
				return true;
			}
			group.blocked = to;
			return false;
		}

		// from renamed to to; into a folder there already, what it holds, one by one, never over a file, and from's
		// folder removed once empty. Made again after a power cut, it finishes: from gone is done
		bool Step(const std::string& from, const std::string& to, std::string& error)
		{
			struct stat source{}, target{};
			if (ecam_layout::Status(from, source) != 0)
			{
				if (errno == ENOENT || errno == ENOTDIR)
					return true;
				error = from + ": " + std::strerror(errno);
				return false;
			}
			if (ecam_layout::Status(to, target) != 0)
			{
				MakeFolders(ecam_layout::Parent(to));
				if (std::rename(from.c_str(), to.c_str()) == 0)
					return true;
				error = from + " to " + to + ": " + std::strerror(errno);
				return false;
			}
			if (!S_ISDIR(source.st_mode) || !S_ISDIR(target.st_mode))
			{
				error = to + " is there already";
				return false;
			}
			for (const std::string& name : Names(from))
				if (!Step(from + "/" + name, to + "/" + name, error))
					return false;
			if (rmdir(from.c_str()) == 0)
				return true;
			error = from + ": " + std::strerror(errno);
			return false;
		}

		std::vector<std::string> ReadLines(const std::string& path)
		{
			std::vector<std::string> lines;
			if (FILE* file = std::fopen(path.c_str(), "rb"))
			{
				std::string text;
				char buffer[4096];
				for (size_t got; (got = std::fread(buffer, 1, sizeof(buffer), file)) > 0;)
					text.append(buffer, got);
				std::fclose(file);
				for (size_t start = 0; start < text.size();)
				{
					size_t end = text.find('\n', start);
					if (end == std::string::npos)
						end = text.size();
					std::string line = text.substr(start, end - start);
					while (!line.empty() && line.back() == '\r')
						line.pop_back();
					if (!line.empty())
						lines.push_back(line);
					start = end + 1;
				}
			}
			return lines;
		}

		// written whole, then put in place of the one before: a power cut leaves one or the other
		bool WriteLines(const std::string& path, const std::vector<std::string>& lines)
		{
			const std::string next = path + ".new";
			FILE* file = std::fopen(next.c_str(), "wb");
			if (!file)
				return false;
			bool ok = true;
			for (const std::string& line : lines)
				ok = ok && std::fputs((line + "\n").c_str(), file) >= 0;
			ok = ok && std::fflush(file) == 0;
			fsync(fileno(file));
			ok = std::fclose(file) == 0 && ok;
			chmod(next.c_str(), 0666);
			return ok && std::rename(next.c_str(), path.c_str()) == 0;
		}

		std::vector<std::string> Fields(const std::string& line)
		{
			std::vector<std::string> fields;
			for (size_t start = 0;;)
			{
				const size_t tab = line.find('\t', start);
				fields.push_back(line.substr(start, tab == std::string::npos ? std::string::npos : tab - start));
				if (tab == std::string::npos)
					return fields;
				start = tab + 1;
			}
		}

		std::string Text(const std::string& path)
		{
			std::string text;
			if (FILE* file = std::fopen(path.c_str(), "rb"))
			{
				char buffer[4096];
				for (size_t got; text.size() < (1u << 20) && (got = std::fread(buffer, 1, sizeof(buffer), file)) > 0;)
					text.append(buffer, got);
				std::fclose(file);
			}
			return text;
		}
		// <name>value</name> in Cemu's settings.xml; empty without it
		std::string XmlValue(const std::string& text, const std::string& name)
		{
			const size_t open = text.find("<" + name + ">");
			if (open == std::string::npos)
				return {};
			const size_t start = open + name.size() + 2, close = text.find("</" + name + ">", start);
			return close == std::string::npos ? std::string() : text.substr(start, close - start);
		}
		// "name": "value" in Eden's prosperoeden.json (a path: no escapes in it but \/); empty without it
		std::string JsonString(const std::string& text, const std::string& name)
		{
			const size_t key = text.find("\"" + name + "\"");
			if (key == std::string::npos)
				return {};
			const size_t colon = text.find(':', key), open = colon == std::string::npos ? colon : text.find('"', colon);
			if (open == std::string::npos)
				return {};
			std::string value;
			for (size_t at = open + 1; at < text.size() && text[at] != '"'; at++)
				if (text[at] != '\\')
					value += text[at];
			return value;
		}

		std::string Base(const std::string& path) { return path.substr(path.find_last_of('/') + 1); }

		const char* Name(Request request)
		{
			switch (request)
			{
			case Request::Move: return "move";
			case Request::MoveShared: return "move-shared";
			case Request::Keep: return "keep";
			case Request::PutBack: return "back";
			case Request::None: break;
			}
			return "";
		}

		std::string Joined(const std::vector<std::string>& names)
		{
			std::string text;
			for (const std::string& name : names)
				text += (text.empty() ? "" : ", ") + name;
			return text;
		}
	}

	bool Plan::Moves(bool shared) const
	{
		for (const Group& group : groups)
			if (group.Moves(shared))
				return true;
		return false;
	}

	bool Plan::Shared() const
	{
		for (const Group& group : groups)
			if (group.shared && !group.renames.empty() && group.blocked.empty())
				return true;
		return false;
	}

	Plan Look(const std::string& root, const std::string& console)
	{
		Plan plan;
		const ecam_layout::Folders folders = ecam_layout::ReadFolders(root);
		auto tree = [&](const std::string& part) { return root + "/" + part; };
		auto inTree = [&](const std::string& path) {
			for (const char* top : kTop)
				if (ps5paths::Within(path, root + "/" + top))
					return true;
			return false;
		};
		// A part's folder now: before an install has chosen, where it was (legacy); after, where folders.txt keeps
		// it, and empty for one in the tree already
		auto now = [&](const std::string& part, const std::string& legacy) {
			if (!folders.decided)
				return legacy;
			return folders.Kept(part) && !inTree(folders.Of(part)) ? folders.Of(part) : std::string();
		};
		// A part's folder renamed whole into its place, when it holds anything; a folder two sides share (the
		// Game Boy's and the Game Boy Color's) is moved once, with the first, and the second keeps it there
		auto whole = [&](Group& group, const std::string& part, const std::string& legacy) {
			const std::string from = now(part, legacy);
			if (from.empty() || !Holds(from))
				return;
			group.places.push_back({part, from});
			for (const Rename& rename : group.renames)
				if (rename.from == from)
				{
					group.after.push_back({part, rename.to});
					return;
				}
			group.renames.push_back({from, tree(part)});
		};
		// An emulator's own folder, last: whole when it is a folder of its own, and removed if only empty folders
		// are left in it
		auto core = [&](Group& group, const std::string& part, const std::string& legacy) {
			const std::string from = now(part, legacy);
			if (from.empty() || from == root || from == console)
				return;
			if (Holds(from))
				whole(group, part, from);
			else if (Present(from))
				group.emptied.push_back(from);
		};

		// The launcher's own, first: the Switch's covers and logs go in its folders once it has moved, and Put back,
		// the last first, takes them out before it. Its cache/ child by child: before 5.0 Cemu's shader cache was in
		// it, which the Wii U's takes
		std::string launcher = tree("launcher"); // where the launcher's own are once this plan is made
		{
			Group group = Made("launcher", {});
			if (const std::string from = now("launcher", root); !from.empty())
			{
				bool any = false;
				for (const char* item : kLauncherItems)
				{
					const std::string path = from + "/" + item;
					if (std::strcmp(item, "cache") == 0 && IsFolder(path))
					{
						for (const std::string& name : Names(path))
							if (name != "shaderCache")
							{
								group.renames.push_back({path + "/" + name, tree("launcher") + "/cache/" + name});
								any = true;
							}
						group.emptied.push_back(path);
					}
					else if (Present(path))
					{
						group.renames.push_back({path, tree("launcher") + "/" + item});
						any = true;
					}
				}
				if (any)
					group.places.push_back({"launcher", from});
				for (const Rename& rename : group.renames)
					if (!Check(rename.from, rename.to, group))
						break;
				if (!group.blocked.empty())
					launcher = from;
			}
			plan.groups.push_back(std::move(group));
		}

		// The Wii U's: Cemu's folder (its own, the data folder's cemu/, or the data folder itself before 5.0)
		{
			Group group = Made("wiiu", {"wiiu"});
			const std::string cemu = folders.decided ? now("cores/cemu", "") : ecam_layout::Cemu(root);
			whole(group, "roms/wiiu", cemu + "/games");
			whole(group, "roms/wiiu/updates", cemu + "/updates");
			whole(group, "roms/wiiu/dlc", cemu + "/dlc");
			// the saves and accounts: its MLC's usr/save, when the MLC is Cemu's own; one chosen elsewhere stays
			// where it is, with its saves
			{
				const std::string mlc = ps5paths::Renamed(XmlValue(Text((cemu.empty() ? tree("cores/cemu") : cemu) + "/settings.xml"), "mlc_path"));
				const std::string kDefault = ps5paths::kDefaultRoot;
				bool own = mlc.empty();
				for (const std::string& known : {cemu + "/mlc01", root + "/mlc01", root + "/cemu/mlc01", tree("cores/cemu") + "/mlc01",
						 kDefault + "/mlc01", kDefault + "/cemu/mlc01", ecam_layout::Sibling(kDefault, "cemu") + "/mlc01",
						 ecam_layout::Sibling(root, "cemu") + "/mlc01"})
					own = own || mlc == known;
				if (own)
				{
					// (a kept part elsewhere than Cemu's own MLC is a chosen one: it stays)
					const std::string from = now("saves/wiiu", cemu + "/mlc01/usr/save");
					if (!folders.decided || from == folders.Of("cores/cemu") + "/mlc01/usr/save")
						whole(group, "saves/wiiu", cemu + "/mlc01/usr/save");
				}
				else if (!folders.decided)
				{
					group.places.push_back({"saves/wiiu", mlc + "/usr/save"});
					group.after.push_back({"saves/wiiu", mlc + "/usr/save"});
				}
			}
			whole(group, "mods/wiiu", cemu + "/graphicPacks");
			whole(group, "mods/wiiu/reshade", cemu + "/reshade");
			// keys.txt, otp.bin and seeprom.bin, one by one: Cemu's folder holds them
			if (const std::string from = now("system/wiiu", cemu); !from.empty())
			{
				bool any = false;
				for (const char* name : {"keys.txt", "otp.bin", "seeprom.bin"})
					if (IsFile(from + "/" + name))
					{
						group.renames.push_back({from + "/" + name, tree("system/wiiu") + "/" + name});
						any = true;
					}
				if (any)
					group.places.push_back({"system/wiiu", from});
			}
			// its own files: its folder whole, or, at the top of the data folder (before 5.0), one by one
			if (const std::string from = now("cores/cemu", cemu); from == root)
			{
				bool any = false;
				for (const char* item : kCemuOwn)
					if (Present(root + "/" + item))
					{
						group.renames.push_back({root + "/" + item, tree("cores/cemu") + "/" + item});
						any = true;
					}
				if (any)
					group.places.push_back({"cores/cemu", root});
				group.emptied.push_back(root + "/cache");
			}
			else
				core(group, "cores/cemu", cemu);
			plan.groups.push_back(std::move(group));
		}

		// The 3DS's: Azahar's folder
		{
			Group group = Made("3ds", {"3ds"});
			const std::string azahar = folders.decided ? now("cores/azahar", "") : ecam_layout::System(root, "azahar");
			whole(group, "roms/3ds", azahar + "/games");
			whole(group, "roms/3ds/updates", azahar + "/updates");
			whole(group, "roms/3ds/dlc", azahar + "/dlc");
			// the saves: each game's save data and the extra data, from where they are on its SD card (the games
			// installed there stay, with Azahar)
			if (const std::string from = now("saves/3ds", azahar + "/sdmc"); !from.empty())
			{
				bool any = false;
				for (const std::string& id0 : Names(from + "/Nintendo 3DS"))
					for (const std::string& id1 : Names(from + "/Nintendo 3DS/" + id0))
					{
						const std::string ids = "/Nintendo 3DS/" + id0 + "/" + id1;
						for (const std::string& high : Names(from + ids + "/title"))
							for (const std::string& low : Names(from + ids + "/title/" + high))
								if (const std::string data = ids + "/title/" + high + "/" + low + "/data"; Holds(from + data))
								{
									group.renames.push_back({from + data, tree("saves/3ds") + data});
									any = true;
								}
						if (Holds(from + ids + "/extdata"))
						{
							group.renames.push_back({from + ids + "/extdata", tree("saves/3ds") + ids + "/extdata"});
							any = true;
						}
					}
				if (any)
					group.places.push_back({"saves/3ds", from});
			}
			whole(group, "saves/3ds/states", azahar + "/states");
			whole(group, "mods/3ds", azahar + "/load");
			whole(group, "mods/3ds/cheats", azahar + "/cheats");
			whole(group, "system/3ds", azahar + "/sysdata");
			core(group, "cores/azahar", azahar);
			plan.groups.push_back(std::move(group));
		}

		// The DS's: melonDS's folder
		{
			Group group = Made("ds", {"ds"});
			const std::string melonds = folders.decided ? now("cores/melonds", "") : ecam_layout::System(root, "melonds");
			whole(group, "roms/ds", melonds + "/games");
			whole(group, "roms/ds/slot2", melonds + "/slot2");
			whole(group, "saves/ds", melonds + "/saves");
			whole(group, "saves/ds/slot2", melonds + "/slot2-saves");
			whole(group, "saves/ds/states", melonds + "/states");
			whole(group, "mods/ds/cheats", melonds + "/cheats");
			whole(group, "system/ds", melonds + "/bios");
			core(group, "cores/melonds", melonds);
			plan.groups.push_back(std::move(group));
		}

		// The Switch's: Eden's folder, on /data or beside the data folder on the app's drive, and its game files
		// folder's (keys, firmware, games, updates, DLC, mods, cheats) when that is Eden's own: one chosen in its
		// settings, or a standalone ProsperoEden's, stays
		{
			Group group = Made("switch", {"switch"});
			const std::string eden = folders.decided ? now("cores/eden", "") : ecam_layout::Eden(console, ecam_layout::DriveData());
			bool own = true;
			if (!folders.decided)
			{
				const std::string saved = JsonString(Text(eden + "/config/prosperoeden.json"), "game_files");
				if (!saved.empty())
					own = saved == eden || saved == console + "/eden" || saved == std::string(ps5paths::kRootBefore) + "/eden" ||
						  saved == ecam_layout::Sibling(console, "eden");
				else
					own = Present(eden + "/keys/prod.keys") || !Present(ecam_layout::Parent(console) + "/prosperoeden/keys/prod.keys");
			}
			if (own)
			{
				whole(group, "roms/switch", eden + "/roms");
				whole(group, "roms/switch/updates", eden + "/updates");
				whole(group, "roms/switch/dlc", eden + "/dlc");
				whole(group, "mods/switch", eden + "/mods");
				whole(group, "mods/switch/cheats", eden + "/cheats");
				if (const std::string from = now("system/switch", eden); !from.empty())
				{
					bool any = false;
					for (const char* child : {"keys", "firmware"})
						if (Holds(from + "/" + child))
						{
							group.renames.push_back({from + "/" + child, tree("system/switch") + "/" + child});
							any = true;
						}
					if (any)
						group.places.push_back({"system/switch", from});
				}
			}
			// the saves: Eden's save folder's user/save (the games') and system/save but the user profiles
			if (const std::string from = now("saves/switch", eden + "/user/nand"); !from.empty())
			{
				bool any = false;
				if (Holds(from + "/user/save"))
				{
					group.renames.push_back({from + "/user/save", tree("saves/switch") + "/user/save"});
					any = true;
				}
				for (const std::string& id : Names(from + "/system/save"))
					if (id != kSwitchProfiles && Holds(from + "/system/save/" + id))
					{
						group.renames.push_back({from + "/system/save/" + id, tree("saves/switch") + "/system/save/" + id});
						any = true;
					}
				if (any)
					group.places.push_back({"saves/switch", from});
			}
			// its covers and logs, with the launcher's once its own folder is in the one folder (ecam_layout::EdenCovers,
			// EdenLogs); kept with it otherwise
			if (const std::string from = now("cores/eden", eden); !from.empty() && Holds(from))
				for (const auto& [child, to] : {std::pair<const char*, std::string>{"covers", launcher + "/covers/switch"},
						 std::pair<const char*, std::string>{"logs", launcher + "/logs/eden"}})
					if (Holds(from + "/" + child))
						group.renames.push_back({from + "/" + child, to});
			core(group, "cores/eden", eden);
			plan.groups.push_back(std::move(group));
		}

		// The classics (the libretro sides; the GameCube's and the Wii's program, Porpoise X, reads its folder
		// itself): a group for each folder in /data, the games folder's and the data folder's
		{
			std::map<std::string, size_t> at;
			auto group = [&](const std::string& folder) -> Group& {
				const std::string name = Base(folder);
				if (const auto found = at.find(name); found != at.end())
					return plan.groups[found->second];
				Group made = Made(name, {});
				made.shared = std::find_if(std::begin(kShared), std::end(kShared), [&](const char* shared) { return name == shared; }) != std::end(kShared);
				made.emptied.push_back(folder);
				at[name] = plan.groups.size();
				plan.groups.push_back(std::move(made));
				return plan.groups.back();
			};
			// (the registry's folders are in /data: beside console, which is /data's playtendeux)
			auto beside = [&](const char* path) { return ecam_layout::Parent(console) + std::string(path).substr(std::strlen("/data")); };
			for (const ps5retro::System& system : ps5retro::kSystems)
			{
				if (!*system.core)
					continue;
				const std::string key = system.key, data = beside(system.data), games = beside(system.games);
				Group& gamesGroup = group(ecam_layout::Parent(games));
				if (std::find(gamesGroup.consoles.begin(), gamesGroup.consoles.end(), key) == gamesGroup.consoles.end())
					gamesGroup.consoles.push_back(key);
				whole(gamesGroup, "roms/" + key, games);
				Group& dataGroup = group(data);
				if (std::find(dataGroup.consoles.begin(), dataGroup.consoles.end(), key) == dataGroup.consoles.end())
					dataGroup.consoles.push_back(key);
				whole(dataGroup, "saves/" + key, data + "/saves");
				whole(dataGroup, "saves/" + key + "/states", data + "/states");
				whole(dataGroup, "system/" + key, data + "/system");
				whole(dataGroup, "mods/" + key + "/cheats", data + "/cheats");
			}
		}

		// what keeps each where it is: a file in the way, another drive (the launcher's checked already)
		for (Group& group : plan.groups)
			for (const Rename& rename : group.name == "launcher" ? std::vector<Rename>{} : group.renames)
				if (!Check(rename.from, rename.to, group))
					break;
		return plan;
	}

	bool Ask(const std::string& root, Request request)
	{
		const std::string file = root + "/" + kRequest;
		if (request == Request::None)
			return unlink(file.c_str()) == 0 || errno == ENOENT;
		return WriteLines(file, {Name(request)});
	}

	Request Asked(const std::string& root)
	{
		const auto lines = ReadLines(root + "/" + kRequest);
		const std::string word = lines.empty() ? std::string() : lines[0];
		for (Request request : {Request::Move, Request::MoveShared, Request::Keep, Request::PutBack})
			if (word == Name(request))
				return request;
		return Request::None;
	}

	namespace
	{
		// folders.txt's lines, written whole, each once (a start after a power cut between writing it and letting go
		// of the journal writes it again)
		bool WriteRecord(const std::string& root, const std::vector<std::string>& lines)
		{
			std::vector<std::string> all{ecam_layout::kFoldersHeader};
			for (const std::string& line : lines)
				if (std::find(all.begin(), all.end(), line) == all.end())
					all.push_back(line);
			return WriteLines(root + "/" + ecam_layout::kFolders, all);
		}
		std::string Line(const char* kind, const std::string& root, const std::string& first, const std::string& second)
		{
			return std::string(kind) + "\t" + first + "\t" + ecam_layout::Relative(root, second);
		}

		// The journal: what a move or Put back is to do, written before anything moves, and each group's end as
		// it comes ("done", "failed"). Its first line is the request ("move", "back"); then for each group:
		//   group <name>, place <part> <folder>, after <part> <folder>, rename <from> <to>, empty <folder>
		struct Journal
		{
			std::string kind;
			std::vector<Group> groups;
			std::map<std::string, std::string> ends; // a group's name: "done", or "failed" and why
		};

		std::vector<std::string> Lines(const std::string& root, const Journal& journal)
		{
			std::vector<std::string> lines{journal.kind};
			for (const Group& group : journal.groups)
			{
				lines.push_back("group\t" + group.name);
				for (const Place& place : group.places)
					lines.push_back("place\t" + place.part + "\t" + ecam_layout::Relative(root, place.folder));
				for (const Place& place : group.after)
					lines.push_back("after\t" + place.part + "\t" + ecam_layout::Relative(root, place.folder));
				for (const Rename& rename : group.renames)
					lines.push_back("rename\t" + ecam_layout::Relative(root, rename.from) + "\t" + ecam_layout::Relative(root, rename.to));
				for (const std::string& folder : group.emptied)
					lines.push_back("empty\t" + ecam_layout::Relative(root, folder));
			}
			for (const auto& [name, end] : journal.ends)
				lines.push_back("end\t" + name + "\t" + end);
			return lines;
		}

		Journal ReadJournal(const std::string& root, const std::vector<std::string>& lines)
		{
			Journal journal;
			if (lines.empty())
				return journal;
			journal.kind = lines[0];
			for (size_t i = 1; i < lines.size(); i++)
			{
				const auto fields = Fields(lines[i]);
				if (fields.size() == 2 && fields[0] == "group")
					journal.groups.push_back(Made(fields[1], {}));
				else if (fields.size() >= 3 && fields[0] == "end")
					journal.ends[fields[1]] = lines[i].substr(fields[0].size() + fields[1].size() + 2); // ("failed", a tab, why)
				else if (journal.groups.empty())
					continue;
				else if (fields.size() == 3 && fields[0] == "place")
					journal.groups.back().places.push_back({fields[1], ecam_layout::Absolute(root, fields[2])});
				else if (fields.size() == 3 && fields[0] == "after")
					journal.groups.back().after.push_back({fields[1], ecam_layout::Absolute(root, fields[2])});
				else if (fields.size() == 3 && fields[0] == "rename")
					journal.groups.back().renames.push_back({ecam_layout::Absolute(root, fields[1]), ecam_layout::Absolute(root, fields[2])});
				else if (fields.size() == 2 && fields[0] == "empty")
					journal.groups.back().emptied.push_back(ecam_layout::Absolute(root, fields[1]));
			}
			return journal;
		}

		// Each group's renames, but those ended already; a group whose rename fails is put back whole. Its end
		// written down as it comes, so a start after a power cut takes up the next
		void RunJournal(const std::string& root, Journal& journal, std::vector<std::string>& log)
		{
			const std::string file = root + "/" + kJournal;
			for (const Group& group : journal.groups)
			{
				if (journal.ends.count(group.name))
					continue;
				std::string error;
				bool ok = true;
				for (const Rename& rename : group.renames)
				{
#ifdef PS5FOLDERS_TEST
					FoldersTestStep(); // (tools/tests/test-folders.cpp: a power cut between two renames)
#endif
					if (!Step(rename.from, rename.to, error))
					{
						ok = false;
						break;
					}
				}
				if (ok)
				{
					for (const Rename& rename : group.renames)
						log.push_back(group.name + ": " + rename.from + " is now " + rename.to);
					for (const std::string& folder : group.emptied)
						if (folder != root && folder != ecam_layout::Parent(root) && folder != ps5paths::kDefaultRoot && Present(folder) && RemoveEmpty(folder))
							log.push_back(group.name + ": " + folder + ", left empty, removed");
					journal.ends[group.name] = "done";
				}
				else
				{
					// all of it back where it was, so it is whole in one place
					log.push_back(group.name + ": " + error + "; left as it was");
					for (auto rename = group.renames.rbegin(); rename != group.renames.rend(); ++rename)
					{
						std::string undo;
						if (!Step(rename->to, rename->from, undo))
							log.push_back(group.name + ": " + undo);
					}
					journal.ends[group.name] = "failed\t" + error;
				}
				WriteLines(file, Lines(root, journal));
			}
		}

		bool Done(const Journal& journal, const std::string& name)
		{
			const auto end = journal.ends.find(name);
			return end != journal.ends.end() && end->second == "done";
		}

		// folders.txt after a move: what it said, but where the groups moved now are, with their renames and
		// where their parts were; the groups that did not move kept where they are
		bool RecordMove(const std::string& root, const Journal& journal, Outcome& outcome, std::vector<std::string>& log)
		{
			const ecam_layout::Folders before = ecam_layout::ReadFolders(root);
			std::vector<std::string> lines;
			std::vector<std::string> placed; // parts with an "at" line
			auto at = [&](const std::string& part, const std::string& folder) {
				if (std::find(placed.begin(), placed.end(), part) != placed.end())
					return;
				placed.push_back(part);
				lines.push_back(Line("at", root, part, folder));
			};
			std::vector<std::string> moving; // the parts moved now
			for (const Group& group : journal.groups)
				if (Done(journal, group.name))
					for (const Place& place : group.places)
						moving.push_back(place.part);
			for (const Group& group : journal.groups)
			{
				if (!Done(journal, group.name))
				{
					for (const Place& place : group.places)
						at(place.part, place.folder);
					if (!group.renames.empty() && journal.ends.count(group.name))
						outcome.kept.push_back(group.name);
					continue;
				}
				for (const Place& place : group.after)
					at(place.part, place.folder);
				if (!group.renames.empty())
					outcome.moved.push_back(group.name);
			}
			for (const auto& [part, folder] : before.at)
				if (std::find(moving.begin(), moving.end(), part) == moving.end())
					at(part, folder);
			for (const auto& [part, folder] : before.was)
				lines.push_back(Line("was", root, part, folder));
			for (const auto& [from, to] : before.moved)
				lines.push_back("moved\t" + ecam_layout::Relative(root, from) + "\t" + ecam_layout::Relative(root, to));
			for (const Group& group : journal.groups)
				if (Done(journal, group.name))
				{
					for (const Place& place : group.places)
						lines.push_back(Line("was", root, place.part, place.folder));
					for (const Rename& rename : group.renames)
						lines.push_back("moved\t" + ecam_layout::Relative(root, rename.from) + "\t" + ecam_layout::Relative(root, rename.to));
				}
			if (WriteRecord(root, lines))
				return outcome.decided = true;
			log.push_back("folders.txt could not be written; the next start writes it");
			return false;
		}

		// folders.txt after Put back: every part where it was before the move, kept there
		bool RecordBack(const std::string& root, std::vector<std::string>& log)
		{
			const ecam_layout::Folders before = ecam_layout::ReadFolders(root);
			std::vector<std::string> lines, placed;
			for (const auto& [part, folder] : before.was)
			{
				placed.push_back(part);
				lines.push_back(Line("at", root, part, folder));
			}
			for (const auto& [part, folder] : before.at)
				if (std::find(placed.begin(), placed.end(), part) == placed.end())
				{
					placed.push_back(part);
					lines.push_back(Line("at", root, part, folder));
				}
			if (WriteRecord(root, lines))
				return true;
			log.push_back("folders.txt could not be written; the next start writes it");
			return false;
		}

		// Keep: every part kept where it is
		bool RecordKeep(const std::string& root, const Plan& plan)
		{
			std::vector<std::string> lines, placed;
			for (const Group& group : plan.groups)
				for (const Place& place : group.places)
					if (std::find(placed.begin(), placed.end(), place.part) == placed.end())
					{
						placed.push_back(place.part);
						lines.push_back(Line("at", root, place.part, place.folder));
					}
			return WriteRecord(root, lines);
		}

		// A move, or Put back, made to its end: folders.txt, then the journal let go of (kept while folders.txt
		// could not be written, for the next start to write it)
		void Finish(const std::string& root, Journal& journal, Outcome& outcome, std::vector<std::string>& log)
		{
			RunJournal(root, journal, log);
			bool recorded = true;
			if (journal.kind == "back")
			{
				if (Done(journal, "back"))
				{
					recorded = RecordBack(root, log);
					outcome.moved.push_back("back");
					// the tree's folders the move had made, left empty
					for (const char* top : kTop)
						RemoveEmpty(root + "/" + top);
				}
				else
				{
					const std::string& end = journal.ends["back"];
					outcome.blocked = end.compare(0, 7, "failed\t") == 0 ? end.substr(7) : end;
				}
			}
			else
				recorded = RecordMove(root, journal, outcome, log);
			if (recorded)
				unlink((root + "/" + kJournal).c_str());
		}
	}

	Outcome Start(const std::string& root, const std::string& console, std::vector<std::string>& log)
	{
		Outcome outcome;
		// (a new install's first start: the data folder is not there yet, and folders.txt goes in it)
		MakeFolders(root);
		const std::string file = root + "/" + kJournal;
		// a move or Put back a power cut left: finished
		if (Present(file))
		{
			Journal journal = ReadJournal(root, ReadLines(file));
			outcome.request = journal.kind == "back" ? Request::PutBack : Request::Move;
			log.push_back(std::string(journal.kind == "back" ? "putting back" : "one folder") + ", after a start that did not finish");
			Finish(root, journal, outcome, log);
			Ask(root, Request::None);
			return outcome;
		}
		const Request request = Asked(root);
		outcome.request = request;
		Ask(root, Request::None);
		const ecam_layout::Folders folders = ecam_layout::ReadFolders(root);
		if (request == Request::PutBack)
		{
			if (!folders.decided || folders.moved.empty())
			{
				log.push_back("Put back: nothing was moved");
				return outcome;
			}
			// the renames undone, the last first
			Group back = Made("back", {});
			for (auto moved = folders.moved.rbegin(); moved != folders.moved.rend(); ++moved)
				back.renames.push_back({moved->second, moved->first});
			for (const Rename& rename : back.renames)
				if (!Check(rename.from, rename.to, back))
				{
					log.push_back("Put back: nothing moved, " + back.blocked + (back.otherDrive ? " is on another drive" : " is there already"));
					outcome.blocked = back.blocked;
					return outcome;
				}
			Journal journal{"back", {back}, {}};
			if (!WriteLines(file, Lines(root, journal)))
			{
				log.push_back("Put back: " + file + " could not be written, nothing moved");
				return outcome;
			}
			log.push_back("putting back " + std::to_string(back.renames.size()) + " folders and files");
			Finish(root, journal, outcome, log);
			return outcome;
		}
		if (request == Request::Keep)
		{
			if (!folders.decided && RecordKeep(root, Look(root, console)))
			{
				outcome.decided = true;
				log.push_back("one folder: every folder kept where it is; what is not there yet goes in " + root);
			}
			return outcome;
		}
		const Plan plan = Look(root, console);
		// a new install, or one with nothing to move at all (only the empty folders earlier starts made, the folders
		// other apps read, those on another drive or with a file in the way): the one folder at once, unasked, the
		// empty folders let go of and the rest kept where it is. One with anything to move, the launcher's own files
		// alone included, is asked first (the launcher's sheet)
		const bool unasked = !folders.decided && !plan.Moves(false) && request == Request::None;
		if (request != Request::Move && request != Request::MoveShared && !unasked)
			return outcome;
		const bool shared = request == Request::MoveShared;
		Journal journal{"move", {}, {}};
		for (const Group& group : plan.groups)
		{
			if (!group.blocked.empty() && !group.renames.empty())
				log.push_back(group.name + ": stays, " + group.blocked + (group.otherDrive ? " is on another drive" : " is there already"));
			else if (group.shared && !shared && !group.renames.empty())
				log.push_back(group.name + ": stays, other apps read it too");
			journal.groups.push_back(group);
			// (one with nothing to move is done at once: its empty folders let go of; one other apps read, left alone)
			if ((!group.renames.empty() && !group.Moves(shared)) || (group.shared && !shared))
				journal.ends[group.name] = "kept";
		}
		if (!WriteLines(file, Lines(root, journal)))
		{
			log.push_back("one folder: " + file + " could not be written, nothing moved");
			return outcome;
		}
		std::vector<std::string> names;
		for (const Group& group : plan.groups)
			if (group.Moves(shared))
				names.push_back(group.name);
		log.push_back(std::string(unasked ? "one folder, at once (nothing to move): " : "one folder: moving ") +
					  (names.empty() ? std::string("nothing") : Joined(names)));
		Finish(root, journal, outcome, log);
		return outcome;
	}
}
