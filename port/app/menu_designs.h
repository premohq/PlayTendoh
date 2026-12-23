// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: the in-game menus' designs beside Classic's sheet (side_menu.h, which includes this): Orbit's dial,
// and Console's, each after its console's own menu over a game and none of them a copy: every shape here is the
// app's own, drawn in the theme's colours and the side's. What is in the menu, and the list's rows, are
// side_menu.h's; here is where they go and what is around them.

#pragma once

#include "side_menu.h"

#include <cmath>
#include <ctime>

namespace ps5menu
{
	namespace designs
	{
		// A picture filling a box, what does not fit cut off (across: 0 its top or left, 1 its foot or right)
		inline void Fill(const Canvas& canvas, ImTextureID texture, float width, float height, float x, float y, float w, float h, float radius,
			float along = 0.5f)
		{
			const float want = w / h, have = width / std::max(1.0f, height);
			ImVec2 from{0, 0}, to{1, 1};
			if (have > want)
			{
				const float part = want / have;
				from.x = (1 - part) * 0.5f;
				to.x = from.x + part;
			}
			else
			{
				const float part = have / want;
				from.y = (1 - part) * along;
				to.y = from.y + part;
			}
			canvas.draw->AddImageRounded(texture, canvas.At(x, y), canvas.At(x + w, y + h), from, to, IM_COL32_WHITE, radius * canvas.scale);
		}

		inline void Shade(const Canvas& canvas, float x, float y, float w, float h, ImU32 topLeft, ImU32 topRight, ImU32 bottomRight, ImU32 bottomLeft)
		{
			canvas.draw->AddRectFilledMultiColor(canvas.At(x, y), canvas.At(x + w, y + h), topLeft, topRight, bottomRight, bottomLeft);
		}

		inline void Box(const Canvas& canvas, float x, float y, float w, float h, ImU32 colour, float radius)
		{
			canvas.draw->AddRectFilled(canvas.At(x, y), canvas.At(x + w, y + h), colour, radius * canvas.scale);
		}

		inline void Edge(const Canvas& canvas, float x, float y, float w, float h, ImU32 colour, float radius, float width = 1)
		{
			canvas.draw->AddRect(canvas.At(x, y), canvas.At(x + w, y + h), colour, radius * canvas.scale, 0, std::max(1.0f, width * canvas.scale));
		}

		// A soft shadow under a box
		inline void Shadow(const Canvas& canvas, float x, float y, float w, float h, float radius, int depth = 5, float strength = 1)
		{
			// many thin layers, so no edge of one shows
			for (int i = depth * 3; i >= 1; i--)
				Box(canvas, x - i * 1.6f, y - i + 5, w + i * 3.2f, h + i * 2.6f, Colour(0x000000, (uint8_t)(4 * strength + 0.5f)), radius + i * 1.6f);
		}

		// Light down from a rounded box's top, gone at depth: rows cut to its corners
		inline void Glow(const Canvas& canvas, float x, float y, float w, float depth, float radius, ImU32 colour, float strength)
		{
			radius *= Corners();
			const float step = 4;
			for (float at = 0; at < depth; at += step)
			{
				const float up = std::max(0.0f, radius - at - step / 2), in = radius - std::sqrt(std::max(0.0f, radius * radius - up * up));
				canvas.draw->AddRectFilled(canvas.At(x + in, y + at), canvas.At(x + w - in, y + std::min(depth, at + step)), Fade(colour, strength * (1 - at / depth)));
			}
		}

		// A quick action as a big button, for the designs with a place that says what is in focus
		inline void BigIcon(const Canvas& canvas, const std::string& icon, float x, float y, float radius)
		{
			const Palette& c = canvas.colours;
			canvas.draw->AddCircleFilled(canvas.At(x, y), radius * canvas.scale, Fade(c.accent, 0.16f), 64);
			const float k = radius / 26;
			const Canvas large{canvas.draw, canvas.scale * k, {canvas.At(x, y).x - x * canvas.scale * k, canvas.At(x, y).y - y * canvas.scale * k}, c};
			large.Icon(icon, x, y, c.accent);
		}

		// The whole screen, whatever its shape is beside the 1920x1080 layout
		inline void Cover(const Canvas& canvas, ImU32 top, ImU32 foot)
		{
			canvas.draw->AddRectFilledMultiColor({0, 0}, ImGui::GetIO().DisplaySize, top, top, foot, foot);
		}

		inline void Clock(const Canvas& canvas, const Fonts& fonts, float right, float y, ImU32 colour)
		{
			char text[16] = "";
			const std::time_t now = std::time(nullptr);
			std::tm local{};
			if (localtime_r(&now, &local))
				std::strftime(text, sizeof(text), "%H:%M", &local);
			canvas.TextRight(fonts.body, kBody, right, y, colour, text);
		}

