// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PS5-ECAM: the in-game menus, the Wii U's (ingame.cpp), the 3DS's, the DS's and the libretro systems'
// (ingame3ds.cpp) and the Switch's (port/eden/ingame.cpp). What is in them and what the controller does is the
// same everywhere: the game, its quick actions, then the list. A row is a setting, an action, or a category that
// opens in place to show its own rows (one open at a time), its current value beside it so most visits need no
// opening; the list scrolls when an open category makes it longer than its place. With the list, the help of what
// has the focus; at the bottom, the controller hints.
//
// How it is drawn is the launcher's layout's (menu_design.h: Settings > Launcher > In-game menu), a design each:
//
//   Classic  one full-height glass sheet against the left edge of the screen over the game (6.0), dimmed more on
//            the left than on the right, as the launcher's Quick Menu, and its list as the launcher's Settings: the
//            rows on a card (leaving the game on one of its own), a hairline between them, the focus a tint of the
//            side's colour inside an edge of it, the focused row's help rising in under its label, the row growing to
//            hold it: below, in this file
//   Orbit    its dial, the quick actions around it and the game in its middle, the list beside it
//   Console  as each console's own menu over a game: a page and a dock, a tile and round buttons, two screens, or
//            the machine its cartridge is in; Orbit's and these are menu_designs.h's
//
// The menu reads the controller itself, as the launcher does: Up and Down move (held, they repeat), the list
// stopping at its ends as the launcher's do, and past the end the quick actions are at (above it, or under it in a
// dock) a fresh press goes onto them; Left and Right move along the quick actions or change a setting; Cross
// chooses, or opens and closes a category (Right opens it, Left closes it); Circle closes the open category, else
// the menu. What cannot be undone (leaving the game, loading a state) is held: a ring fills over 600 ms. The focus
// glides between rows; on the quick actions, the focused one is filled in the side's colour. An on or off setting
// is a switch, and an open category's rows hang off a thin guide line, in every design. In a light launcher theme
// the menus are light (menu_canvas.h's Themed). tools/preview-menu.sh draws it on the PC.

#pragma once

#include "menu_canvas.h"
#include "menu_design.h"

#include "../ps5/pad.h"

