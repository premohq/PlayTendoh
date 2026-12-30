// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux: what a console's system shows over a game itself (ps5notify::Send), drawn by the in-game menus'
// layers where the system does not (platform::Notices): as the launcher's toasts (Shell::DrawOverlays), top right.
#pragma once

#include "festive.h"
#include "menu_canvas.h"
#include "../platform/platform.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#ifdef PLAYTENDEUX_DESKTOP
namespace ps5menu
{
	inline void DrawNotices(ImFont* font, const Palette& c, float scale, const std::vector<std::pair<std::string, float>>& notices)
	{
		const ImGuiIO& io = ImGui::GetIO();
		const Canvas canvas{ImGui::GetForegroundDrawList(), scale, {io.DisplaySize.x - 1920.0f * scale, 0}, c};
		float y = ps5festive::s_on ? 72 : 48;
		for (const auto& [text, age] : notices)
		{
			const float alpha = std::clamp(std::min(age / 0.2f, (platform::kNoticeSeconds - age) / 0.4f), 0.0f, 1.0f);
			const float width = std::min(canvas.Width(font, kLabel, text), 760.0f), height = 60;
			const float x = 1920 - 48 - width - 60, top = y - (CurrentAccess().still ? 0 : (1 - std::min(1.0f, age / 0.25f)) * 12);
			const ImVec2 a = canvas.At(x, top), b = canvas.At(x + width + 60, top + height);
			canvas.draw->AddRectFilled(a, b, Fade(c.sheet, alpha), 20 * scale);
			canvas.draw->AddRect(a, b, Fade(c.panelEdge, alpha), 20 * scale, 0, std::max(1.0f, scale));
			canvas.draw->AddCircleFilled(canvas.At(x + 24, top + height / 2), 5 * scale, Fade(c.accent, alpha), 24);
			canvas.TextFit(font, kLabel, x + 40, top + (height - 28) / 2, Fade(c.title, alpha), text, width);
			y += height + 12;
		}
	}
}
#endif