		// Playtendeux's name, its middle at x
		inline void Name(const Canvas& canvas, const Header& header, float x, float centreY, float height = 26)
		{
			canvas.Wordmark(header.wordmark, x - height * kWordmarkAspect / 2, centreY, height, canvas.colours.title);
		}

		// The badges: the console, and Running or Paused
		inline void Chips(const Canvas& canvas, const Fonts& fonts, const Header& header, float x, float y)
		{
			const Palette& c = canvas.colours;
			if (!header.system.empty())
				x = canvas.Chip(fonts.chip, x, y, header.system, c.accent, Fade(c.accent, 0.16f), true);
			if (!header.status.empty())
				canvas.Chip(fonts.chip, x, y, header.status, c.copy, Alpha(c.wash, 0x10));
		}
	}

	// -- Orbit: the launcher's dial, as large as the screen is tall, its middle off the left edge. The quick actions are
	// around it, upright as it turns, the one in focus at its pointer; the game in its middle; the list beside it --

	inline void SideMenu::DrawOrbit(const Scene& scene) const
	{
		using namespace designs;
		// a night of its own on every theme, as Orbit's screens have
		const Palette night = Night(scene.canvas.colours);
		const Canvas canvas{scene.canvas.draw, scene.canvas.scale, scene.canvas.origin, night};
		const Scene at{canvas, scene.fonts, scene.header, scene.rows, scene.tiles, scene.hints};
		const Fonts& fonts = scene.fonts;
		const Header& header = scene.header;
		const std::vector<Tile>& tiles = scene.tiles;
		const Palette& c = night;
		ImDrawList* draw = canvas.draw;
		const float s = canvas.scale;
		constexpr float cx = 90, cy = 540, radius = 500, ring = 350, hub = 238;
		constexpr uint32_t kNight = 0x0b0f18;

		// the shade: darkest beside the dial, clear of the game at the right
		Cover(canvas, Colour(0x04060c, 0x46), Colour(0x04060c, 0x70));
		const ImVec2 size = ImGui::GetIO().DisplaySize;
		const float mid = canvas.At(700, 0).x, end = canvas.At(1560, 0).x;
		draw->AddRectFilledMultiColor({0, 0}, {mid, size.y}, Colour(kNight, 0xf6), Colour(kNight, 0xec), Colour(kNight, 0xec), Colour(kNight, 0xf6));
		draw->AddRectFilledMultiColor({mid, 0}, {end, size.y}, Colour(kNight, 0xec), Colour(kNight, 0), Colour(kNight, 0), Colour(kNight, 0xec));

		// the dial, its colour's light behind its pointer
		for (int i = 10; i >= 1; i--)
			draw->AddCircleFilled(canvas.At(cx + ring, cy), (60 + i * 26) * s, Fade(c.accent, 0.011f), 64);
		draw->AddCircleFilled(canvas.At(cx, cy), radius * s, Colour(0x121826), 160);
		draw->AddCircle(canvas.At(cx, cy), radius * s, Colour(0xffffff, 0x18), 160, std::max(1.0f, 1.5f * s));
		m_turn += ((float)m_tile - m_turn) * (m_ringSeen && !CurrentAccess().still ? 1.0f - std::exp(-11.0f * std::clamp(ImGui::GetIO().DeltaTime, 0.0f, 0.1f)) : 1.0f);
		m_ringSeen = true;
		// its marks, a turn's worth between two of the quick actions, turning with it
		constexpr float kStep = 0.4625f; // radians between two
		for (int i = -40; i <= 40; i++)
		{
			const float angle = i * kStep / 6 - m_turn * kStep + std::round(m_turn) * kStep;
			if (std::fabs(angle) > 1.5f)
				continue;
			const bool major = i % 6 == 0;
			const float from = radius - (major ? 26.0f : 16.0f), to = radius - 8;
			draw->AddLine(canvas.At(cx + std::cos(angle) * from, cy + std::sin(angle) * from), canvas.At(cx + std::cos(angle) * to, cy + std::sin(angle) * to),
				Colour(0xffffff, major ? 0x40 : 0x1c), std::max(1.0f, 2 * s));
		}
		for (int i = 0; i < (int)tiles.size(); i++)
		{
			const Tile& tile = tiles[i];
			const float away = i - m_turn, angle = away * kStep;
			if (std::fabs(angle) > 1.45f)
				continue;
			const float x = cx + std::cos(angle) * ring, y = cy + std::sin(angle) * ring;
			const bool pointed = i == m_tile, focused = pointed && m_onTiles;
			const float near = std::clamp(1 - std::fabs(away), 0.0f, 1.0f); // at the pointer
			const float iconY = y - 12 - 6 * near;
			const float disc = 32 + 6 * near;
			if (focused)
				draw->AddCircleFilled(canvas.At(x, iconY), disc * s, c.accent, 48);
			else
				draw->AddCircleFilled(canvas.At(x, iconY), disc * s, Colour(0xffffff, pointed ? 0x26 : 0x12), 48);
			canvas.Icon(tile.icon, x, iconY, focused ? c.accentInk : pointed ? c.title : c.copy);
			canvas.TextFit(fonts.chip, kChip, x, iconY + disc + 8, pointed ? c.title : c.copy, tile.label, 118, Canvas::Align::Centre);
			if (focused && tile.hold && m_holdProgress > 0)
				canvas.HoldRing(x, iconY, disc + 6, m_holdProgress, c.title);
		}
		// the pointer, at three o'clock: its ring, and the triangle on to the list
		const ImU32 pointer = m_onTiles ? c.accent : Alpha(c.accent, 0x70);
		draw->AddCircle(canvas.At(cx + ring, cy), 78 * s, pointer, 72, 3 * s);
		draw->AddTriangleFilled(canvas.At(cx + ring + 92, cy - 14), canvas.At(cx + ring + 110, cy), canvas.At(cx + ring + 92, cy + 14), pointer);
		// its middle: the game
		draw->AddCircleFilled(canvas.At(cx, cy), hub * s, Colour(0x0b0f18), 128);
		if (header.cover && header.coverWidth > 0 && header.coverHeight > 0)
		{
			Fill(canvas, header.cover, header.coverWidth, header.coverHeight, cx - hub + 12, cy - hub + 12, 2 * (hub - 12), 2 * (hub - 12), hub - 12, 0.2f);
			draw->AddCircleFilled(canvas.At(cx, cy), 46 * s, Colour(0x0b0f18), 64); // as a disc's
			draw->AddCircle(canvas.At(cx, cy), 46 * s, Colour(0xffffff, 0x40), 64, 2 * s);
		}
		else
			draw->AddTriangleFilled(canvas.At(cx + 36, cy - 48), canvas.At(cx + 36, cy + 48), canvas.At(cx + 122, cy), Alpha(c.accent, 0xc0));
		draw->AddCircle(canvas.At(cx, cy), hub * s, Colour(0xffffff, 0x18), 128, std::max(1.0f, 1.5f * s));

		// beside it: the game, the list
		constexpr float x = 688, width = 540;
		Chips(canvas, fonts, header, x, 84);
		canvas.Wordmark(header.wordmark, x, 56, 26, c.title);
		canvas.TextFit(fonts.heading, 40, x, 132, c.title, header.title, 900);
		canvas.TextFit(fonts.caption, kCaption, x, 190, c.copy, header.details, 700);
		draw->AddLine(canvas.At(x, 236), canvas.At(x + width, 236), Colour(0xffffff, 0x1c), std::max(1.0f, s));
		DrawRows(at, FrameOf(m_look, true), FocusStyle::Pill);
		const std::string help = HelpOf(at);
		if (!help.empty())
			canvas.TextLines(fonts.caption, kCaption, x, 886, c.copy, help, 640, 2);
		std::vector<std::pair<const char*, std::string>> hints = scene.hints;
		// tr: Orbit's hint: L1 and R1 turn its dial
		if (tiles.size() > 1)
			hints.insert(hints.begin(), {"l1r1", ps5lang::Tr("Turn the dial")});
		DrawHints({canvas, fonts, header, scene.rows, tiles, hints}, x, 986, 1100);
		DrawButtons(at);
	}