#include <algorithm>
#include <array>
#include <map>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace ps5menu
{
	struct Row
	{
		std::string id;
		std::string label, value;
		bool setting = false;	// Left and Right change it
		std::string help;		// its first paragraph shows under the list
		std::vector<Row> rows;	// a category: the rows it opens to
		bool apart = false;		// set apart from the rows above it, under a line (leaving the game)
		bool hold = false;		// Cross held to confirm, not pressed
		float slider = -1.0f;	// 0 to 1: drawn as a slider beside the value
		int pad = -1;			// a Buttons row's DualSense input (buttons_menu.h's kInput*): its place on the controller's picture
	};

	// A quick action: a large tile above the list. Its id is a row's (a category's opens it) or an
	// action's of its own.
	struct Tile
	{
		std::string id, label;
		std::string icon;	 // menu_canvas.h's Icon
		std::string caption; // small, under the label
		bool hold = false;
		std::string help; // under the list while it is focused (else its row's)
	};

	// What the player did this frame: a row chosen with Cross, or a setting changed with Left or Right
	struct Action
	{
		std::string id;
		int change = 0;		 // -1 or 1
		bool chosen = false; // Cross
	};

	// The top of the sheet: the game
	struct Header
	{
		ImTextureID cover = nullptr;
		float coverWidth = 0, coverHeight = 0; // the picture's own size, for its shape
		std::string system;					   // the badge: WII U, 3DS
		std::string status;					   // the second: RUNNING, PAUSED
		std::string title, details;
		// the Buttons page's DualSense: Zacksly's drawing (assets/ui/dualsense.tga, white lines), when the menu has it
		ImTextureID pad = nullptr;
		// what the game came on, its real cartridge's picture (ps5boxart::CartPath), for the design that puts it in its
		// machine (the box art on a drawn one without it)
		ImTextureID media = nullptr;
		float mediaWidth = 0, mediaHeight = 0;
		Wordmark wordmark; // Playtendeux's name, at the menu's top, as the launcher's bar has it
		bool beside = false; // something of the menu's is drawn where Beside puts it, in place of what a design has there
	};

	class SideMenu
	{
	public:
		// The sheet's place on the launcher's 1920x1080 layout
		// (6.0: a full-height glass sheet against the screen's left edge, as the PS5's own Control Center)
		static constexpr float kX = 0, kY = 0, kWidth = 700, kHeight = 1080;
		static constexpr float kInsetX = 64, kInnerWidth = 576; // the content's column
		static constexpr float kTilesTop = 232, kTileHeight = 132, kTileGap = 0;
		static constexpr float kRowHeight = 56, kPitch = 60, kApart = 26;
		// what Classic's focused row grows by for its help under its label: a line of it, or two
		static constexpr float kDescribedLine = 28, kDescribedLines = 52;
		static constexpr float kListBottom = kY + kHeight - 164;
		static constexpr float kFooter = kY + kHeight - 100; // the hairline over the hints
		static constexpr uint64_t kHoldUs = 600000;

		// The menu opened again, in the design it is drawn in for this console: its first quick action in focus,
		// every category closed, and the buttons held now (the shortcut that opened it) not counted until they are
		// let go.
		void Reset(Machine machine = Machine::Slot)
		{
			m_look = LookFor(machine);
			m_focus.clear();
			m_open.clear();
			m_onTiles = true;
			m_tile = 0;
			m_scroll = 0;
			m_held = ~0u;
			m_holding.clear();
			m_holdProgress = 0;
			m_ringValid = false;
			m_turn = 0;
			m_ringSeen = false;
		}
		Look Drawn() const { return m_look; }

		// The open category's id (empty: none), and the focused row's or quick action's
		const std::string& Open() const { return m_open; }
		const std::string& Focus() const { return m_onTiles ? m_tileId : m_focus; }
		void SetOpen(const std::string& id, const std::string& focus)
		{
			m_open = id;
			m_focus = focus;
			m_onTiles = false;
		}

		// One frame's buttons (ps5pad's, with the left stick's directions as the D-pad's), at nowUs.
		// What was chosen or changed comes back; close says Circle (or Options) asks for the menu to
		// close.
		Action Update(const std::vector<Row>& rows, const std::vector<Tile>& tiles, uint32_t buttons, uint64_t nowUs, bool& close)
		{
			close = false;
			Action action;
			const uint32_t pressed = buttons & ~m_held;
			m_held = buttons;
			if (buttons & ps5pad::kTouchPad)
			{
				m_holding.clear(); // a shortcut's chord, not the menu's
				m_holdProgress = 0;
				return action;
			}
			auto repeat = [&](uint32_t mask, int slot) {
				if (pressed & mask)
				{
					m_repeatAt[slot] = nowUs + 380000;
					return true;
				}
				if ((buttons & mask) && nowUs >= m_repeatAt[slot])
				{
					m_repeatAt[slot] = nowUs + 90000;
					return true;
				}
				return false;
			};
			const bool up = repeat(ps5pad::kUp, 0), down = repeat(ps5pad::kDown, 1);
			const bool goLeft = repeat(ps5pad::kLeft, 2), goRight = repeat(ps5pad::kRight, 3);

			std::vector<Shown> shown = Visible(rows);
			m_tilesShown = !tiles.empty();
			if (tiles.empty())
				m_onTiles = false;
			else if (shown.empty())
				m_onTiles = true;
			m_tile = tiles.empty() ? 0 : std::clamp(m_tile, 0, (int)tiles.size() - 1);
			int at = Focused(shown);
			// Orbit's dial: Up and Down (or L1 and R1, as in the launcher) turn it, Right goes on to the list; Left on a
			// row that is not changed by it, or L1 and R1, come back
			const bool dial = m_look == Look::Orbit && !tiles.empty();
			const uint32_t turn = pressed & (ps5pad::kL1 | ps5pad::kR1);
			bool left = goLeft, right = goRight;
			if (dial && (turn || (m_onTiles && (up || down))))
			{
				if (m_onTiles)
					m_tile = std::clamp(m_tile + (turn ? (turn & ps5pad::kR1 ? 1 : -1) : down ? 1 : -1), 0, (int)tiles.size() - 1);
				m_onTiles = true;
			}
			else if (dial && m_onTiles && right && !shown.empty())
			{
				m_onTiles = false;
				m_focus = shown[at].row->id;
				right = false;
			}
			else if (dial && !m_onTiles && left && !shown.empty() && shown[at].depth == 0 && !shown[at].row->setting && m_open != shown[at].row->id)
			{
				m_onTiles = true;
				left = false;
			}
			else if (up || down)
			{
				// as the launcher's lists: no going round from the end to the start. The quick actions are past one end
				// of it, reached from there with a fresh press (a held button stops at the list's end), and left the way
				// they were come to: from over the list to its first row, from under it to the row it was on
				const bool fresh = (pressed & (up ? ps5pad::kUp : ps5pad::kDown)) != 0;
				const bool under = TilesUnder(m_look);
				const int last = (int)shown.size() - 1;
				if (m_onTiles)
				{
					if (!shown.empty() && (under ? up : down))
					{
						m_onTiles = false;
						at = under ? at : 0;
					}
				}
				else if (!dial && !tiles.empty() && (under ? down && at == last : up && at == 0))
					m_onTiles = fresh;
				else if (!shown.empty() && !(up && at == 0) && !(down && at == last))
					at += down ? 1 : -1;
				if (!m_onTiles && !shown.empty())
					m_focus = shown[at].row->id;
			}

			if (pressed & ps5pad::kCircle)
			{
				if (!m_open.empty())
				{
					m_focus = m_open; // back to the category's own row, closed
					m_open.clear();
					m_onTiles = false;
				}
				else
					close = true;
			}
			else if (pressed & ps5pad::kOptions)
				close = true;
			else if (m_onTiles)
			{
				if (!dial && (left || right))
					m_tile = std::clamp(m_tile + (right ? 1 : -1), 0, (int)tiles.size() - 1);
				const Tile& tile = tiles[m_tile];
				if (tile.hold)
					action = Hold(tile.id, pressed, buttons, nowUs);
				else if (pressed & ps5pad::kCross)
				{
					const auto category = std::find_if(rows.begin(), rows.end(), [&](const Row& row) { return row.id == tile.id && !row.rows.empty(); });
					if (category != rows.end())
					{
						// a category's quick action: it opens, on its first row
						m_open = category->id;
						m_focus = category->rows.front().id;
						m_onTiles = false;
					}
					else
						action = {tile.id, 1, true};
				}
			}
			else if (!shown.empty())
			{
				const Shown& focused = shown[at];
				const Row& row = *focused.row;
				const bool category = !row.rows.empty();
				if (category && ((pressed & ps5pad::kCross) || right || left))
				{
					const bool opening = m_open != row.id && !left;
					m_open = opening ? row.id : std::string();
				}
				else if (left && focused.depth > 0 && !row.setting)
				{
					m_focus = m_open; // Left on a row in a category: back to the category, closed
					m_open.clear();
				}
				else if (row.hold)
					action = Hold(row.id, pressed, buttons, nowUs);
				else if (pressed & ps5pad::kCross)
					action = {row.id, 1, true};
				else if ((left || right) && row.setting)
					action = {row.id, left ? -1 : 1, false};
			}
			if (m_onTiles && !tiles.empty())
				m_tileId = tiles[m_tile].id;
			const std::string focus = Focus();
			if (!m_holding.empty() && m_holding != focus)
			{
				m_holding.clear(); // the focus moved away: the hold starts over
				m_holdProgress = 0;
			}
			KeepInView(Visible(rows));
			return action;
		}

		void Draw(const Canvas& canvas, const Fonts& fonts, const Header& header, const std::vector<Row>& rows, const std::vector<Tile>& tiles,
			const std::vector<std::pair<const char*, std::string>>& hints) const
		{
			const Scene scene{canvas, fonts, header, rows, tiles, hints};
			switch (m_look)
			{
			case Look::Orbit: DrawOrbit(scene); break;
			case Look::Page: DrawPage(scene); break;
			case Look::Row:
			case Look::Row2: DrawRow(scene); break;
			case Look::Screens:
			case Look::Screens2: DrawScreens(scene); break;
			case Look::Slot: DrawSlot(scene); break;
			default: DrawSheet(scene); break;
			}
			if (ps5festive::s_on)
				DrawLights(canvas, (float)ImGui::GetTime());
		}

		// Where what goes beside the list is drawn (the Buttons' controller, the remote screen's code), which are laid
		// out for the right of Classic's sheet: a canvas that puts them, as large as fits, where the design has room.
		// from: what of that layout has to be seen
		Canvas Beside(const Canvas& canvas, float x, float y, float width, float height) const
		{
			const Place to = BesideOf(m_look);
			if (to.width <= 0)
				return canvas;
			const float k = std::min({1.0f, to.width / width, to.height / height});
			const ImVec2 at = canvas.At(to.x + (to.width - width * k) / 2, to.y + (to.height - height * k) / 2);
			const float s = canvas.scale * k;
			return {canvas.draw, s, {at.x - x * s, at.y - y * s}, canvas.colours};
		}

	private:
		struct Place
		{
			float x = 0, y = 0, width = 0, height = 0;
		};
		// a frame's: what Draw was given
		struct Scene
		{
			const Canvas& canvas;
			const Fonts& fonts;
			const Header& header;
			const std::vector<Row>& rows;
			const std::vector<Tile>& tiles;
			const std::vector<std::pair<const char*, std::string>>& hints;
		};
		// where a design has the list: its column, the part of it seen, a row's height and the step to the next
		struct Frame
		{
			float x, width, top, bottom;
			float height = kRowHeight, pitch = kPitch;
		};
		// and how it draws a row in focus
		enum class FocusStyle
		{
			Card,	// the list on a card, a tint of the side's colour inside an edge of it (Classic, the launcher's Settings)
			Pill,	// filled in the words' colour, its words dark (Orbit's Play)
			Tile,	// each row a tile of glass, the one in focus framed in the side's colour (the page)
			Ring,	// a ring in the side's colour, a little apart (the row)
			Button, // filled in the side's colour (the two screens)
			Lamp,	// a lamp lit at its left, on a lighter strip (the machine)
		};

		static Frame FrameOf(Look look, bool tiles)
		{
			switch (look)
			{
			case Look::Orbit: return {696, 520, 262, 862};
			case Look::Page: return {300, 620, 330, 780, 58, 66};
			case Look::Row:
			case Look::Row2: return {824, 952, 190, 700, 60, 64};
			case Look::Screens:
			case Look::Screens2: return {604, 724, 508, 862, 50, 54};
			case Look::Slot: return {140, 600, 568, 900, 52, 56};
			default: return {kInsetX, kInnerWidth, tiles ? kTilesTop + kTileHeight + 24 : kTilesTop + 8, kListBottom};
			}
		}
		// Whether a design has the quick actions under the list (a dock, a row of buttons, the second screen's foot)
		static bool TilesUnder(Look look)
		{
			return look == Look::Page || look == Look::Row || look == Look::Row2 || look == Look::Screens || look == Look::Screens2;
		}
		static Place BesideOf(Look look)
		{
			switch (look)
			{
			case Look::Orbit: return {1236, 262, 660, 600};
			case Look::Page: return {984, 324, 652, 460};
			case Look::Row:
			case Look::Row2: return {96, 176, 680, 540};
			case Look::Screens: return {532, 48, 856, 404};
			case Look::Screens2: return {584, 48, 752, 404};
			case Look::Slot: return {840, 130, 1000, 820};
			default: return {};
			}
		}

		// The rows, scrolled so the focused one is in view, the focus gliding from one to the next
		void DrawRows(const Scene& scene, const Frame& frame, FocusStyle kind) const
		{
			const Canvas& canvas = scene.canvas;
			const Fonts& fonts = scene.fonts;
			const Palette& c = canvas.colours;
			ImDrawList* draw = canvas.draw;
			const float s = canvas.scale, corner = Corners();
			const float line = std::max(1.0f, s);
			const float dt = std::clamp(ImGui::GetIO().DeltaTime, 0.0f, 0.1f);
			const float kRow = frame.height;
			const bool lit = LightSheet() && Lightness(c.title) < 0.5f; // (a design that is dark on every theme stays so)
			const ImU32 track = lit ? Colour(0x0b1220, 0x2e) : Colour(0xffffff, 0x2e);
			auto box = [&](float x, float y, float w, float h, ImU32 colour, float radius) {
				draw->AddRectFilled(canvas.At(x, y), canvas.At(x + w, y + h), colour, radius * s);
			};
			if (kind == FocusStyle::Card)
				Grow(scene, dt);
			// the rows, scrolled so the focused one is in view
			const std::vector<Shown> shown = Visible(scene.rows, true);
			const int at = Focused(shown);
			const float listTop = frame.top, room = frame.bottom - frame.top;
			m_scrollShown += (m_scroll - m_scrollShown) * (m_ringValid ? 1.0f - std::exp(-16.0f * dt) : 1.0f);
			draw->PushClipRect(canvas.At(frame.x - 64, listTop - 8), canvas.At(frame.x + frame.width + 60, frame.bottom + 8), true);

			// the rows on cards, as the launcher's Settings has them: one for the list, another for what is set apart
			// (leaving the game), a hairline between two rows of the list
			for (int first = 0; kind == FocusStyle::Card && first < (int)shown.size();)
			{
				int last = first;
				while (last + 1 < (int)shown.size() && !shown[last + 1].row->apart)
					last++;
				const float top = listTop + shown[first].y - m_scrollShown - 6, bottom = listTop + shown[last].y + shown[last].height - m_scrollShown + 6;
				box(frame.x - 22, top, frame.width + 28, bottom - top, c.row, 20 * corner);
				draw->AddRect(canvas.At(frame.x - 22, top), canvas.At(frame.x + frame.width + 6, bottom), c.rowEdge, 20 * corner * s, 0, line);
				for (int i = first; i < last; i++)
					if (shown[i].depth == 0 && shown[i + 1].depth == 0 && (m_onTiles || (i != at && i + 1 != at)))
					{
						const float between = listTop + (shown[i].y + shown[i].height + shown[i + 1].y) / 2 - m_scrollShown;
						draw->AddLine(canvas.At(frame.x + 4, between), canvas.At(frame.x + frame.width - 10, between), c.line, line);
					}
				first = last + 1;
			}
			// the focus, gliding to the focused row
			if (kind == FocusStyle::Tile)
				for (const Shown& one : shown)
				{
					// every row a tile of glass
					const float y = listTop + one.y - m_scrollShown, indent = one.depth > 0 ? 28.0f : 0.0f;
					if (y + kRow < listTop - 8 || y > frame.bottom + 8)
						continue;
					box(frame.x - 16 + indent, y + 2, frame.width + 16 - indent, kRow, Colour(0x000000, 0x16), 16 * corner);
					box(frame.x - 16 + indent, y, frame.width + 16 - indent, kRow, c.row, 16 * corner);
				}
			if (!m_onTiles && !shown.empty())
			{
				const float indent = shown[at].depth > 0 ? 28.0f : 0.0f;
				const float targetX = frame.x - 16 + indent, targetY = listTop + shown[at].y - m_scrollShown;
				const float targetWidth = frame.width + 16 - indent;
				const float k = m_ringValid ? 1.0f - std::exp(-22.0f * dt) : 1.0f;
				m_ring[0] += (targetX - m_ring[0]) * k;
				m_ring[1] += (targetY - m_ring[1]) * k;
				m_ring[2] += (targetWidth - m_ring[2]) * k;
				m_ring[3] = shown[at].height;
				m_ringValid = true;
				const ImU32 tint = shown[at].row->apart ? c.bad : c.accent;
				DrawFocus(canvas, kind, tint);
			}
			else
				m_ringValid = false;
			const bool filled = kind == FocusStyle::Pill || kind == FocusStyle::Button; // the one in focus is on a solid colour

			// an open category's rows: a thin guide down their left, in place of a box each
			for (int i = 0; i < (int)shown.size(); i++)
				if (shown[i].depth > 0 && (i == 0 || shown[i - 1].depth == 0))
				{
					int last = i;
					while (last + 1 < (int)shown.size() && shown[last + 1].depth > 0)
						last++;
					const float top = listTop + shown[i].y - m_scrollShown + 8, bottom = listTop + shown[last].y + shown[last].height - m_scrollShown - 8;
					box(frame.x + 4, top, 2, bottom - top, Fade(c.accent, 0.45f), 1);
				}

			for (int i = 0; i < (int)shown.size(); i++)
			{
				const Row& row = *shown[i].row;
				const float y = listTop + shown[i].y - m_scrollShown;
				if (y + shown[i].height < listTop - 8 || y > frame.bottom + 8)
					continue;
				if (row.apart && kind != FocusStyle::Card) // (Classic's has a card of its own)
					draw->AddLine(canvas.At(frame.x, y - kApart / 2), canvas.At(frame.x + frame.width, y - kApart / 2), Alpha(c.wash, 0x14), line);
				const bool focused = !m_onTiles && i == at;
				const bool child = shown[i].depth > 0;
				const float indent = child ? 28.0f : 0.0f;
				const float x = frame.x + indent, width = frame.width - indent;
				ImFont* labelFont = child ? fonts.label : fonts.body;
				const float labelSize = child ? kLabel : kBody;
				if (kind == FocusStyle::Ring && i > 0 && !row.apart) // hairlines between the rows, as a settings page's
					draw->AddLine(canvas.At(x, y - (frame.pitch - kRow) / 2), canvas.At(x + width, y - (frame.pitch - kRow) / 2), Alpha(c.wash, 0x12), line);
				if (kind == FocusStyle::Lamp) // its lamp, lit in the side's colour in focus
				{
					const ImU32 lamp = row.apart ? c.bad : c.accent;
					if (focused)
						draw->AddCircleFilled(canvas.At(x, y + kRow / 2), 9 * s, Fade(lamp, 0.3f), 20);
					draw->AddCircleFilled(canvas.At(x, y + kRow / 2), 4.5f * s, focused ? lamp : Alpha(c.wash, 0x30), 16);
				}
				// on a solid focus, its words are in one colour that reads on it
				const ImU32 on = kind == FocusStyle::Button || (row.apart && kind == FocusStyle::Pill) ? (row.apart ? Colour(0x1a0505) : c.accentInk) : c.ink;
				const bool solid = filled && focused;
				const ImU32 labelColour = solid ? on : row.apart ? c.bad : focused ? c.title : child ? c.copy : c.text;
				const ImU32 quiet = solid ? Fade(on, 0.8f) : focused ? c.text : c.copy;
				const ImU32 mark = solid ? on : c.kicker;
				const bool category = !row.rows.empty();
				float right = x + width - 14;
				if (category)
				{
					canvas.Chevron(right - 4, y + kRow / 2, focused ? mark : c.faint, m_open == row.id ? Canvas::Point::Down : Canvas::Point::Right);
					right -= 28;
				}
				// what goes right of the label: a hold's ring, a slider, the value
				float valueLeft = right;
				if (row.hold && focused)
				{
					const float ringRadius = 11;
					canvas.HoldRing(right - ringRadius, y + kRow / 2, ringRadius, m_holdProgress, solid ? on : row.apart ? c.bad : c.accent);
					right -= ringRadius * 2 + 12;
					canvas.Button(right - 9, y + kRow / 2, "cross", quiet);
					right -= 28;
					// tr: beside a row held to confirm: hold Cross
					const char* hold = ps5lang::Tr("Hold");
					valueLeft = right - canvas.TextFit(fonts.label, kLabel, right, y + (kRow - 28) / 2, quiet, hold, 140, Canvas::Align::Right);
				}
				else if (row.setting && (row.value == ps5lang::Tr("On") || row.value == ps5lang::Tr("Off")))
				{
					// an on or off setting: a switch, as the launcher's (Shell::DrawToggle's: a 64 by 36 track, its thumb
					// 28, here at the menus' row height); in a focus of the side's colour, in the ink on it
					const bool flipped = row.value == ps5lang::Tr("On"), inked = solid && kind == FocusStyle::Button;
					const float w = 58, h = 32, left = right - w, top = y + (kRow - h) / 2;
					box(left, top, w, h, flipped ? (inked ? on : c.accent) : solid ? Fade(on, 0.28f) : track, h / 2);
					if (CurrentAccess().contrast)
						draw->AddRect(canvas.At(left, top), canvas.At(left + w, top + h), solid ? on : flipped ? Fade(c.accent, 0.9f) : c.focusEdge, h / 2 * s, 0, line);
					const float knobX = flipped ? left + w - h / 2 : left + h / 2;
					draw->AddCircleFilled(canvas.At(knobX, top + h / 2), (h / 2 - 4) * s,
						flipped ? (inked ? c.accent : Colour(0xffffff)) : lit || solid ? Colour(0xffffff) : focused ? Colour(0xd8dde6) : Colour(0xb4bac6), 24);
					valueLeft = left - 12;
				}
				else if (!row.value.empty())
				{
					const bool arrows = focused && row.setting;
					if (arrows)
					{
						canvas.Chevron(right - 4, y + kRow / 2, mark);
						right -= 22;
					}
					const float labelRoom = canvas.Width(labelFont, labelSize, row.label) + 36;
					if (row.slider >= 0)
					{
						// the slider, as the launcher's: its track at the right, filled in the side's colour to a white knob,
						// the value before it
						const float trackRight = right - 8, trackLeft = trackRight - 150, middle = y + kRow / 2;
						const float knob = trackLeft + (trackRight - trackLeft) * std::clamp(row.slider, 0.0f, 1.0f);
						box(trackLeft, middle - 3, trackRight - trackLeft, 6, solid ? Fade(on, 0.25f) : track, 3);
						box(trackLeft, middle - 3, knob - trackLeft, 6, solid ? on : c.accent, 3);
						draw->AddCircleFilled(canvas.At(knob, middle), 11 * s, solid ? on : Colour(0xffffff), 24);
						if (!solid && (lit || CurrentAccess().contrast))
							draw->AddCircle(canvas.At(knob, middle), 11 * s, c.focusEdge, 24, line);
						right = trackLeft - 16;
					}
					// the value has what the label leaves it, and at least a third of the row
					const float valueRoom = std::max(width * (row.slider >= 0 ? 0.16f : 0.34f), right - x - 20 - labelRoom);
					valueLeft = right - canvas.TextFit(fonts.label, kLabel, right, y + (kRow - 28) / 2, quiet, row.value, valueRoom,
											Canvas::Align::Right);
					if (arrows)
					{
						canvas.Chevron(valueLeft - 14, y + kRow / 2, mark, Canvas::Point::Left);
						valueLeft -= 26;
					}
				}
				canvas.TextFit(labelFont, labelSize, x + 20, y + (child ? (kRow - 28) / 2 : (kRow - 32) / 2), labelColour, row.label, std::max(80.0f, valueLeft - x - 40));
				// Classic's: its help under the label while it is focused, rising in (and the row it left, going)
				const float mix = kind != FocusStyle::Card ? 0.0f : row.id == m_grow ? m_growMix : row.id == m_shrink ? m_shrinkMix : 0.0f;
				if (mix > 0.02f && !row.help.empty())
					canvas.TextLines(fonts.caption, kCaption, x + 20, y + kRow - 8 + 6 * (1.0f - mix), Fade(row.apart ? c.bad : c.copy, mix * mix),
						row.help.substr(0, row.help.find('\n')), width - 40, 2);
			}
			draw->PopClipRect();
			// a scroll bar, when the list is longer than its place
			const float total = shown.empty() ? 0 : shown.back().y + shown.back().height;
			if (total > room)
			{
				const float barTop = listTop + room * m_scrollShown / total, barHeight = room * room / total;
				box(frame.x + frame.width + (kind == FocusStyle::Card ? 48 : 14), barTop, 3, barHeight, Alpha(c.wash, 0x40), 1.5f);
			}
		}

		void DrawFocus(const Canvas& canvas, FocusStyle kind, ImU32 tint) const
		{
			const Palette& c = canvas.colours;
			ImDrawList* draw = canvas.draw;
			const float s = canvas.scale, corner = Corners(), line = std::max(1.0f, s);
			const float x = m_ring[0], y = m_ring[1], w = m_ring[2], h = m_ring[3];
			auto fill = [&](float out, ImU32 colour, float radius) {
				draw->AddRectFilled(canvas.At(x - out, y - out), canvas.At(x + w + out, y + h + out), colour, radius * s);
			};
			auto ring = [&](float out, ImU32 colour, float radius, float width) {
				draw->AddRect(canvas.At(x - out, y - out), canvas.At(x + w + out, y + h + out), colour, radius * s, 0, width * s);
			};
			switch (kind)
			{
			case FocusStyle::Pill:
				fill(5, Fade(tint, 0.35f), h / 2 + 5);
				fill(0, tint == c.bad ? c.bad : c.title, h / 2);
				break;
			case FocusStyle::Tile:
				fill(9, Fade(tint, 0.18f), 25 * corner);
				fill(0, c.focus, 16 * corner);
				ring(1.5f, tint, 17.5f * corner, 4);
				break;
			case FocusStyle::Ring:
			{
				const float breath = Breath();
				fill(0, Fade(tint, 0.1f), 6 * corner);
				ring(5, Fade(tint, breath), 10 * corner, 4);
				ring(9, Fade(tint, 0.22f * breath), 14 * corner, 4);
				break;
			}
			case FocusStyle::Button:
				fill(0, tint, 12 * corner);
				draw->AddRectFilledMultiColor(canvas.At(x + 12 * corner, y + 1), canvas.At(x + w - 12 * corner, y + h / 2), Colour(0xffffff, 0x38), Colour(0xffffff, 0x38),
					Colour(0xffffff, 0), Colour(0xffffff, 0));
				break;
			case FocusStyle::Lamp:
				fill(0, Alpha(c.wash, 0x16), 10 * corner);
				if (CurrentAccess().contrast)
					ring(0, tint, 10 * corner, 3 * line / s);
				break;
			default:
				fill(0, Fade(tint, LightSheet() ? 0.12f : 0.17f), 14 * corner);
				ring(0, Fade(tint, 0.9f), 14 * corner, (CurrentAccess().contrast ? 3.0f : 2.0f) * line / s);
				break;
			}
		}

		// How bright a ring that breathes is; still with Reduce motion
		static float Breath()
		{
			return CurrentAccess().still ? 1.0f : 0.75f + 0.25f * std::sin((float)ImGui::GetTime() * 4.2f);
		}

		// Classic's focused row's help rises in under its label, as the launcher's rows have it: the row grows to hold it
		// (one line or two, as measured here) and the one the focus left shrinks back, both gliding (at once with
		// Reduce motion)
		void Grow(const Scene& scene, float dt) const
		{
			const std::string described = m_onTiles ? std::string() : m_focus;
			if (described != m_grow)
			{
				m_shrink = m_grow;
				m_shrinkMix = m_growMix;
				m_grow = described;
				m_growMix = 0;
			}
			const float glide = CurrentAccess().still ? 1.0f : 1.0f - std::exp(-14.0f * dt);
			m_growMix += (1.0f - m_growMix) * glide;
			m_shrinkMix -= m_shrinkMix * glide;
			auto measure = [&](const Row& row, float indent) {
				if (row.help.empty())
					return;
				const std::string first = row.help.substr(0, row.help.find('\n'));
				m_described[row.id] = scene.canvas.Width(scene.fonts.caption, kCaption, first) > kInnerWidth - indent - 40 ? kDescribedLines : kDescribedLine;
			};
			for (const Row& row : scene.rows)
			{
				measure(row, 0);
				if (m_open == row.id)
					for (const Row& child : row.rows)
						measure(child, 28);
			}
		}

		// The help of what has the focus: its first paragraph
		std::string HelpOf(const Scene& scene) const
		{
			const std::vector<Row>& rows = scene.rows;
			const std::vector<Tile>& tiles = scene.tiles;
			const std::vector<Shown> shown = Visible(rows);
			std::string help;
			if (!m_onTiles && !shown.empty())
				help = shown[Focused(shown)].row->help;
			else if (m_onTiles && !tiles.empty())
			{
				const Tile& tile = tiles[std::clamp(m_tile, 0, (int)tiles.size() - 1)];
				help = tile.help;
				for (const Row& row : rows)
				{
					if (row.id == tile.id && help.empty())
						help = row.help;
					for (const Row& child : row.rows)
						if (child.id == tile.id && help.empty())
							help = child.help;
				}
				if (help.empty() && tile.hold)
					help = ps5lang::Tr("Hold Cross until the ring fills.");
			}
			return help.substr(0, help.find('\n'));
		}

		// And its name and value
		std::pair<std::string, std::string> FocusWords(const Scene& scene) const
		{
			if (m_onTiles && !scene.tiles.empty())
			{
				const Tile& tile = scene.tiles[std::clamp(m_tile, 0, (int)scene.tiles.size() - 1)];
				return {tile.label, tile.caption};
			}
			const std::vector<Shown> shown = Visible(scene.rows);
			if (shown.empty())
				return {};
			const Row& row = *shown[Focused(shown)].row;
			return {row.label, row.value};
		}

		// The hints from x, in as much width as they have
		void DrawHints(const Scene& scene, float x, float y, float width) const
		{
			const float size = scene.canvas.HintsSize(scene.fonts.label, scene.hints, width);
			for (const auto& [button, label] : scene.hints)
				x = scene.canvas.Hint(scene.fonts.label, x, y, button, label, size);
		}

		// The Buttons category open: the DualSense beside the list, each control with the console's button it presses,
		// the focused one's lit (Porpoise X's Customize Buttons, in the menu's look). Whether it was drawn
		bool DrawButtons(const Scene& scene) const
		{
			for (const Row& row : scene.rows)
				if (row.id == "buttons" && m_open == "buttons" && !scene.header.beside)
				{
					const bool words = m_look != Look::Screens && m_look != Look::Screens2;
					DrawPad(Beside(scene.canvas, 850, words ? 130.0f : 306.0f, 920, words ? 730.0f : 540.0f), scene.fonts, scene.header, row,
						m_onTiles ? std::string() : m_focus, words);
					return true;
				}
			return false;
		}

		// Classic's: the sheet, at the screen's left edge whatever its shape is (a PC's window)
		void DrawSheet(const Scene& whole) const
		{
			const Canvas canvas{whole.canvas.draw, whole.canvas.scale, {0, whole.canvas.origin.y}, whole.canvas.colours};
			const Scene scene{canvas, whole.fonts, whole.header, whole.rows, whole.tiles, whole.hints};
			const Fonts& fonts = scene.fonts;
			const Header& header = scene.header;
			const std::vector<Tile>& tiles = scene.tiles;
			const float corner = Corners();
			const Palette& c = canvas.colours;
			ImDrawList* draw = canvas.draw;
			const float s = canvas.scale;
			const float line = std::max(1.0f, s);
			const ImGuiIO& io = ImGui::GetIO();
			auto box = [&](float x, float y, float w, float h, ImU32 colour, float radius) {
				draw->AddRectFilled(canvas.At(x, y), canvas.At(x + w, y + h), colour, radius * s);
			};

			// the game, dimmed by one quad: more on the left, under the sheet, than on the right
			const ImU32 heavy = Colour(0x04060c, 0xc8), light = Colour(0x04060c, 0x30);
			draw->AddRectFilledMultiColor({0, 0}, io.DisplaySize, heavy, light, light, heavy);
			// the sheet: glass, darker at its foot, the side's colour a glow in its top corner; its edge a
			// hairline with a soft shadow beyond it
			const ImVec2 sheetA{0, 0}, sheetB{canvas.At(kX + kWidth, 0).x, io.DisplaySize.y};
			draw->AddRectFilledMultiColor({0, sheetA.y}, sheetB, c.sheet, c.sheet, c.sheetFoot, c.sheetFoot);
			const float tinted = LightSheet() ? 0.06f : 0.11f;
			draw->AddRectFilledMultiColor({0, sheetA.y}, canvas.At(kX + kWidth, kY + 420), Fade(c.accent, tinted), Fade(c.accent, tinted),
				Fade(c.accent, 0.0f), Fade(c.accent, 0.0f));
			draw->AddRectFilledMultiColor({sheetB.x, sheetA.y}, {sheetB.x + 36 * s, sheetB.y}, Colour(0x000000, 0x50), Colour(0x000000, 0),
				Colour(0x000000, 0), Colour(0x000000, 0x50));
			draw->AddLine({sheetB.x, sheetA.y}, {sheetB.x, sheetB.y}, Fade(c.accent, 0.35f), line);

			// Playtendeux's name over it all, as at the launcher's top left
			canvas.Wordmark(header.wordmark, kInsetX, ps5festive::s_on ? 54 : 34, 26, c.title); // (under Christmas mode's lights)
			// the game: its cover (or a place for it), its name, its badges and facts
			constexpr float kCoverX = kInsetX, kCoverY = 72, kCoverBox = 124;
			float coverWidth = kCoverBox * 0.75f, coverHeight = kCoverBox;
			if (header.cover && header.coverWidth > 0 && header.coverHeight > 0)
			{
				const float fit = std::min(kCoverBox / header.coverWidth, kCoverBox / header.coverHeight);
				coverWidth = header.coverWidth * fit;
				coverHeight = header.coverHeight * fit;
				const ImVec2 a = canvas.At(kCoverX, kCoverY), b = canvas.At(kCoverX + coverWidth, kCoverY + coverHeight);
				for (int shadow = 3; shadow >= 1; shadow--) // a soft shadow under it
					draw->AddRectFilled({a.x - shadow * 2 * s, a.y + (4 + shadow * 3) * s}, {b.x + shadow * 2 * s, b.y + (8 + shadow * 4) * s},
						IM_COL32(0, 0, 0, 34), (12 * corner + shadow * 4) * s);
				draw->AddImageRounded(header.cover, a, b, {0, 0}, {1, 1}, IM_COL32_WHITE, 12 * corner * s);
				draw->AddRect(a, b, Alpha(c.wash, 0x26), 12 * corner * s, 0, line);
			}
			else
			{
				box(kCoverX, kCoverY, coverWidth, coverHeight, Alpha(c.wash, 0x0c), 12 * corner);
				canvas.Icon("resume", kCoverX + coverWidth / 2, kCoverY + coverHeight / 2, Alpha(c.wash, 0x30));
			}
			const float textX = kCoverX + coverWidth + 26, textWidth = kX + kWidth - 40 - textX;
			float chipX = textX;
			if (!header.system.empty())
				chipX = canvas.Chip(fonts.chip, chipX, kCoverY + 4, header.system, c.accent, Fade(c.accent, 0.16f), true);
			if (!header.status.empty())
				chipX = canvas.Chip(fonts.chip, chipX, kCoverY + 4, header.status, c.copy, Alpha(c.wash, 0x10));
			canvas.TextFit(fonts.heading, kHeading, textX, kCoverY + 46, c.title, header.title, textWidth);
			canvas.TextFit(fonts.caption, kCaption, textX, kCoverY + 92, c.faint, header.details, textWidth);

			// the quick actions: a round button each, its name and state under it; the focused one filled
			// in the side's colour
			if (!tiles.empty())
			{
				const float width = kInnerWidth / tiles.size();
				for (size_t i = 0; i < tiles.size(); i++)
				{
					const Tile& tile = tiles[i];
					const float cx = kInsetX + width * (i + 0.5f), cy = kTilesTop + 38, radius = 36;
					const bool focused = m_onTiles && (int)i == m_tile;
					if (focused)
					{
						draw->AddCircleFilled(canvas.At(cx, cy), (radius + 9) * s, Fade(c.accent, 0.16f), 48);
						draw->AddCircleFilled(canvas.At(cx, cy), radius * s, c.accent, 48);
					}
					else
					{
						draw->AddCircleFilled(canvas.At(cx, cy), radius * s, Alpha(c.wash, 0x10), 48);
						draw->AddCircle(canvas.At(cx, cy), radius * s, Alpha(c.wash, 0x14), 48, line);
					}
					canvas.Icon(tile.icon, cx, cy, focused ? c.accentInk : c.text);
					if (focused && tile.hold && m_holdProgress > 0)
						canvas.HoldRing(cx, cy, radius + 6, m_holdProgress, c.title);
					canvas.TextFit(fonts.caption, kCaption, cx, kTilesTop + 84, focused ? c.title : c.copy, tile.label, width - 8, Canvas::Align::Centre);
					if (!tile.caption.empty())
						canvas.TextFit(fonts.caption, kCaption - 3, cx, kTilesTop + 108, focused ? c.accent : c.faint, tile.caption, width - 8,
							Canvas::Align::Centre);
				}
			}

			DrawRows(scene, FrameOf(m_look, !tiles.empty()), FocusStyle::Card);

			// a quick action's help, on two lines at most, under the list: a little smaller, then cut, never clipped
			// mid-line (a row's is under its label)
			const std::string help = HelpOf(scene);
			if (m_onTiles && !help.empty())
				canvas.TextLines(fonts.caption, kCaption, kInsetX, kListBottom + 14, c.faint, help, kInnerWidth, 2);
			// the hints, under a hairline
			draw->AddLine(canvas.At(kInsetX, kFooter), canvas.At(kInsetX + kInnerWidth, kFooter), Alpha(c.wash, 0x14), line);
			DrawHints(scene, kInsetX, kFooter + 30, kInnerWidth);
			DrawButtons(whole);
		}

		// Orbit's and Console's (menu_designs.h)
		void DrawOrbit(const Scene& scene) const;
		void DrawPage(const Scene& scene) const;
		void DrawRow(const Scene& scene) const;
		void DrawScreens(const Scene& scene) const;
		void DrawSlot(const Scene& scene) const;

		// The DualSense on the game's side of the screen (Zacksly's drawing, as Porpoise X's Customize Buttons
		// has it), each set control with a chip of the console's button it presses, in a column beside it
		void DrawPad(const Canvas& canvas, const Fonts& fonts, const Header& header, const Row& category, const std::string& focus, bool words) const
		{
			const Palette& c = canvas.colours;
			ImDrawList* draw = canvas.draw;
			const float s = canvas.scale;
			const float line = std::max(1.5f, 2.2f * s);
			// over the dimmed game (Classic's, Orbit's, the machine's) it is light on every theme; on a design's own glass,
			// the theme's words' colour
			const bool over = m_look == Look::Classic || m_look == Look::Orbit || m_look == Look::Slot;
			const ImU32 ink = over ? Colour(0xf5f7fb) : c.title;
			// each input's place on the drawing, in its own 1400x900 units (Porpoise X's ui_app_controls.cpp), in
			// buttons_menu.h's kInput order
			static constexpr ImVec2 kSpots[] = {
				{0, 0},																	   // none
				{1035, 399}, {1114, 319}, {955, 319}, {1035, 240},						   // Cross, Circle, Square, Triangle
				{372, 140}, {1028, 140}, {366, 112}, {1034, 112},						   // L1, R1, L2, R2
				{525, 468}, {873, 468},													   // L3, R3
				{451, 198}, {949, 198},													   // Create, Options
				{363, 250}, {363, 388}, {299, 319}, {428, 319},							   // the D-pad: up, down, left, right
				{525, 415}, {525, 521}, {472, 468}, {578, 468},							   // the left stick's directions
				{873, 415}, {873, 521}, {820, 468}, {926, 468},							   // the right stick's
				{700, 233},																   // the touchpad
			};
			// the drawing, 640 wide, centred at x 1310 in the launcher's 1920x1080
			constexpr float kArtX = 990, kArtY = 372, kArtScale = 640.0f / 1400.0f;
			auto spot = [&](int input) { return ImVec2(kArtX + kSpots[input].x * kArtScale, kArtY + kSpots[input].y * kArtScale); };
			auto at = [&](float x, float y) { return canvas.At(x, y); };
			if (words)
			{
				canvas.Text(fonts.heading, kHeading, 960, 140, ink, ps5lang::Tr("Your controller"));
				canvas.TextFit(fonts.caption, kCaption, 960, 186, Fade(ink, 0.7f),
					ps5lang::Tr("Each button shows the console's button it presses."), 900);
			}
			if (header.pad)
				draw->AddImage(header.pad, at(kArtX, kArtY), at(kArtX + 640, kArtY + 900 * kArtScale), {0, 0}, {1, 1}, Fade(ink, 0.94f));
			else
			{
				// no drawing in this copy: the controller's outline, so the chips still have a place
				draw->AddRect(at(kArtX + 90, kArtY + 40), at(kArtX + 550, kArtY + 380), Fade(c.accent, 0.55f), 120 * s, 0, line);
				draw->AddRect(at(kArtX + 215, kArtY + 45), at(kArtX + 425, kArtY + 160), Fade(ink, 0.19f), 16 * s, 0, line);
			}

			// which input the focused row is, and whether the menu waits for a press (every control lit)
			int focused = -1;
			bool listening = false;
			for (const Row& row : category.rows)
			{
				if (row.id == focus)
					focused = row.pad;
				listening = listening || row.value == ps5lang::Tr("Press a button");
			}
			const float pulse = 0.75f + 0.25f * std::sin((float)ImGui::GetTime() * 5.0f);
			for (int i = 1; i < (int)std::size(kSpots); i++)
				if (listening || i == focused)
				{
					const ImVec2 p = spot(i);
					const float r = listening ? 18.0f : 24.0f;
					draw->AddCircleFilled(at(p.x, p.y), r * s, Fade(c.accent, (listening ? 0.30f : 0.55f) * pulse), 32);
					draw->AddCircle(at(p.x, p.y), r * s, Fade(c.accent, 0.9f), 32, line);
				}
			// each set control's chip: the left half's in a column left of the drawing, the right half's right of it,
			// the touchpad's above; in the order of their controls from the top, as near level with them as they fit
			struct Chip
			{
				const Row* row;
				ImVec2 from;
				float y;
				int side; // -1 left, 1 right, 0 above
			};
			std::vector<Chip> chips;
			for (const Row& row : category.rows)
				if (row.pad > 0 && row.pad < (int)std::size(kSpots) && row.id != "buttons-test") // the test lights a control, with no chip of its own
				{
					const ImVec2 p = spot(row.pad);
					const int side = row.pad == (int)std::size(kSpots) - 1 ? 0 : kSpots[row.pad].x < 700 ? -1 : 1;
					chips.push_back({&row, p, side == 0 ? kArtY - 46 : p.y, side});
				}
			std::stable_sort(chips.begin(), chips.end(), [](const Chip& a, const Chip& b) { return a.from.y < b.from.y; });
			constexpr float kGap = 42, kTop = 300, kBottom = 860;
			for (int side : {-1, 1})
			{
				std::vector<Chip*> column;
				for (Chip& chip : chips)
					if (chip.side == side)
						column.push_back(&chip);
				float next = kTop;
				for (Chip* chip : column)
					next = (chip->y = std::max(chip->y, next)) + kGap;
				// past the bottom: the column moved up, as far as its top allows
				if (!column.empty() && column.back()->y > kBottom)
				{
					float limit = kBottom;
					for (auto it = column.rbegin(); it != column.rend(); ++it, limit -= kGap)
						(*it)->y = std::min((*it)->y, limit);
				}
			}
			for (const Chip& chip : chips)
			{
				const bool on = chip.row->pad == focused;
				const std::string& label = chip.row->label;
				const float h = on ? 38 : 32, size = on ? 20 : 17;
				const float w = std::max(h, canvas.Measure(fonts.chip, size, label) + h * 0.8f);
				const float cx = chip.side < 0 ? kArtX - 30 - w / 2 : chip.side > 0 ? kArtX + 640 + 30 + w / 2 : chip.from.x;
				const float edgeX = chip.side < 0 ? cx + w / 2 : chip.side > 0 ? cx - w / 2 : cx;
				const float edgeY = chip.side == 0 ? chip.y + h / 2 : chip.y;
				draw->AddLine(at(chip.from.x, chip.from.y), at(edgeX, edgeY), Fade(on ? c.accent : ink, on ? 0.9f : 0.3f), std::max(1.0f, 1.4f * s));
				draw->AddCircleFilled(at(chip.from.x, chip.from.y), 4 * s, Fade(on ? c.accent : ink, on ? 1.0f : 0.6f), 12);
				draw->AddRectFilled(at(cx - w / 2, chip.y - h / 2), at(cx + w / 2, chip.y + h / 2), on ? c.accent : over ? Colour(0x1a2236, 0xf0) : Alpha(c.sheet, 0xff), h / 2 * s);
				draw->AddRect(at(cx - w / 2, chip.y - h / 2), at(cx + w / 2, chip.y + h / 2), on ? ink : Fade(c.accent, 0.6f),
					h / 2 * s, 0, std::max(1.0f, 1.4f * s));
				canvas.Text(fonts.chip, size, cx - canvas.Measure(fonts.chip, size, label) / 2, chip.y - size * 0.62f, on ? c.accentInk : ink,
					label);
			}
		}

		struct Shown
		{
			const Row* row;
			int depth;
			float y;	  // from the list's top
			float height; // with the help it shows (Classic's focused row's)
		};

		// Cross held on a row or quick action that asks for it: what it does once the ring is full
		Action Hold(const std::string& id, uint32_t pressed, uint32_t buttons, uint64_t nowUs)
		{
			if (pressed & ps5pad::kCross)
			{
				m_holding = id;
				m_holdStart = nowUs;
			}
			if (m_holding != id || !(buttons & ps5pad::kCross))
			{
				m_holding.clear();
				m_holdProgress = 0;
				return {};
			}
			m_holdProgress = (float)(nowUs - m_holdStart) / kHoldUs;
			if (m_holdProgress < 1.0f)
				return {};
			m_holding.clear(); // once: Cross is let go and pressed again before it counts again
			m_holdProgress = 0;
			return {id, 1, true};
		}

		// The rows as they are laid out: Classic's focused one grown for its help, as it will be (drawn: as it is now,
		// gliding)
		std::vector<Shown> Visible(const std::vector<Row>& rows, bool drawn = false) const
		{
			const Frame frame = FrameOf(m_look, true);
			auto grown = [&](const Row& row) {
				if (m_look != Look::Classic || row.help.empty())
					return 0.0f;
				const auto known = m_described.find(row.id);
				const float room = known != m_described.end() ? known->second : kDescribedLine;
				if (!drawn)
					return !m_onTiles && row.id == m_focus ? room : 0.0f;
				return room * (row.id == m_grow ? m_growMix : row.id == m_shrink ? m_shrinkMix : 0.0f);
			};
			std::vector<Shown> shown;
			float y = 0;
			auto add = [&](const Row& row, int depth) {
				const float height = frame.height + grown(row);
				shown.push_back({&row, depth, y, height});
				y += height + frame.pitch - frame.height;
			};
			for (const Row& row : rows)
			{
				if (row.apart && !shown.empty())
					y += kApart;
				add(row, 0);
				if (!row.rows.empty() && m_open == row.id)
					for (const Row& child : row.rows)
						add(child, 1);
			}
			return shown;
		}

		int Focused(const std::vector<Shown>& shown) const
		{
			for (int i = 0; i < (int)shown.size(); i++)
				if (shown[i].row->id == m_focus)
					return i;
			return 0;
		}

		void KeepInView(const std::vector<Shown>& shown)
		{
			if (shown.empty())
				return;
			const int at = Focused(shown);
			m_focus = shown[at].row->id;
			if (m_onTiles)
				return;
			const Frame frame = FrameOf(m_look, m_tilesShown);
			const float room = frame.bottom - frame.top, total = shown.back().y + shown.back().height;
			// the focused row with its help, and the one after it where there is one, in view
			const float top = shown[at].y - (at > 0 ? frame.pitch * 0.5f : 0.0f);
			const float bottom = shown[at].y + shown[at].height + (at + 1 < (int)shown.size() ? frame.pitch * 0.5f : 0.0f);
			if (top < m_scroll)
				m_scroll = top;
			if (bottom > m_scroll + room)
				m_scroll = bottom - room;
			m_scroll = std::clamp(m_scroll, 0.0f, std::max(0.0f, total - room));
		}

		Look m_look = Look::Classic; // the design it is drawn in, from when it opened
		std::string m_focus;  // the focused row's id
		std::string m_open;	  // the open category's id
		bool m_onTiles = true; // the focus is on the quick actions
		int m_tile = 0;
		std::string m_tileId;
		bool m_tilesShown = true;
		float m_scroll = 0;
		uint32_t m_held = ~0u;
		std::array<uint64_t, 4> m_repeatAt{};
		std::string m_holding; // the row or quick action Cross is held on
		uint64_t m_holdStart = 0;
		float m_holdProgress = 0;
		// what moves on a spring as it is drawn
		mutable float m_scrollShown = 0;
		mutable float m_ring[4] = {};
		mutable bool m_ringValid = false;
		// Classic's focused row's help risen in under its label (Grow): the row it is in growing, the one it left
		// shrinking, and each row's room for it as last measured (a line or two)
		mutable std::string m_grow, m_shrink;
		mutable float m_growMix = 1.0f, m_shrinkMix = 0.0f;
		mutable std::map<std::string, float> m_described;
		mutable float m_turn = 0; // Orbit's dial's turn, in quick actions
		mutable bool m_ringSeen = false;
	};
}

#include "menu_designs.h"
