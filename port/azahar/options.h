// SPDX-License-Identifier: GPL-3.0-or-later
// PS5-ECAM: Settings > Emulator's options on the 3DS side (port/frontend/shell/emulator_options.cpp) in
// Azahar's settings, as a game starts (options.cpp)
#pragma once

#include <map>
#include <string>

namespace ps5azahar
{
	// Each option to its value in options (ps5settings::N3ds::coreOptions), or to Azahar's own where it has
	// none, so a value one game started with is never kept for the next. Those it does not know are left out
	void ApplyOptions(const std::map<std::string, std::string>& options);
}
