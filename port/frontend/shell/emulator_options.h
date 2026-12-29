// SPDX-License-Identifier: GPL-3.0-or-later
// Settings > Emulator on the sides with an emulator of their own (the 3DS's Azahar, the Wii U's Cemu, the
// DS's melonDS, the Switch's and the Switch 2's Eden): its settings that no other page has, shown as a
// libretro core's options are (Shell::CoreOptionRows), kept in ps5settings::N3ds::coreOptions (the Wii
// U's in Launcher::cemuOptions) where not the emulator's own value, and applied as a game starts
// (port/azahar/options.cpp and the others). A key is the emulator's own name for the setting, a value
// as it takes it; tools/settings-coverage.json lists each as the row core:<key>.
#pragma once

#include "../launcher.h"
#include "../../libretro/game.h"

#include <vector>

namespace ps5shell
{
	// The side's emulator's options, in the player's language; empty for a side without them
	std::vector<ps5libretro::CoreOption> EmulatorOptions(ps5launcher::System side);
	// Those a game can have of its own, on its own settings' Emulator page and kept in Launcher::gameCoreOptions:
	// its side's, or on the Wii U Cemu's game profile's; empty for a side without them
	std::vector<ps5libretro::CoreOption> GameOptions(ps5launcher::System side);
	// The emulator's name, as Settings > About credits it
	const char* EmulatorTitle(ps5launcher::System side);
}
