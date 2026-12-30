// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: Switch 2 games on Lichii, a library in lichii/ with the same front end as Eden's (eden.cpp)
#pragma once

#include "../../port/ps5/core_play.h"

#include <string>
#include <vector>

namespace ps5emu
{
	struct Game;
}
namespace ps5settings
{
	struct Launcher;
}

namespace ps5eglantine
{
	bool HasCore();
	ps5cores::Played PlayInApp(const ps5emu::Game& game, const ps5settings::Launcher& forGame, const std::vector<std::string>& copies, std::string& error);
}
