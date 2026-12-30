// SPDX-License-Identifier: GPL-3.0-or-later
// PlayTendeux for PC: the screens of the Switch's system a game opens, answered for the player (after ProsperoEden's
// headless/controller_applet.h and error_applet.h).
#pragma once

#include "pad.h"

#include "core/hle/service/am/frontend/applets.h"

#include <atomic>

namespace Core
{
	class System;
}

namespace pceden
{
	// The controller type chosen for the game: -1 automatic, else as ps5ingamenx::Settings::controller
	inline std::atomic<int> s_controller{-1};
	// The players' controllers before the game starts (its settings), and changed as it runs
	void StartControllers(const Pads& pads);
	void ChangeControllers(Core::System& system, const Pads& pads);
	// one who came or went, and how single Joy-Cons are held: a few times a second
	void FollowControllers(Core::System& system, Pads& pads);
	Service::AM::Frontend::FrontendAppletSet Applets(Core::System& system, const Pads& pads);
}
