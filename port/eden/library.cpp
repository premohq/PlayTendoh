// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
#include "library.h"
#include "addons.h"
#include "exefs.h"
#include "switch_file.h"
#include "nx_files.h"
#ifdef PLAYTENDEUX_DESKTOP
#include "eden_core.h"
#endif
#include "../eglantine/launch.h"
#include "../app/found_folders.h"
#include "../app/gameinfo.h"
#include "../app/lang.h"
#include "../app/media_folders.h"
#include "../app/paths.h"
#include "../app/switch2_layout.h"
#include "../ps5/log.h"

#include <rapidjson/document.h>
#include <sys/stat.h>

#include <algorithm>
#include <chrono>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <thread>

namespace fs = std::filesystem;

namespace ps5eden
{
	namespace
	{
		std::atomic<bool> s_scanning{false};
		std::mutex s_mutex;
		std::vector<ps5emu::Game> s_games; // under s_mutex
		std::vector<addons::File> s_addOns; // under s_mutex: the updates and DLC the last scan found
		std::atomic<uint32_t> s_coverArrivals{0};
		std::mutex s_covers; // one pass over the games' icons at a time

		// a standalone ProsperoEden's data, whose game files Eden takes while ours has no keys
		constexpr const char* kStandaloneData = "/data/prosperoeden";

		std::string Lower(std::string text)
		{
			for (char& c : text)
				c = (char)std::tolower((unsigned char)c);
			return text;
		}

		bool Exists(const std::string& path)
		{
			std::error_code ec;
			return fs::exists(path, ec);
		}

		// Eden's key for a game's cover and name (its storage_paths.h, HashPath): FNV-1a of the file's
		// path in roms/
		uint32_t HashPath(const std::string& path)
		{
			uint32_t hash = 2166136261u;
			for (const unsigned char byte : path)
				hash = (hash ^ byte) * 16777619u;
			return hash;
		}

		// The game's path as Eden keys it: in its roms/ ("Game.nsp", "Game/Game.nsp"), else the file's name
		std::string CoverKey(const fs::path& path)
		{
			const std::string roms = Files("roms") + "/", full = path.string();
			return full.compare(0, roms.size(), roms) == 0 ? full.substr(roms.size()) : path.filename().string();
		}

		std::string CoverFile(const fs::path& path, const char* extension)
		{
			char name[24];
			std::snprintf(name, sizeof(name), "/%08x.%s", HashPath(CoverKey(path)), extension);
			return CoversFolder() + name;
		}

		// A title ID in a dump's name (Switch IDs begin 01, Switch 2 IDs begin 04), else 0
		uint64_t TaggedId(const std::string& name)
		{
			for (size_t open = name.find('['); open != std::string::npos; open = name.find('[', open + 1))
			{
				if (open + 17 >= name.size() || name[open + 17] != ']')
					continue;
				if (std::all_of(name.begin() + open + 1, name.begin() + open + 17, [](char c) { return std::isxdigit((unsigned char)c) != 0; }))
					return std::strtoull(name.substr(open + 1, 16).c_str(), nullptr, 16);
			}
			return 0;
		}

		// A Switch 2 NUP and homebrew keep their icon and title in the clear; any other package needs the keys
		bool Clear(const fs::path& path)
		{
			return IsSwitch2PackageName(path.filename().string()) || IsHomebrewName(path.filename().string());
		}

		// An update or DLC rather than a game, by its name: its title ID (a game's ends in 000, its
		// update's in 800, a DLC's otherwise), or the tags dumps give them
		bool AddOn(const std::string& name)
		{
			if (const uint64_t id = TaggedId(name))
				return (id & 0xFFF) != 0;
			const std::string lower = Lower(name);
			for (const char* tag : {"[upd", "[dlc", "(upd", "(dlc", "[update", "(update"})
				if (lower.find(tag) != std::string::npos)
					return true;
			return false;
		}

