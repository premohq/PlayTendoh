// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: the launcher's theme's colours, which the in-game menus are drawn with (menu_canvas.h's
// Themed), by tokens.json's names. In the app they are as the launcher's theme set them (ui/theme.h);
// Eden's program, which draws the Switch's menus, is not the app: the launcher leaves them in the
// session it writes it (ps5eden::WriteSession) and its menu sets them as it starts (ingame.h's Start).

#pragma once

#include "../ui/tokens.h"

#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

namespace ps5menu
{
	// A colour by its name (null: a name not among them), and their names
	inline uint32_t* ThemeColour(std::string_view name)
	{
		using namespace ui::tokens;
		const std::pair<std::string_view, uint32_t*> colours[] = {{"ink-0", &kInk0}, {"ink-1", &kInk1}, {"ink-2", &kInk2}, {"glass", &kGlass},
			{"glass-2", &kGlass2}, {"glass-edge", &kGlassEdge}, {"line", &kLine}, {"scrim", &kScrim}, {"text", &kText}, {"text-2", &kText2},
			{"text-3", &kText3}, {"nx", &kNx}, {"nx-ink", &kNxInk}, {"good", &kGood}, {"bad", &kBad}, {"focus", &kFocus}};
		for (const auto& [named, colour] : colours)
			if (named == name)
				return colour;
		return nullptr;
	}
	inline std::vector<std::string_view> ThemeColourNames()
	{
		return {"ink-0", "ink-1", "ink-2", "glass", "glass-2", "glass-edge", "line", "scrim", "text", "text-2", "text-3", "nx", "nx-ink", "good",
			"bad", "focus"};
	}
}
