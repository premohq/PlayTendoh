// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Switch package names accepted by the shared Switch and Switch 2 library scanner.
#pragma once

#include <cctype>
#include <cstdint>
#include <string>

namespace ps5eden
{
	inline bool IsSwitchPackageName(std::string name)
	{
		for (char& c : name)
			c = (char)std::tolower((unsigned char)c);
		return name.size() > 4 && (name.ends_with(".nsp") || name.ends_with(".xci") || name.ends_with(".nup"));
	}

	// Homebrew, which is no package: the PC app's library lists it
	inline bool IsHomebrewName(std::string name)
	{
		for (char& c : name)
			c = (char)std::tolower((unsigned char)c);
		return name.size() > 4 && name.ends_with(".nro");
	}

	// Keep the shared scanner's Switch and Switch 2 sides mutually exclusive.
	inline bool IsSwitch2Format(const std::string& format)
	{
		return format == "Switch 2";
	}

	inline bool BelongsToSwitchSide(const std::string& format, bool switch2Side)
	{
		return IsSwitch2Format(format) == switch2Side;
	}

	// A Switch 2 title's own ID: its first byte 04, as the Switch 2's installed games (switch2/installed.cpp) and the
	// eShop's list have it, where a Switch title's is 01 and one made from a file's path 5A (library.h's kIdTag)
	inline bool IsSwitch2Title(uint64_t titleId)
	{
		return (titleId >> 56) == 0x04;
	}

	inline bool IsSwitch2PackageName(std::string name)
	{
		for (char& c : name)
			c = (char)std::tolower((unsigned char)c);
		return name.size() > 4 && name.ends_with(".nup");
	}
}