		// A name from the file's: without its extension and the tags dumps carry ("Name [0100...][v0]",
		// "Name (USA)"), as Eden's library makes one
		std::string CleanTitle(const fs::path& path)
		{
			std::string title = path.stem().string();
			if (title.rfind("[Game] ", 0) == 0)
				title.erase(0, 7);
			if (const size_t tag = title.find_first_of("[("); tag != std::string::npos && tag > 0)
				title.erase(tag);
			while (!title.empty() && (title.back() == ' ' || title.back() == '_' || title.back() == '-'))
				title.pop_back();
			return title.empty() ? path.stem().string() : title;
		}

		// The game's own name, as Eden keeps it once it has read the game; empty when it has not
		std::string SavedTitle(const fs::path& path)
		{
			char text[513] = {};
			size_t size = 0;
			if (std::FILE* file = std::fopen(CoverFile(path, "name").c_str(), "rb"))
			{
				size = std::fread(text, 1, sizeof(text) - 1, file);
				std::fclose(file);
			}
			std::string title(text, size);
			// one line of readable text, as Eden shows it
			if (std::any_of(title.begin(), title.end(), [](char c) { return (unsigned char)c < 0x20; }))
				return {};
			while (!title.empty() && title.back() == ' ')
				title.pop_back();
			return title;
		}

		// What an earlier scan read of a file, so each is read once (until it changes): the lines of
		// cache/switch-files.txt, "<size> <time> <title ID> <kind> <version, - for none> <path>" (a game's or
		// an update's version as it shows it). switch-games.txt, from before versions were read, goes once
		// this is written.
		struct Known
		{
			uint64_t size = 0;
			int64_t time = 0;
			uint64_t titleId = 0;
			nx::Kind kind = nx::Kind::Unknown;
			std::string version;
		};

		std::string KnownFile()
		{
			return ps5paths::Cache() + "/switch-files.txt";
		}

		std::map<std::string, Known> LoadKnown()
		{
			std::map<std::string, Known> known;
			std::ifstream in(KnownFile());
			for (std::string line; std::getline(in, line);)
			{
				unsigned long long size = 0, id = 0;
				long long time = 0;
				int kind = 0, read = 0;
				char version[32] = {};
				if (std::sscanf(line.c_str(), "%llu %lld %llx %d %31s %n", &size, &time, &id, &kind, version, &read) == 5 && read > 0 &&
					(size_t)read < line.size() && kind > 0 && kind <= (int)nx::Kind::Dlc)
					known[line.substr(read)] = {size, time, id, (nx::Kind)kind, std::strcmp(version, "-") == 0 ? std::string() : version};
			}
			return known;
		}

		void SaveKnown(const std::map<std::string, Known>& known)
		{
			std::error_code ec;
			fs::create_directories(ps5paths::Cache(), ec);
			const std::string staged = KnownFile() + ".new";
			{
				std::ofstream out(staged, std::ios::trunc);
				for (const auto& [path, file] : known)
					out << file.size << ' ' << file.time << ' ' << fmt::format("{:016x}", file.titleId) << ' ' << (int)file.kind << ' '
						<< (file.version.empty() ? std::string("-") : file.version) << ' ' << path << '\n';
				if (!out)
					return;
			}
			std::rename(staged.c_str(), KnownFile().c_str());
			std::remove((ps5paths::Cache() + "/switch-games.txt").c_str()); // the one from before versions were read
		}

		bool Stamp(const fs::path& path, uint64_t& size, int64_t& time)
		{
			struct stat info{};
			if (stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode))
				return false;
			size = (uint64_t)info.st_size;
#ifdef _WIN32
			time = (int64_t)info.st_mtime * 1000000000;
#else
			time = (int64_t)info.st_mtim.tv_sec * 1000000000 + info.st_mtim.tv_nsec;
#endif
			return true;
		}

		// The game's own name where Eden keeps it (covers/<key>.name), unless it has one there already
		void KeepName(const fs::path& path, const std::string& name)
		{
			if (name.empty() || !SavedTitle(path).empty())
				return;
			std::error_code ec;
			fs::create_directories(CoversFolder(), ec);
			const std::string file = CoverFile(path, "name"), staged = file + ".new";
			{
				std::ofstream out(staged, std::ios::binary | std::ios::trunc);
				out << name;
				if (!out)
					return;
			}
			std::rename(staged.c_str(), file.c_str());
		}

