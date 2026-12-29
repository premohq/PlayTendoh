// SPDX-License-Identifier: GPL-3.0-or-later
// PS5-ECAM: which games crashed the last times they were played, so the launcher can offer to start one
// once with nothing extra: no mods, graphic packs or cheats, and its side's settings as they are at
// first (ps5settings::Plain). Kept in a text file in the data folder, whether or not the player sends reports:
//
//   open 0 wiiu:00050000101c9400      the game started last, until it is known how it ended (1: a safe start)
//   2 wiiu:00050000101c9400           how many times in a row it crashed
//
// A crash is one the last session's log has (main_ps5.cpp's LastCrash). A game left by its menu, or closed from
// the PS5's, was not one, and its count starts over.

#pragma once

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>

namespace ps5safestart
{
	inline constexpr int kOfferAfter = 2; // crashes in a row before a safe start is offered

	struct Kept
	{
		std::string open;  // ps5settings::GameKey's, empty: none
		bool safe = false; // it was started so
		std::map<std::string, int> crashes;
	};

	inline Kept Read(const std::string& path)
	{
		Kept kept;
		std::ifstream file(path);
		for (std::string first, key; file >> first;)
			if (first == "open")
			{
				int safe = 0;
				if (file >> safe >> key)
					kept.open = key, kept.safe = safe != 0;
			}
			else if (file >> key)
			{
				const int count = std::atoi(first.c_str());
				if (count > 0)
					kept.crashes[key] = std::min(count, 99);
			}
		return kept;
	}

	// Written beside, then moved into place: whole or not there. A file with nothing to say is removed
	inline void Write(const std::string& path, const Kept& kept)
	{
		std::error_code ec;
		if (kept.open.empty() && kept.crashes.empty())
		{
			std::filesystem::remove(path, ec);
			return;
		}
		const std::string beside = path + ".part";
		{
			std::ofstream file(beside, std::ios::trunc);
			if (!kept.open.empty())
				file << "open " << (kept.safe ? 1 : 0) << ' ' << kept.open << '\n';
			for (const auto& [key, count] : kept.crashes)
				file << count << ' ' << key << '\n';
			if (!file.flush())
				return;
		}
		std::filesystem::rename(beside, path, ec);
	}

	// A game starts (key: ps5settings::GameKey's)
	inline void Begin(const std::string& path, const std::string& key, bool safe)
	{
		Kept kept = Read(path);
		kept.open = key;
		kept.safe = safe;
		Write(path, kept);
	}

	// How the game started last ended, once it is known: by its menu (crashed false), or as the app starts again
	// with what the last session's log says. After a safe start that went well one more crash is enough for the
	// next offer: what the player added is most likely why. Returns how many times in a row it has crashed.
	inline int Ended(const std::string& path, bool crashed)
	{
		Kept kept = Read(path);
		if (kept.open.empty())
			return 0;
		int& count = kept.crashes[kept.open];
		count = crashed ? count + 1 : kept.safe ? kOfferAfter - 1 : 0;
		const int now = count;
		if (now == 0)
			kept.crashes.erase(kept.open);
		kept.open.clear();
		kept.safe = false;
		Write(path, kept);
		return now;
	}

	// Whether a safe start is to be offered for this game
	inline bool Offered(const std::string& path, const std::string& key)
	{
		const Kept kept = Read(path);
		const auto found = kept.crashes.find(key);
		return found != kept.crashes.end() && found->second >= kOfferAfter;
	}
}