	// -- Console, the Wii U's: a page of glass over the game. The game's banner at its top, the list as tiles at its left,
	// what the one in focus does at its right, and the quick actions in a dock under it, named in a bubble --

	inline void SideMenu::DrawPage(const Scene& scene) const
	{
		using namespace designs;
		const Canvas& canvas = scene.canvas;
		const Fonts& fonts = scene.fonts;
		const Header& header = scene.header;
		const std::vector<Tile>& tiles = scene.tiles;
		const Palette& c = canvas.colours;
		ImDrawList* draw = canvas.draw;
		const float corner = Corners();
		constexpr float kLeft = 284, kPage = 1352;

		Cover(canvas, Alpha(c.sheet, 0xe4), Alpha(c.sheetFoot, 0xd0));
		Shade(canvas, 0, 0, 1920, 520, Fade(c.accent, 0.16f), Fade(c.accent, 0.16f), Fade(c.accent, 0), Fade(c.accent, 0));
		Name(canvas, header, 960, 52);
		Clock(canvas, fonts, kLeft + kPage, 36, c.copy);
		Chips(canvas, fonts, header, kLeft, 34);

		// the banner: the game's picture framed as the tile in focus is, its name
		const float bannerY = 88, bannerH = 208;
		Shadow(canvas, kLeft, bannerY, kPage, bannerH, 28 * corner);
		Box(canvas, kLeft, bannerY, kPage, bannerH, c.sheet, 28 * corner);
		Box(canvas, kLeft, bannerY, kPage, bannerH, c.row, 28 * corner);
		Edge(canvas, kLeft, bannerY, kPage, bannerH, c.rowEdge, 28 * corner);
		const float tile = 172, tileX = kLeft + 20, tileY = bannerY + 18;
		Box(canvas, tileX - 6, tileY - 6, tile + 12, tile + 12, c.accent, 24 * corner);
		if (header.cover && header.coverWidth > 0 && header.coverHeight > 0)
			Fill(canvas, header.cover, header.coverWidth, header.coverHeight, tileX, tileY, tile, tile, 18 * corner, 0.15f);
		else
		{
			Box(canvas, tileX, tileY, tile, tile, c.sheetFoot, 18 * corner);
			canvas.Icon("resume", tileX + tile / 2, tileY + tile / 2, c.accent);
		}
		canvas.TextFit(fonts.heading, 40, tileX + tile + 40, bannerY + 62, c.title, header.title, kPage - tile - 100);
		canvas.TextFit(fonts.caption, kCaption + 2, tileX + tile + 40, bannerY + 120, c.copy, header.details, kPage - tile - 100);

		DrawRows(scene, FrameOf(m_look, true), FocusStyle::Tile);

		// what is in focus: a card at the right, or what goes beside the list
		const Place card = BesideOf(m_look);
		Shadow(canvas, card.x, card.y, card.width, card.height, 24 * corner, 4);
		Box(canvas, card.x, card.y, card.width, card.height, c.sheet, 24 * corner);
		Box(canvas, card.x, card.y, card.width, card.height, c.row, 24 * corner);
		Edge(canvas, card.x, card.y, card.width, card.height, c.rowEdge, 24 * corner);
		if (!DrawButtons(scene) && !header.beside)
		{
			const auto [name, value] = FocusWords(scene);
			float y = card.y + 34;
			if (m_onTiles && !tiles.empty())
			{
				BigIcon(canvas, tiles[std::clamp(m_tile, 0, (int)tiles.size() - 1)].icon, card.x + 36 + 60, card.y + 40 + 60, 60);
				y += 158;
			}
			canvas.TextFit(fonts.heading, kHeading, card.x + 36, y, c.title, name, card.width - 72);
			if (!value.empty())
				canvas.TextFit(fonts.body, kBody, card.x + 36, y + 48, c.accent, value, card.width - 72);
			canvas.TextLines(fonts.label, kLabel, card.x + 36, y + (value.empty() ? 58 : 100), c.copy, HelpOf(scene), card.width - 72, 6);
		}

		// the dock
		const float dockY = 872, dockH = 84;
		Shadow(canvas, kLeft - 4, dockY, kPage + 8, dockH, dockH / 2, 4);
		Box(canvas, kLeft - 4, dockY, kPage + 8, dockH, c.sheet, dockH / 2);
		Box(canvas, kLeft - 4, dockY, kPage + 8, dockH, c.row, dockH / 2);
		Edge(canvas, kLeft - 4, dockY, kPage + 8, dockH, c.rowEdge, dockH / 2);
		const int count = (int)tiles.size();
		for (int i = 0; i < count; i++)
		{
			const Tile& one = tiles[i];
			const float x = count == 1 ? 960 : kLeft + 90 + (kPage - 180) * i / (count - 1), y = dockY + dockH / 2;
			const bool focused = m_onTiles && i == m_tile;
			const float half = focused ? 36 : 32;
			if (focused)
				Box(canvas, x - half - 7, y - half - 7, 2 * half + 14, 2 * half + 14, Fade(c.accent, 0.25f), 24 * corner);
			Box(canvas, x - half, y - half, 2 * half, 2 * half, focused ? c.accent : c.focus, 18 * corner);
			if (!focused)
				Edge(canvas, x - half, y - half, 2 * half, 2 * half, c.rowEdge, 18 * corner);
			canvas.Icon(one.icon, x, y, focused ? c.accentInk : c.text);
			if (!focused)
				continue;
			if (one.hold && m_holdProgress > 0)
				canvas.HoldRing(x, y, half + 12, m_holdProgress, c.title);
			// its name, in a bubble over it
			const std::string words = one.caption.empty() ? one.label : one.label + " · " + one.caption;
			const float w = std::min(700.0f, canvas.Width(fonts.label, kLabel, words) + 48), h = 48;
			const float bx = std::clamp(x - w / 2, 40.0f, 1880.0f - w), by = dockY - h - 22;
			Shadow(canvas, bx, by, w, h, 14 * corner, 3);
			Box(canvas, bx, by, w, h, Alpha(c.sheet, 0xff), 14 * corner);
			Edge(canvas, bx, by, w, h, c.rowEdge, 14 * corner);
			draw->AddTriangleFilled(canvas.At(x - 10, by + h - 1), canvas.At(x + 10, by + h - 1), canvas.At(x, by + h + 10), Alpha(c.sheet, 0xff));
			canvas.TextFit(fonts.label, kLabel, bx + w / 2, by + 10, c.title, words, w - 40, Canvas::Align::Centre);
		}
		DrawHints(scene, kLeft, 1000, kPage);
	}

