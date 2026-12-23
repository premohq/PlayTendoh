// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: what Settings > Accessibility asks of the in-game menus and the loading screen, as of the
// launcher: Larger text (every word one step larger, the launcher's 15 %), High contrast (solid panels, text at
// full strength, a thicker focus ring) and Reduce motion (the ring keeps still). Set with the launcher's look
// (frontend/look.h), and in Eden's program from its session file (port/eden/ingame.cpp); app/menu_canvas.h reads it.
#pragma once

namespace ps5menu
{
	struct Access
	{
		bool larger = false, contrast = false, still = false;
	};

	inline Access& CurrentAccess()
	{
		static Access access;
		return access;
	}

	// a text size as Larger text makes it (the launcher's Shell::Style)
	inline float Grown(float size)
	{
		return CurrentAccess().larger ? size * 1.15f : size;
	}
}