		// And in each language its files have it in, a line each (<key>.names), as ps5lang::SwitchLanguage numbers
		// them; the file is there, if empty, once the game has been read
		void KeepNames(const fs::path& path, const std::vector<std::string>& names)
		{
			std::error_code ec;
			fs::create_directories(CoversFolder(), ec);
			const std::string file = CoverFile(path, "names"), staged = file + ".new";
			{
				std::ofstream out(staged, std::ios::binary | std::ios::trunc);
				for (const std::string& name : names)
					out << (std::any_of(name.begin(), name.end(), [](char c) { return (unsigned char)c < 0x20; }) ? std::string() : name) << '\n';
				if (!out)
					return;
			}
			std::rename(staged.c_str(), file.c_str());
		}

		// The one in the menus' language, else in the same language as another country has it (Canada's French,
		// France's); empty when the game has neither, or has not been read
		std::string SavedLocalName(const fs::path& path)
		{
			std::vector<std::string> names;
			std::ifstream in(CoverFile(path, "names"));
			for (std::string line; names.size() < 16 && std::getline(in, line);)
				names.push_back(line);
			names.resize(16);
			const int wanted = ps5lang::SwitchLanguage();
			if (!names[(size_t)wanted].empty())
				return names[(size_t)wanted];
			for (const auto& [one, other] : {std::pair{0, 1}, {3, 9}, {5, 6}, {10, 15}, {13, 14}})
				if (wanted == one || wanted == other)
					return names[(size_t)(wanted == one ? other : one)];
			return {};
		}

		void Add(const fs::path& path, std::vector<ps5emu::Game>& games, uint64_t readId = 0)
		{
			ps5emu::Game game;
			const uint64_t tagged = TaggedId(path.filename().string());
			// the same game keeps one ID wherever it is listed: its settings, recent games and cover. Its
			// own, read from the file with the keys, else the one in its name, else one made from its path
			game.titleId = readId ? readId : tagged ? tagged : kIdTag | HashPath(CoverKey(path));
			const std::string saved = SavedTitle(path);
			game.name = !saved.empty() ? saved : CleanTitle(path);
			if (std::string local = SavedLocalName(path); local != game.name)
				game.shown = std::move(local);
			// a game folder's ExeFS (a Switch 2 title): its program's ID, and the folder's name
			exefs::Npdm npdm;
			if (IsExeFsMain(path.string()))
			{
				if (exefs::Read(path, npdm) && npdm.titleId)
					game.titleId = npdm.titleId;
				if (saved.empty())
					game.name = path.parent_path().parent_path().filename().string();
			}
			game.path = path;
			std::string extension = path.extension().string();
			for (char& c : extension)
				c = (char)std::toupper((unsigned char)c);
			game.format = extension.size() > 1 ? extension.substr(1) : extension;
			if (IsExeFsMain(path.string()))
				game.format = npdm.switch2 ? "Switch 2" : "ExeFS";
			else if (IsSwitch2PackageName(path.filename().string()))
				game.format = "Switch 2";
			// a Switch 2 title dumped as an NSP or XCI, by its own ID or the one in its name: the Switch 2 side's,
			// whose program plays it, where Eden's cannot
			else if (IsSwitch2Title(game.titleId))
				game.format = "Switch 2";
			// homebrew says nothing of its console: the one whose folder it is in
			else if (!ps5lang::kOnPs5 && IsHomebrewName(path.filename().string()) && path.string().starts_with(ps5paths::Switch2Games() + "/"))
				game.format = "Switch 2";
			games.push_back(std::move(game));
		}

