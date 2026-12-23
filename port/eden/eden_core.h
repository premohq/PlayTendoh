// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: Switch games in the app's own process. Eden built as a core file (patches/eden: headless/core_entry.cpp)
// stands beside its program in eden/; it is loaded for a game and unloaded after it (ps5/core_play.h), so
// the library comes back without the app starting over. Where this copy has no such file, or one of another
// version, its program starts as it always has (eden.h). What became of the game is in the same result file
// (TakeResult), which the app takes as soon as it is back.
#pragma once

#include "eden.h"
#include "../ps5/core_play.h"

namespace ps5eden
{
	// Whether Switch games play by the core file in this copy
	bool HasCore();
	// A game, with the side's settings and its own over them (copies: its update and DLC copied from a network
	// share). Returns when the player is back from it, or
	// with why it did not start.
	ps5cores::Played PlayInApp(const ps5emu::Game& game, const ps5settings::Launcher& forGame, const std::vector<std::string>& copies, const ps5cores::Host& host, std::string& error);
}
