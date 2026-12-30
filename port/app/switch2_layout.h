// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: the Switch 2's files as parts of the one folder, as SwitchFiles is the Switch's (system_layout.h,
// which stays as Eden's own copy of it on the PS5 is). The PS5's Lichii keeps its own in a folder of its own.
#pragma once

#include "system_layout.h"

namespace ecam_layout
{
	inline std::string Switch2Files(const Folders& folders, const std::string& child)
	{
		const size_t slash = child.find('/');
		const std::string first = child.substr(0, slash), rest = slash == std::string::npos ? std::string() : child.substr(slash);
		if (first == "keys" || first == "firmware")
			return folders.Of("system/switch2") + "/" + first + rest;
		if (first == "roms")
			return folders.Of("roms/switch2") + rest;
		if (first == "updates" || first == "dlc")
			return folders.Of("roms/switch2/" + first) + rest;
		if (first == "saves")
			return folders.Of("saves/switch2") + rest;
		if (first == "mods")
			return folders.Of("mods/switch2") + rest;
		if (first == "cheats")
			return folders.Of("mods/switch2/cheats") + rest;
		return {};
	}
}