	// -- Console, the Switches': the game's tile at the left with its name over it, a plain list beside it, and the quick
	// actions as round buttons in a row under them (the Switch 2's in a bar), over the hints' line --

	inline void SideMenu::DrawRow(const Scene& scene) const
	{
		using namespace designs;
		const Canvas& canvas = scene.canvas;
		const Fonts& fonts = scene.fonts;
		const Header& header = scene.header;
		const std::vector<Tile>& tiles = scene.tiles;
		const Palette& c = canvas.colours;
		ImDrawList* draw = canvas.draw;
		const float s = canvas.scale, corner = Corners(), line = std::max(1.0f, s);
		const bool second = m_look == Look::Row2;

		Cover(canvas, Alpha(c.sheet, 0xe8), Alpha(c.sheet, 0xe0));
		Chips(canvas, fonts, header, 144, 60);
		Name(canvas, header, 960, 78);
		Clock(canvas, fonts, 1776, 60, c.title);

		if (!DrawButtons(scene) && !header.beside)
		{
			// the game's tile, its name over it in the side's colour
			const float size = second ? 420 : 460, x = 144, y = 206, radius = (second ? 34 : 8) * corner;
			canvas.TextFit(fonts.heading, 34, x, y - 60, c.accent, header.title, 620);
			Shadow(canvas, x, y, size, size, radius);
			if (header.cover && header.coverWidth > 0 && header.coverHeight > 0)
				Fill(canvas, header.cover, header.coverWidth, header.coverHeight, x, y, size, size, radius, 0.15f);
			else
			{
				Box(canvas, x, y, size, size, c.sheetFoot, radius);
				Shade(canvas, x + radius, y, size - 2 * radius, size, Fade(c.accent, 0.25f), Fade(c.accent, 0.25f), Fade(c.accent, 0), Fade(c.accent, 0));
				draw->AddTriangleFilled(canvas.At(x + size / 2 - 34, y + size / 2 - 48), canvas.At(x + size / 2 - 34, y + size / 2 + 48),
					canvas.At(x + size / 2 + 50, y + size / 2), Alpha(c.accent, 0xc0));
			}
			Edge(canvas, x, y, size, size, Alpha(c.wash, 0x22), radius);
			canvas.TextFit(fonts.caption, kCaption, x, y + size + 20, c.copy, header.details, size + 120);
		}

		DrawRows(scene, FrameOf(m_look, true), FocusStyle::Ring);
		const std::string help = HelpOf(scene);
		if (!help.empty())
			canvas.TextLines(fonts.caption, kCaption, 824, 718, c.copy, help, 952, 2);

		// the round buttons
		const int count = (int)tiles.size();
		const float step = second ? 124 : 136, y = 846, radius = second ? 38 : 44;
		if (second && count > 0)
		{
			const float w = count * step + 36, h = 104;
			Shadow(canvas, 960 - w / 2, y - h / 2, w, h, h / 2, 3);
			Box(canvas, 960 - w / 2, y - h / 2, w, h, c.sheet, h / 2);
			Box(canvas, 960 - w / 2, y - h / 2, w, h, c.focus, h / 2);
			Edge(canvas, 960 - w / 2, y - h / 2, w, h, c.rowEdge, h / 2);
		}
		for (int i = 0; i < count; i++)
		{
			const Tile& tile = tiles[i];
			const float x = 960 + (i - (count - 1) * 0.5f) * step;
			const bool focused = m_onTiles && i == m_tile;
			if (focused)
				draw->AddCircle(canvas.At(x, y), (radius + 9) * s, Fade(c.accent, Breath()), 56, 4 * s);
			if (!second)
				draw->AddCircleFilled(canvas.At(x, y + 4), (radius + 1) * s, Colour(0x000000, 0x24), 56);
			if (!second || focused)
				draw->AddCircleFilled(canvas.At(x, y), radius * s, focused && second ? c.accent : Alpha(c.sheet, 0xff), 56);
			if (!second)
			{
				draw->AddCircleFilled(canvas.At(x, y), radius * s, c.focus, 56);
				draw->AddCircle(canvas.At(x, y), radius * s, c.rowEdge, 56, line);
			}
			canvas.Icon(tile.icon, x, y, focused ? (second ? c.accentInk : c.accent) : c.text);
			if (!focused)
				continue;
			if (tile.hold && m_holdProgress > 0)
				canvas.HoldRing(x, y, radius + 9, m_holdProgress, c.title);
			const std::string words = tile.caption.empty() ? tile.label : tile.label + " · " + tile.caption;
			canvas.TextCentred(fonts.label, kLabel, x, y + radius + 24, c.accent, words);
		}

		// the hints, under a line across the screen
		draw->AddLine(canvas.At(60, 960), canvas.At(1860, 960), Alpha(c.wash, 0x38), line);
		const float width = canvas.HintsWidth(fonts.label, scene.hints);
		DrawHints(scene, std::max(100.0f, 1840 - width), 990, 1740);
	}

