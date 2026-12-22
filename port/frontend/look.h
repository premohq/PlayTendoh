// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: how the app looks, from its settings: the launcher's theme, and what the in-game menus take from it
// (its colours, how round its corners are, the design they are drawn in: app/menu_design.h, and what Settings >
// Accessibility asks: app/menu_access.h), and Christmas mode (app/festive.h). The launcher sets it as it opens and as
// its rows change; the app as it starts, for the games that open without the launcher (one from the home screen, or
// EmulationStation's), and as a game starts.

#pragma once

#include "settings.h"

#include "../app/festive.h"
#include "../app/menu_access.h"
#include "../app/menu_design.h"
#include "../app/paths.h"
#include "../ui/theme.h"

namespace ps5launcher
{
	inline ui::Theme ApplyLook(const ps5settings::Ui& chosen)
	{
		const std::string folder = ps5paths::Launcher() + "/themes";
		ui::Theme theme = ui::FindTheme(chosen.theme, folder);
		// Orbit's ground is the game's picture under a dark shade: a light theme's ink would not read on it
		if (chosen.layout == 1 && theme.light)
			theme = ui::FindTheme("midnight", folder);
		ui::ApplyTheme(theme);
		ps5menu::s_design = ps5menu::DesignOf(chosen.gameMenu, chosen.layout);
		ps5menu::s_corners = ui::CornerScale();
		ps5menu::CurrentAccess() = {chosen.largerText, chosen.highContrast, chosen.reduceMotion};
		ps5festive::Set(chosen.festive, chosen.reduceMotion);
		return theme;
	}
}
