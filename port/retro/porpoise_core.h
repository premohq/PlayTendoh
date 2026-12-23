// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: GameCube and Wii games in the app's own process. Porpoise X built as a core file (its
// tools/build-core.sh) stands beside its program in retro/porpoise; it is loaded for a game and unloaded
// after it (ps5/core_play.h), so the library comes back without the app starting over. Where this copy
// has no such file, or one of another version, its program starts as it always has (launch.h).
#pragma once

#include "../ps5/core_play.h"

#include <string>

namespace ps5porpoise
{
	// Whether the side's games play by the core file in this copy
	bool HasCore(int side);
	// A game, or Porpoise's own menus with no game. Returns when the player is back from it, or with why it
	// did not start.
	ps5cores::Played PlayInApp(int side, const std::string& rom, const ps5cores::Host& host, std::string& error);
}