	// -- Console, the 3DS's and the DS's: two screens, one over the other, the game going on around them. The top one
	// shows the game and what is in focus, the bottom one has the list and, along its foot, the quick actions --

	inline void SideMenu::DrawScreens(const Scene& scene) const
	{
		using namespace designs;
		const Canvas& canvas = scene.canvas;
		const Fonts& fonts = scene.fonts;
		const Header& header = scene.header;
		const std::vector<Tile>& tiles = scene.tiles;
		const Palette& c = canvas.colours;
		ImDrawList* draw = canvas.draw;
		const float s = canvas.scale, corner = Corners(), line = std::max(1.0f, s);
		const bool wide = m_look == Look::Screens;
		const float topX = wide ? 520 : 572, topW = wide ? 880 : 776, topY = 40, topH = 420;
		constexpr float footX = 572, footW = 776, footY = 484, footH = 500;

		Cover(canvas, Colour(0x04060c, 0x8c), Colour(0x04060c, 0xa8));
		// each screen: its bezel, its glass
		auto screen = [&](float x, float y, float w, float h) {
			Shadow(canvas, x - 12, y - 12, w + 24, h + 24, 26 * corner, 6);
			Box(canvas, x - 12, y - 12, w + 24, h + 24, Colour(0x14161c, 0xff), 26 * corner);
			Edge(canvas, x - 12, y - 12, w + 24, h + 24, Colour(0xffffff, 0x20), 26 * corner);
			Box(canvas, x, y, w, h, Alpha(c.sheet, 0xfa), 14 * corner);
			Glow(canvas, x, y, w, h * 0.6f, 14, c.accent, 0.12f);
		};
		screen(topX, topY, topW, topH);
		// the hinge
		Box(canvas, footX + 40, topY + topH + 10, footW - 80, 8, Colour(0x2a2d36, 0xff), 4);
		screen(footX, footY, footW, footH);

		if (!DrawButtons(scene) && !header.beside)
		{
			const float x = topX + 32, y = topY + 32;
			float textX = x;
			if (header.cover && header.coverWidth > 0 && header.coverHeight > 0)
			{
				// its picture, square as an icon
				Shadow(canvas, x, y, 176, 176, 26 * corner, 3);
				Fill(canvas, header.cover, header.coverWidth, header.coverHeight, x, y, 176, 176, 26 * corner, 0.15f);
				Edge(canvas, x, y, 176, 176, Alpha(c.wash, 0x26), 26 * corner);
				textX += 176 + 32;
			}
			const float room = topX + topW - 32 - textX;
			Chips(canvas, fonts, header, textX, y + 6);
			Name(canvas, header, topX + topW - 32 - 22 * kWordmarkAspect / 2, y + 23, 22);
			canvas.TextFit(fonts.heading, 36, textX, y + 60, c.title, header.title, room);
			canvas.TextFit(fonts.caption, kCaption, textX, y + 114, c.copy, header.details, room);
			// what is in focus
			draw->AddLine(canvas.At(x, y + 204), canvas.At(topX + topW - 32, y + 204), Alpha(c.wash, 0x18), line);
			const auto [name, value] = FocusWords(scene);
			const std::string words = value.empty() ? name : name + " · " + value;
			float in = 0;
			if (m_onTiles && !tiles.empty())
			{
				BigIcon(canvas, tiles[std::clamp(m_tile, 0, (int)tiles.size() - 1)].icon, x + 46, y + 280, 46);
				in = 92 + 28;
			}
			canvas.TextFit(fonts.body, kBody, x + in, y + 222 + (in > 0 ? 24 : 0), c.accent, words, topW - 64 - in);
			canvas.TextLines(fonts.caption, kCaption + 1, x + in, y + 262 + (in > 0 ? 24 : 0), c.copy, HelpOf(scene), topW - 64 - in, in > 0 ? 3 : 4);
		}

		DrawRows(scene, FrameOf(m_look, true), FocusStyle::Button);
		// the quick actions, along the foot
		const int count = (int)tiles.size();
		draw->AddLine(canvas.At(footX, footY + 392), canvas.At(footX + footW, footY + 392), Alpha(c.wash, 0x18), line);
		for (int i = 0; i < count; i++)
		{
			const Tile& tile = tiles[i];
			const float w = (footW - 32) / count - 10, x = footX + 16 + i * (w + 10) + 5, y = footY + 402, h = 86;
			const bool focused = m_onTiles && i == m_tile;
			Box(canvas, x, y + 3, w, h, Colour(0x000000, 0x1c), 16 * corner);
			Box(canvas, x, y, w, h, focused ? c.accent : c.focus, 16 * corner);
			if (!focused)
				Edge(canvas, x, y, w, h, c.rowEdge, 16 * corner);
			canvas.Icon(tile.icon, x + w / 2, y + 30, focused ? c.accentInk : c.text);
			canvas.TextFit(fonts.chip, kChip, x + w / 2, y + 55, focused ? c.accentInk : c.copy, tile.label, w - 12, Canvas::Align::Centre);
			if (focused && tile.hold && m_holdProgress > 0)
				canvas.HoldRing(x + w / 2, y + 30, 22, m_holdProgress, c.accentInk);
		}
		// the hints are over the game: light on every theme
		const Palette night = Night(c);
		const Canvas over{draw, canvas.scale, canvas.origin, night};
		const float width = canvas.HintsWidth(fonts.label, scene.hints);
		DrawHints({over, fonts, header, scene.rows, tiles, scene.hints}, std::max(80.0f, 976 - width / 2), 1024, 1760);
	}