		// The Switch files in a folder: its .nsp and .xci files, and those in its folders (one level
		// down, as Eden's library looks: a folder per game, with its update and DLC beside it), and the
		// main of each folder that holds its game as an ExeFS and a RomFS (a Switch 2 title)
		void Collect(const std::string& folder, std::vector<fs::path>& files)
		{
			std::error_code ec;
			for (const auto& entry : fs::directory_iterator(folder, ec))
			{
				const std::string name = entry.path().filename().string();
				// (nor a front end's covers, manuals or videos: app/media_folders.h)
				if (name.empty() || name[0] == '.' || ps5files::MediaFolder(name))
					continue;
				if (entry.is_directory(ec))
				{
					if (fs::path main = exefs::MainIn(entry.path()); !main.empty())
					{
						files.push_back(std::move(main));
						continue;
					}
					std::error_code inner;
					for (const auto& file : fs::directory_iterator(entry.path(), inner))
						if (file.is_regular_file(inner) && IsSwitchFile(file.path().filename().string()))
							files.push_back(file.path());
				}
				else if (entry.is_regular_file(ec) && IsSwitchFile(name))
					files.push_back(entry.path());
			}
		}

		// The Switch files in a folder and the folders in it, at any depth: Eden's updates/ and dlc/, which it
		// reads so (patches/eden 0016)
		void CollectAll(const std::string& folder, std::vector<fs::path>& files)
		{
			std::error_code ec;
			const auto options = fs::directory_options::skip_permission_denied;
			for (auto it = fs::recursive_directory_iterator(folder, options, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
			{
				const std::string name = it->path().filename().string();
				std::error_code type; // its own: the walk's ends it
				if (!name.empty() && name[0] == '.')
				{
					if (it->is_directory(type))
						it.disable_recursion_pending();
					continue;
				}
				if (it.depth() > 8)
					it.disable_recursion_pending();
				if (it->is_regular_file(type) && IsSwitchFile(name))
					files.push_back(it->path());
			}
		}

		// The games in a folder, by their names alone (a game named like an update is taken for one)
		void Scan(const std::string& folder, std::vector<ps5emu::Game>& games)
		{
			std::vector<fs::path> files;
			Collect(folder, files);
			for (const fs::path& file : files)
				if (!AddOn(file.filename().string()))
					Add(file, games);
		}

		// The games in a folder as their files say with the keys: an update or DLC left out whatever its
		// name, a game listed whatever its name, its own title ID (the same game in an NSP and an XCI listed
		// once) and name. Without keys, or for a file they do not open, its name says. covers: the games
		// whose icons are to be read after (no cover yet). The updates and DLC there and in Eden's updates/
		// and dlc/ go with their games (addons.h): the update's version and how many DLC, on its page.
		void ScanWithKeys(const std::vector<std::string>& folders, std::vector<ps5emu::Game>& games, std::vector<fs::path>& covers,
			std::vector<addons::File>& found, bool switch2Side)
		{
			std::vector<fs::path> files;
			for (const std::string& folder : folders)
				Collect(folder, files);
			const size_t inFolder = files.size();
			{
				std::set<std::string> seen;
				for (const fs::path& path : files)
					seen.insert(path.lexically_normal().string());
				std::vector<fs::path> more;
				for (const char* sub : {"/updates", "/dlc"})
					CollectAll(Files(sub + 1, switch2Side), more);
				for (fs::path& path : more)
					if (seen.insert(path.lexically_normal().string()).second)
						files.push_back(std::move(path));
			}
			found.clear();
			nx::Keys keys;
			const bool keyed = nx::LoadKeys(Files("keys", switch2Side), keys);
			std::map<std::string, Known> known = LoadKnown();
			size_t read = 0, failed = 0, addOns = 0;
			for (size_t i = 0; i < files.size(); i++)
			{
				const fs::path& path = files[i];
				// a game folder's ExeFS: already decrypted, no package to read (its ID from main.npdm)
				if (IsExeFsMain(path.string()))
				{
					if (i < inFolder)
						Add(path, games);
					continue;
				}
				Known file;
				const bool stamped = Stamp(path, file.size, file.time);
				const auto earlier = known.find(path.string());
				const bool same = stamped && earlier != known.end() && earlier->second.size == file.size && earlier->second.time == file.time;
				// one read before its names in every language were kept is read once more
				if (same && (!keyed || earlier->second.kind != nx::Kind::Game || Exists(CoverFile(path, "names"))))
					file = earlier->second;
				else if (keyed && stamped && !Clear(path))
				{
					nx::Info info;
					std::string why;
					if (nx::Read(path.string(), keys, false, info, why))
					{
						file.titleId = info.titleId;
						file.kind = info.kind;
						file.version = info.version;
						known[path.string()] = file;
						if (info.kind == nx::Kind::Game)
						{
							KeepName(path, info.name);
							KeepNames(path, info.names);
						}
						read++;
					}
					else
					{
						failed++;
						if (same)
							file = earlier->second;
					}
					if (!why.empty())
						ps5log::Line("[switch] {}: {}", path.filename().string(), why);
				}
				const bool addOn = file.kind != nx::Kind::Unknown ? file.kind != nx::Kind::Game : AddOn(path.filename().string());
				if (addOn)
				{
					addOns++;
					// whose: as read with the keys, else as its name says. Where, when it is in the games
					// folder: Eden finds those in its own updates/ and dlc/ by itself, but not one in a
					// folder other than its game's (Games/ and Updates/ side by side, #106)
					const std::string where = i < inFolder ? path.string() : std::string();
					if (file.kind == nx::Kind::Update || file.kind == nx::Kind::Dlc)
						found.push_back({file.titleId, file.kind == nx::Kind::Update, file.version, where});
					else if (const uint64_t tagged = TaggedId(path.filename().string()); addons::IsUpdateId(tagged) || addons::IsDlcId(tagged))
						found.push_back({tagged, addons::IsUpdateId(tagged), {}, where});
					continue;
				}
				// a game in Eden's updates/ or dlc/ is not one of the side's
				if (i >= inFolder)
					continue;
				Add(path, games, file.kind == nx::Kind::Game ? file.titleId : 0);
				// a game's icon as its cover: with the keys, or a Switch 2 NUP's own, which needs none
				if ((keyed || Clear(path)) && CoverPath(games.back()).empty())
					covers.push_back(path);
			}
			if (read)
				SaveKnown(known);
			addons::Pair(games, found, IsMadeId);
			const size_t paired = (size_t)std::count_if(games.begin(), games.end(), [](const ps5emu::Game& game) { return game.hasUpdate || game.dlcCount; });
			ps5log::Line("[switch] {} files ({} in Eden's updates/ and dlc/): {} read with the keys now{}, {} updates and DLC left out of the list, "
						 "{} games with theirs{}",
				files.size(), files.size() - inFolder, read, failed ? fmt::format(", {} that could not be", failed) : std::string(), addOns, paired,
				keyed ? "" : " (no keys: by their names)");
		}

		// The icons of the games that have no cover yet, from their files, as covers Eden keeps
		void ReadCovers(const std::vector<fs::path>& paths)
		{
			std::unique_lock lock(s_covers, std::try_to_lock);
			if (!lock.owns_lock() || paths.empty())
				return;
			nx::Keys keys;
			const bool keyed = nx::LoadKeys(Files("keys"), keys);
			std::error_code ec;
			fs::create_directories(CoversFolder(), ec);
			size_t made = 0;
			for (const fs::path& path : paths)
			{
				nx::Info info;
				std::string why;
				const std::string cover = CoverFile(path, "tga");
				if (Exists(cover))
					continue;
				if (IsHomebrewName(path.filename().string()) ? !nx::ReadNro(path.string(), info.name, info.icon) :
					Clear(path)								 ? !nx::ReadNup(path.string(), info.name, info.icon) :
															   (!keyed || !nx::Read(path.string(), keys, true, info, why)))
					continue;
				if (info.icon.empty() || !nx::WriteIconTga(info.icon, cover))
					continue;
				KeepName(path, info.name);
				if (!info.names.empty())
					KeepNames(path, info.names);
				made++;
				s_coverArrivals++;
			}
			ps5log::Line("[switch] {} covers read from {} games' files", made, paths.size());
		}
	}

	std::string DataFolder()
	{
		return ps5paths::Eden();
	}

	std::string CoversFolder()
	{
		return ecam_layout::EdenCovers(ps5paths::Folders(), DataFolder());
	}

	std::string LogsFolder()
	{
		return ecam_layout::EdenLogs(ps5paths::Folders(), DataFolder());
	}

	std::string DefaultGamesFolder(bool switch2Side)
	{
#ifdef PLAYTENDEUX_DESKTOP
		return switch2Side ? ps5paths::Switch2Games() : ps5paths::SwitchGames();
#else
		return switch2Side ? Switch2FilesFolder() + "/roms" : ps5paths::SwitchGames();
#endif
	}

	std::string Switch2FilesFolder()
	{
		return ps5eglantine::DataFolder();
	}

	namespace
	{
		// The game files folder chosen in Eden's settings, or a standalone ProsperoEden's when only that has keys;
		// empty for Eden's own
		std::string Chosen()
		{
			// prosperoeden.json's game_files, which its Settings > Game files saves (one for every profile); saved
			// before the one folder's move, where it went
			if (std::FILE* file = std::fopen((DataFolder() + "/config/prosperoeden.json").c_str(), "rb"))
			{
				std::string text;
				char buffer[4096];
				for (size_t got; (got = std::fread(buffer, 1, sizeof(buffer), file)) > 0;)
					text.append(buffer, got);
				std::fclose(file);
				rapidjson::Document json;
				if (!json.Parse(text.c_str()).HasParseError() && json.IsObject() && json.HasMember("game_files") && json["game_files"].IsString())
				{
					const std::string saved = ps5paths::Followed(json["game_files"].GetString());
					if (saved.size() > 1 && ecam_layout::Full(saved) && saved.back() != '/')
						return saved == std::string(ps5paths::kDefaultRoot) + "/eden" || saved == DataFolder() ? std::string() : saved;
				}
			}
			const std::string keys = "/keys/prod.keys";
			if (!Exists((ps5paths::OneFolder() ? ecam_layout::SwitchFiles(ps5paths::Folders(), "keys") : DataFolder() + "/keys") + "/prod.keys") &&
				Exists(kStandaloneData + keys))
				return kStandaloneData;
			return {};
		}
	}

	std::string Files(const std::string& child, bool switch2Side)
	{
#ifdef PLAYTENDEUX_DESKTOP
		if (switch2Side)
		{
			const std::string part = ecam_layout::Switch2Files(ps5paths::Folders(), child);
			return part.empty() ? ps5eglantine::OwnFolder() + "/" + child : part;
		}
#else
		if (switch2Side)
			return Switch2FilesFolder() + "/" + child;
#endif
		const std::string chosen = Chosen();
		if (!chosen.empty() || !ps5paths::OneFolder())
			return (chosen.empty() ? DataFolder() : chosen) + "/" + child;
		const std::string part = ecam_layout::SwitchFiles(ps5paths::Folders(), child);
		return part.empty() ? DataFolder() + "/" + child : part;
	}

	std::string GameFilesFolder()
	{
		if (const std::string chosen = Chosen(); !chosen.empty())
			return chosen;
		return ps5paths::OneFolder() ? ps5paths::Folders().Of("system/switch") : DataFolder();
	}

	std::string GameFilesFolder(bool switch2Side)
	{
		return switch2Side ? Switch2FilesFolder() : GameFilesFolder();
	}

	std::string ScanFolder(const std::string& folder, bool switch2Side)
	{
		return folder.empty() || folder == DefaultGamesFolder(switch2Side) ? Files("roms", switch2Side) : folder;
	}

	std::string ListedFrom(const std::string& game, const std::string& folder)
	{
		return addons::RootOf(game, ps5found::With("switch", ScanFolder(folder)));
	}

	std::string OwnFolder(const std::string& game, const std::string& folder)
	{
		return addons::OwnFolder(game, ps5found::With("switch", ScanFolder(folder)));
	}

	bool KeysFound()
	{
		return Exists(Files("keys/prod.keys"));
	}

	bool FirmwareFound()
	{
		std::error_code ec;
		const fs::path firmware = Files("firmware");
		return fs::is_directory(firmware, ec) && !fs::is_empty(firmware, ec) && !ec;
	}

	std::string LosslessFile()
	{
		return DataFolder() + "/user/lossless/Lossless.dll";
	}

	bool LosslessFound()
	{
		return Exists(LosslessFile());
	}

	bool Available()
	{
#ifdef PLAYTENDEUX_DESKTOP
		return HasCore(); // a library the app loads (pc/src/eden.cpp)
#else
		return Exists(ps5paths::AppDir() + "/eden/eboot.bin");
#endif
	}

	bool IsExeFsMain(const std::string& path)
	{
		return exefs::IsMain(path);
	}

	bool IsSwitchFile(const std::string& name)
	{
		return IsSwitchPackageName(name) || (!ps5lang::kOnPs5 && IsHomebrewName(name));
	}

	void StartScan(const std::string& folder, bool switch2Side)
	{
		if (s_scanning.exchange(true))
			return;
#ifdef PLAYTENDEUX_SWITCH2
		// the console's own games: both sides' at once (ListGames takes each its own), their icons as covers
		std::thread([] {
			const auto started = std::chrono::steady_clock::now();
			std::vector<ps5emu::Game> games;
			std::error_code ec;
			fs::create_directories(CoversFolder(), ec);
			for (InstalledGame& installed : InstalledGames())
			{
				const std::string cover = CoverFile(installed.game.path, "tga");
				if (!installed.icon.empty() && !Exists(cover) && nx::WriteIconTga(installed.icon, cover))
					s_coverArrivals++;
				installed.game.gameId = ps5gameinfo::FindByTitle(ps5boxart::System::Switch, installed.game.name);
				games.push_back(std::move(installed.game));
			}
			std::sort(games.begin(), games.end(), [](const ps5emu::Game& a, const ps5emu::Game& b) { return Lower(a.name) < Lower(b.name); });
			ps5log::Line("[switch] {} games installed on the console ({} ms)", games.size(),
				(long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
			{
				std::lock_guard lock(s_mutex);
				s_games = std::move(games);
				s_addOns.clear();
			}
			s_scanning = false;
		}).detach();
		return;
#endif
		// Eden's folders from the first start, so there is somewhere to put keys, firmware and games
		std::error_code ec;
		for (const char* sub : {"keys", "firmware", "roms", "updates", "dlc"})
			fs::create_directories(Files(sub, switch2Side), ec);
		const std::string scanned = ScanFolder(folder, switch2Side);
		// the side's folder, then those Playtendeux found its games in (app/found_folders.h)
		std::vector<std::string> folders;
		for (const std::string& each : ps5found::With(switch2Side ? "switch2" : "switch", scanned))
			if (each == scanned || fs::is_directory(each, ec))
				folders.push_back(each);
		std::thread([scanned, folders, switch2Side] {
			const auto started = std::chrono::steady_clock::now();
			std::vector<ps5emu::Game> games;
			std::vector<fs::path> covers;
			std::vector<addons::File> addOns;
			ScanWithKeys(folders, games, covers, addOns, switch2Side);
			// the same game twice (an NSP and an XCI, a copy in a folder): listed once
			std::set<uint64_t> listed;
			std::erase_if(games, [&](const ps5emu::Game& game) { return !listed.insert(game.titleId).second; });
			std::sort(games.begin(), games.end(), [](const ps5emu::Game& a, const ps5emu::Game& b) { return Lower(a.name) < Lower(b.name); });
			// Switch 2 titles among the Switch's files: the Switch 2 side's, from its own folders (ListGames)
			if (const auto others = std::count_if(games.begin(), games.end(), [](const ps5emu::Game& game) { return IsSwitch2Format(game.format); });
				others && !switch2Side)
				ps5log::Line("[switch] {} Switch 2 games in {}: the Switch 2 side lists them from its own folder", others, scanned);
			// GameTDB's ID for each, for its box art and About page: the game it has by this one's name,
			// else by its file's
			size_t found = 0;
			for (ps5emu::Game& game : games)
			{
				game.gameId = ps5gameinfo::FindByTitle(ps5boxart::System::Switch, game.name);
				if (game.gameId.empty())
					game.gameId = ps5gameinfo::FindByTitle(ps5boxart::System::Switch, CleanTitle(game.path));
				found += !game.gameId.empty();
			}
			ps5log::Line("[switch] {} Switch games in {}, {} of them GameTDB's ({} ms)", games.size(), scanned, found, (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
			{
				std::lock_guard lock(s_mutex);
				s_games = std::move(games);
				s_addOns = std::move(addOns);
			}
			s_scanning = false;
			// then their pictures, which the launcher shows as each arrives (CoverArrivals)
			ReadCovers(covers);
		}).detach();
	}

	bool Scanning()
	{
		return s_scanning;
	}

	std::vector<ps5emu::Game> ListGames(bool switch2Only)
	{
		std::lock_guard lock(s_mutex);
		std::vector<ps5emu::Game> games;
		for (const auto& game : s_games)
			if (BelongsToSwitchSide(game.format, switch2Only))
				games.push_back(game);
		return games;
	}

	std::vector<std::string> AddOnFiles(const ps5emu::Game& game, size_t maxLength)
	{
		if (IsMadeId(game.titleId))
			return {};
		std::lock_guard lock(s_mutex);
		return addons::FilesOf(game.titleId, s_addOns, maxLength);
	}

	std::vector<ps5archive::Shared> SharedFiles(const ps5emu::Game& game, const std::string& folder, bool switch2Side)
	{
		std::vector<ps5archive::Shared> files;
		const std::string path = game.path.string();
		if (addons::OnShare(path))
			files.push_back({path, IsExeFsMain(path) ? game.path.parent_path().parent_path().string() : std::string(), false});
		if (switch2Side)
			return files;
		// what Eden reads in a game's own folder, there or not: only the copying asks the share
		if (const std::string own = addons::OnShare(path) ? OwnFolder(path, folder) : std::string(); !own.empty())
			for (const char* beside : {"mods", "cheats", "reshade"})
				files.push_back({own + "/" + beside, {}, true, beside});
		if (IsMadeId(game.titleId))
			return files;
		std::vector<addons::File> found;
		{
			std::lock_guard lock(s_mutex);
			found = s_addOns;
		}
		// a share's folder not looked through this session (Settings > Game files): as the last look read it
		if (found.empty() && addons::OnShare(folder))
			for (const auto& [file, known] : LoadKnown())
				if (file.rfind(folder + "/", 0) == 0 && (known.kind == nx::Kind::Update || known.kind == nx::Kind::Dlc))
					found.push_back({known.titleId, known.kind == nx::Kind::Update, known.version, file});
		for (std::string& file : addons::SharedOf(game.titleId, found))
			files.push_back({std::move(file), {}, true});
		return files;
	}

	int CountGames(const std::string& folder, bool switch2Only)
	{
		std::error_code ec;
		const std::string scanned = ScanFolder(folder, switch2Only);
		if (!fs::is_directory(scanned, ec))
			return -1;
		std::vector<ps5emu::Game> games;
		Scan(scanned, games);
		return (int)std::count_if(games.begin(), games.end(), [switch2Only](const ps5emu::Game& game) {
			return BelongsToSwitchSide(game.format, switch2Only);
		});
	}

	std::string CoverPath(const ps5emu::Game& game)
	{
		const std::string cover = CoverFile(game.path, "tga");
		return Exists(cover) ? cover : std::string();
	}

	uint32_t CoverArrivals()
	{
		return s_coverArrivals;
	}

	std::string BoxArt(const ps5emu::Game& game)
	{
		const fs::path& path = game.path;
		// a game folder's ExeFS: cover.png in the folder, or a picture named as the folder beside it
		if (IsExeFsMain(path.string()))
		{
			const fs::path folder = path.parent_path().parent_path();
			for (const char* extension : {".png", ".jpg", ".jpeg"})
				for (const fs::path& picture : {folder / (std::string("cover") + extension), fs::path(folder.string() + extension)})
					if (Exists(picture.string()))
						return picture.string();
			return {};
		}
		for (const char* extension : {".png", ".jpg", ".jpeg"})
		{
			fs::path beside = path;
			beside.replace_extension(extension);
			if (Exists(beside.string()))
				return beside.string();
		}
		return {};
	}
}
