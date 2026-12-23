// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: libretro's thumbnails (box art, screenshots and title screens by a game's No-Intro name), where
// box art (boxart.cpp) and Orbit's screenshots (shots.cpp) fetch them. libretro's server copies them from
// GitHub, a repository a console (libretro-thumbnails); in December 2026 it answered every picture with a 404
// and listed no folder. What the server has not, GitHub's copy is asked for: the picture from its raw files,
// a folder's names from its API (60 asks an hour without an account: two a console, kept for weeks).

#pragma once

#include <rapidjson/document.h>

#include <string>
#include <string_view>
#include <vector>

namespace ps5thumbnails
{
	inline constexpr const char* kServer = "thumbnails.libretro.com";
	inline constexpr const char* kRaw = "raw.githubusercontent.com";
	inline constexpr const char* kApi = "api.github.com";

	// a console's folder's repository: "Nintendo - Game Boy" is Nintendo_-_Game_Boy
	inline std::string Repository(std::string folder)
	{
		for (char& c : folder)
			if (c == ' ')
				c = '_';
		return folder;
	}

	// a picture in GitHub's copy: kind the folder it is in (Named_Boxarts, Named_Snaps, Named_Titles), file its
	// name escaped, without .png
	inline std::string RawUrl(const std::string& folder, std::string_view kind, const std::string& file)
	{
		return "https://" + std::string(kRaw) + "/libretro-thumbnails/" + Repository(folder) + "/master/" + std::string(kind) + "/" + file + ".png";
	}

	// the repository's top folder, whose entries give each kind's folder (one kind's names alone: the NES's
	// whole repository is 14 MB of names, its box art's 2)
	inline std::string TopUrl(const std::string& folder)
	{
		return "https://" + std::string(kApi) + "/repos/libretro-thumbnails/" + Repository(folder) + "/git/trees/master";
	}

	// from the top folder's answer, where the kind's folder's names are; empty when it has none
	inline std::string KindUrl(const std::string& folder, const std::string& top, std::string_view kind)
	{
		rapidjson::Document json;
		json.Parse(top.c_str(), top.size());
		if (json.HasParseError() || !json.IsObject() || !json.HasMember("tree") || !json["tree"].IsArray())
			return {};
		for (const auto& entry : json["tree"].GetArray())
			if (entry.IsObject() && entry.HasMember("path") && entry["path"].IsString() && entry.HasMember("sha") && entry["sha"].IsString() &&
				kind == entry["path"].GetString())
				return "https://" + std::string(kApi) + "/repos/libretro-thumbnails/" + Repository(folder) + "/git/trees/" + entry["sha"].GetString();
		return {};
	}

	// the pictures' names in a kind's folder's answer, without .png (as the server's lists have them, unescaped)
	inline std::vector<std::string> Names(const std::string& list)
	{
		std::vector<std::string> names;
		rapidjson::Document json;
		json.Parse(list.c_str(), list.size());
		if (json.HasParseError() || !json.IsObject() || !json.HasMember("tree") || !json["tree"].IsArray())
			return names;
		for (const auto& entry : json["tree"].GetArray())
			if (entry.IsObject() && entry.HasMember("path") && entry["path"].IsString())
			{
				const std::string_view path(entry["path"].GetString(), entry["path"].GetStringLength());
				if (path.size() > 4 && path.ends_with(".png"))
					names.emplace_back(path.substr(0, path.size() - 4));
			}
		return names;
	}
}