	// -- Console, a console without a menu: the machine, as the Timeline has it, the game's own cartridge standing in its
	// slot. Holding Cross on the way out lifts it --

	inline void SideMenu::DrawSlot(const Scene& scene) const
	{
		using namespace designs;
		const Palette night = Night(scene.canvas.colours);
		const Canvas canvas{scene.canvas.draw, scene.canvas.scale, scene.canvas.origin, night};
		const Scene at{canvas, scene.fonts, scene.header, scene.rows, scene.tiles, scene.hints};
		const Fonts& fonts = scene.fonts;
		const Header& header = scene.header;
		const std::vector<Tile>& tiles = scene.tiles;
		const Palette& c = night;
		ImDrawList* draw = canvas.draw;
		const float s = canvas.scale, corner = Corners(), line = std::max(1.0f, s);
		constexpr float mx = 96, my = 264, mw = 688, slotY = my + 24;

		Cover(canvas, Colour(0x04060c, 0x38), Colour(0x04060c, 0x58));
		draw->AddRectFilledMultiColor({0, 0}, {canvas.At(1240, 0).x, ImGui::GetIO().DisplaySize.y}, Colour(0x04060c, 0xb0), Colour(0x04060c, 0),
			Colour(0x04060c, 0), Colour(0x04060c, 0xb0));

		// the cartridge: LaunchBox's picture of it, else a plain one under its box art
		const std::vector<Shown> shown = Visible(scene.rows);
		const bool leaving = !m_onTiles && !shown.empty() && shown[Focused(shown)].row->apart && !m_holding.empty();
		const float lift = leaving ? 64 * (1 - (1 - m_holdProgress) * (1 - m_holdProgress)) : 0;
		const bool real = header.media && header.mediaWidth > 0 && header.mediaHeight > 0;
		const float aspect = real ? header.mediaWidth / header.mediaHeight : 0.9f;
		const float h = std::min(250.0f, 400 / aspect), w = h * aspect;
		const float px = mx + mw / 2 - w / 2, py = slotY + 34 - h - lift;
		// the machine, down past the foot of the screen
		Shadow(canvas, mx, my, mw, 900, 30 * corner, 6, 1.4f);
		Box(canvas, mx, my, mw, 900, Colour(0x15171c, 0xfa), 30 * corner);
		Edge(canvas, mx, my, mw, 900, Colour(0xffffff, 0x1e), 30 * corner);
		Glow(canvas, mx, my, mw, 120, 30, Colour(0xffffff), 0.05f);
		Box(canvas, mx + mw / 2 - w / 2 - 22, slotY, w + 44, 14, Colour(0x000000), 7);
		Box(canvas, mx + mw / 2 - w / 2 - 22, slotY + 14, w + 44, 1.5f, Colour(0xffffff, 0x22), 1);
		// in its slot, the lip in front of it
		draw->PushClipRect({0, 0}, {canvas.At(1200, 0).x, canvas.At(0, slotY + 9).y}, true);
		if (real)
			draw->AddImage(header.media, canvas.At(px, py), canvas.At(px + w, py + h));
		else
		{
			Shadow(canvas, px, py, w, h, 8, 4);
			Box(canvas, px, py, w, h, Colour(0x8d8d92), 8);
			for (int i = 0; i < 4; i++)
				Box(canvas, px + 14, py + 10 + i * 9, w - 28, 3, Colour(0x74747a), 1.5f);
			const float lx = px + w * 0.1f, ly = py + 52, lw = w * 0.8f, lh = h - 52 - 22;
			Box(canvas, lx - 3, ly - 3, lw + 6, lh + 6, Colour(0x77777c), 5);
			if (header.cover && header.coverWidth > 0 && header.coverHeight > 0)
				Fill(canvas, header.cover, header.coverWidth, header.coverHeight, lx, ly, lw, lh, 4, 0.2f);
			else
				Box(canvas, lx, ly, lw, lh, Fade(c.accent, 0.8f), 4);
		}
		draw->PopClipRect();

		Box(canvas, mx + mw / 2 - w / 2 - 22, slotY + 9, w + 44, 5, Colour(0x000000, 0x8c), 2.5f);

		// its maker's name on it, and its light: the side's colour, red as the game is on its way out
		const ImU32 light = leaving ? c.bad : c.accent;
		draw->AddCircleFilled(canvas.At(mx + mw - 34, my + 32), 10 * s, Fade(light, 0.25f), 24);
		draw->AddCircleFilled(canvas.At(mx + mw - 34, my + 32), 5 * s, light, 20);

		Name(canvas, header, 740 - 24 * kWordmarkAspect / 2, my + 79, 24);
		Chips(canvas, fonts, header, 140, my + 62);
		canvas.TextFit(fonts.heading, 34, 140, my + 108, c.title, header.title, 600);
		canvas.TextFit(fonts.caption, kCaption, 140, my + 152, c.faint, header.details, 600);
		// the quick actions: the machine's keys
		const int count = (int)tiles.size();
		for (int i = 0; i < count; i++)
		{
			const Tile& tile = tiles[i];
			const float step = 608.0f / count, x = 136 + step * i + 5, y = my + 188, kw = step - 10, kh = 58;
			const bool focused = m_onTiles && i == m_tile;
			const float down = focused ? 3 : 0; // pressed in a little
			Box(canvas, x, y + 5, kw, kh, Colour(0x000000, 0xb0), 12 * corner);
			Box(canvas, x, y + down, kw, kh, focused ? c.accent : Colour(0x2b2f39), 12 * corner);
			Shade(canvas, x + 10, y + down + 1, kw - 20, 18, Colour(0xffffff, 0x18), Colour(0xffffff, 0x18), Colour(0xffffff, 0), Colour(0xffffff, 0));
			canvas.Icon(tile.icon, x + kw / 2, y + down + kh / 2, focused ? c.accentInk : c.text);
			if (focused && tile.hold && m_holdProgress > 0)
				canvas.HoldRing(x + kw / 2, y + down + kh / 2, 24, m_holdProgress, c.accentInk);
		}
		// the key in focus named under them, else every one's name
		for (int i = 0; i < count; i++)
		{
			const float step = 608.0f / count;
			canvas.TextFit(fonts.chip, kChip, 136 + step * (i + 0.5f), my + 256, m_onTiles && i == m_tile ? c.title : c.faint, tiles[i].label, step - 8,
				Canvas::Align::Centre);
		}

		DrawRows(at, FrameOf(m_look, true), FocusStyle::Lamp);
		const std::string help = HelpOf(at);
		if (!help.empty())
			canvas.TextLines(fonts.caption, kCaption, 140, 928, c.faint, help, 600, 2);
		draw->AddLine(canvas.At(140, 988), canvas.At(740, 988), Colour(0xffffff, 0x18), line);
		DrawHints(at, 140, 1010, 600);
		DrawButtons(at);
	}
}
