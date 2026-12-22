// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: which design the in-game menus are drawn in (side_menu.h, menu_designs.h): the launcher's layout's,
// or the one picked in Settings > Launcher > In-game menu. In the app the launcher sets it as it does the theme
// (Shell::ApplyTheme); Eden's and Porpoise's programs have it from the session the launcher leaves them.

#pragma once

namespace ps5menu
{
	// The launcher's layouts, which each have a design (LauncherSettings' ui.layout)
	enum class Design
	{
		Classic,
		Orbit,
		Console,
	};
	inline Design s_design = Design::Classic;
	// How round the theme's corners are (ui::CornerScale; the design's own: 1)
	inline float s_corners = 1.0f;
	inline float Corners() { return s_corners; }

	// The design for the settings' two values: menu 0 as the launcher's layout, else 1 Classic, 2 Orbit, 3 Console
	inline Design DesignOf(int menu, int layout)
	{
		const int design = menu > 0 ? menu - 1 : layout;
		return design == 1 ? Design::Orbit : design == 2 ? Design::Console : Design::Classic;
	}

	// The consoles by what their own menu was like, for Console
	enum class Machine
	{
		WiiU,
		Switch,
		Switch2,
		N3ds,
		Nds,
		Slot, // none, or none over a game: the machine its cartridge is in
	};

	// What is drawn
	enum class Look
	{
		Classic,  // the sheet
		Orbit,	  // the dial
		Page,	  // the Wii U's: a page over the game, a dock under it
		Row,	  // the Switch's: the game's tile, a plain list, round buttons in a row
		Row2,	  // the Switch 2's: the same, rounder, its buttons in a bar
		Screens,  // the 3DS's: two screens, the top one wider
		Screens2, // the DS's: two alike
		Slot,	  // the cartridge in its machine
	};
	inline Look LookFor(Machine machine)
	{
		if (s_design != Design::Console)
			return s_design == Design::Orbit ? Look::Orbit : Look::Classic;
		switch (machine)
		{
		case Machine::WiiU: return Look::Page;
		case Machine::Switch: return Look::Row;
		case Machine::Switch2: return Look::Row2;
		case Machine::N3ds: return Look::Screens;
		case Machine::Nds: return Look::Screens2;
		default: return Look::Slot;
		}
	}
}
