// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux: a home screen tile's param.json without the download data the PS5 Forwarder Format asks for.
// psfwd_param_json (the format's src/psfwd.c) writes "downloadDataSize": 256, and the PS5 sets that much aside
// for every app it registers, so each tile took about 256 MB of the console's storage, though the tile
// program only starts Playtendeux and never writes download data. The key is optional, with 0 as its example
// (the PS5 dev wiki's param.json): 0 here, for a tile as it is made and for the ones made before
// (app/forwarders.cpp).
#pragma once

#include <cctype>
#include <string>

namespace ps5tiles
{
	// json with its "downloadDataSize" made 0; false, and json as it was, when it is 0 already or has none
	inline bool WithoutDownloadData(std::string& json)
	{
		static const std::string key = "\"downloadDataSize\"";
		const size_t at = json.find(key);
		if (at == std::string::npos)
			return false;
		size_t i = at + key.size();
		while (i < json.size() && std::isspace((unsigned char)json[i]))
			i++;
		if (i >= json.size() || json[i] != ':')
			return false;
		i++;
		while (i < json.size() && std::isspace((unsigned char)json[i]))
			i++;
		size_t end = i;
		while (end < json.size() && std::isdigit((unsigned char)json[end]))
			end++;
		if (end == i || json.find_first_not_of('0', i) >= end)
			return false; // not a number, or 0 already
		json.replace(i, end - i, "0");
		return true;
	}
}
