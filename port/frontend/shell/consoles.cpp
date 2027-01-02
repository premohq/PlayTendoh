// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Each console's look: its controller (or the handheld that is its controller, or what stands for it: a Disk
// Card, a cabinet, a dish) drawn in a few rounded
// shapes, for its tile in the side switch and the mark at the top left, every console's in a ring; and the
// later consoles' backdrop motifs, each its own, as the first four sides have theirs (shell.cpp: bubbles,
// waves, pixels, bars in pairs). Its colour is its accent (AccentOf: ps5retro::kSystems' for the later ones).
#include "shell_internal.h"
#include <algorithm>
#include <cmath>

namespace ps5shell
{
	using namespace ui::tokens;

	namespace
	{
		constexpr float kTau = 6.2831853f;
		constexpr uint32_t kJoyConBlue = 0xfff5b800; // #00b8f5, the Switch's neon blue (DrawJoyCons)

		uint32_t FromRgb(uint32_t rgb) { return 0xff000000 | (rgb & 0xff) << 16 | (rgb & 0xff00) | (rgb >> 16 & 0xff); }

		// its colour as the mark shows it: the dark themes' (the mark's ground is dark on every theme)
		uint32_t Vivid(System side)
		{
			if (ps5retro::IsRetro((int)side))
				return FromRgb(ps5retro::Of((int)side).colour);
			return side == System::N3ds ? kN3dsDefault : side == System::Nds ? kNdsDefault :
				   (side == System::Switch || side == System::Switch2) ? kNxDefault : kWiiuDefault;
		}

		// the second colour a controller is drawn in: the Switches' other Joy-Con, the Game Boy's screen
		uint32_t Second(System side, uint32_t colour)
		{
			return side == System::Switch || side == System::Switch2 ? kJoyConBlue : ps5retro::Is((int)side, "gb") ? ui::Mix(colour, 0xffffffff, 0.5f) : colour;
		}
	}

	void DrawConsole(Canvas& canvas, System side, float cx, float cy, float s, uint32_t body, uint32_t cut, uint32_t second, const ui::Picture* icon)
	{
		if (icon && icon->texture)
		{
			// white on clear, square, the console about the drawing's width in it
			const float size = s * 1.06f;
			canvas.Image(icon->texture, {cx - size / 2, cy - size / 2, size, size}, 0, body);
			return;
		}
		// a shape by its centre, width and height, in the drawing's width (s)
		auto shape = [&](float x, float y, float w, float h, float r, uint32_t colour) {
			canvas.Rect({cx + (x - w / 2) * s, cy + (y - h / 2) * s, w * s, h * s}, r * s, colour);
		};
		auto cross = [&](float x, float y, float size) {
			shape(x, y, size, size * 0.34f, 0, cut);
			shape(x, y, size * 0.34f, size, 0, cut);
		};
		const std::string_view key = ps5retro::IsRetro((int)side) ? ps5retro::Of((int)side).key : "";
		if (side == System::WiiU)
		{
			// the GamePad: its screen between the two sticks
			shape(0, 0, 1.0f, 0.6f, 0.16f, body);
			shape(0, 0, 0.5f, 0.38f, 0.03f, cut);
			shape(-0.37f, -0.12f, 0.09f, 0.09f, 0.045f, cut);
			shape(0.37f, -0.12f, 0.09f, 0.09f, 0.045f, cut);
		}
		else if (side == System::Switch || side == System::Switch2)
		{
			// the two Joy-Con, each flat on the side that slides onto the console (the Switch 2's too, until
			// its icon, the Switch's squared, is on the GPU)
			shape(-0.25f, 0, 0.34f, 0.86f, 0.17f, second);
			shape(-0.16f, 0, 0.16f, 0.86f, 0, second);
			shape(0.25f, 0, 0.34f, 0.86f, 0.17f, body);
			shape(0.16f, 0, 0.16f, 0.86f, 0, body);
			shape(-0.25f, -0.16f, 0.12f, 0.12f, 0.06f, cut);
			shape(0.25f, 0.12f, 0.12f, 0.12f, 0.06f, cut);
		}
		else if (side == System::Nds || side == System::N3ds)
		{
			// open, its two screens: the 3DS's top one wider
			const bool n3ds = side == System::N3ds;
			shape(0, -0.24f, 0.72f, 0.44f, 0.08f, body);
			shape(0, -0.24f, n3ds ? 0.56f : 0.46f, 0.3f, 0.02f, cut);
			shape(0, 0.25f, 0.72f, 0.44f, 0.08f, body);
			shape(0, 0.24f, 0.38f, 0.28f, 0.02f, cut);
			if (n3ds)
				shape(-0.27f, 0.16f, 0.09f, 0.09f, 0.045f, cut);
		}
		else if (key == "gamecube")
		{
			// its body, the two grips under it, the stick and the big A
			shape(-0.3f, 0.14f, 0.28f, 0.5f, 0.14f, body);
			shape(0.3f, 0.14f, 0.28f, 0.5f, 0.14f, body);
			shape(0, -0.08f, 0.9f, 0.46f, 0.22f, body);
			shape(-0.22f, -0.1f, 0.13f, 0.13f, 0.065f, cut);
			shape(0.2f, -0.08f, 0.16f, 0.16f, 0.08f, cut);
		}
		else if (key == "wii")
		{
			// the Wii Remote, upright: its cross, A, 1 and 2
			shape(0, 0, 0.3f, 1.0f, 0.13f, body);
			cross(0, -0.3f, 0.15f);
			shape(0, -0.1f, 0.1f, 0.1f, 0.05f, cut);
			shape(0, 0.22f, 0.06f, 0.06f, 0.03f, cut);
			shape(0, 0.33f, 0.06f, 0.06f, 0.03f, cut);
		}
		else if (key == "n64")
		{
			// three handles, the stick on the middle one
			shape(0, -0.2f, 0.98f, 0.34f, 0.17f, body);
			shape(-0.36f, 0.12f, 0.24f, 0.5f, 0.12f, body);
			shape(0, 0.1f, 0.22f, 0.42f, 0.11f, body);
			shape(0.36f, 0.12f, 0.24f, 0.5f, 0.12f, body);
			shape(0, 0.06f, 0.09f, 0.09f, 0.045f, cut);
		}
		else if (key == "nes")
		{
			// a flat box with square corners: the cross, Select and Start, B and A
			shape(0, 0, 1.0f, 0.44f, 0.05f, body);
			cross(-0.27f, 0, 0.21f);
			shape(-0.02f, 0.05f, 0.1f, 0.04f, 0.02f, cut);
			shape(0.2f, 0.05f, 0.11f, 0.11f, 0.055f, cut);
			shape(0.35f, 0.05f, 0.11f, 0.11f, 0.055f, cut);
		}
		else if (key == "snes")
		{
			// rounded ends, the cross and the four buttons in a diamond
			shape(0, 0, 1.0f, 0.5f, 0.25f, body);
			cross(-0.27f, 0, 0.19f);
			for (const auto& [x, y] : {std::pair{0.3f, -0.09f}, {0.3f, 0.09f}, {0.21f, 0.0f}, {0.39f, 0.0f}})
				shape(x, y, 0.08f, 0.08f, 0.04f, cut);
		}
		else if (key == "gb" || key == "gbc")
		{
			// upright, its screen above the cross and the two buttons; the Game Boy's screen its green
			const bool gb = key == "gb";
			shape(0, 0, gb ? 0.66f : 0.6f, 1.0f, gb ? 0.07f : 0.1f, body);
			shape(0, -0.2f, gb ? 0.52f : 0.46f, 0.4f, 0.04f, cut);
			if (gb)
				shape(0, -0.2f, 0.34f, 0.28f, 0.01f, second);
			cross(-0.15f, 0.23f, 0.16f);
			shape(0.12f, 0.27f, 0.09f, 0.09f, 0.045f, cut);
			shape(0.21f, 0.2f, 0.09f, 0.09f, 0.045f, cut);
		}
		else if (key == "gba")
		{
			// wide, its screen between the cross and A and B
			shape(0, 0, 1.0f, 0.56f, 0.26f, body);
			shape(0, -0.01f, 0.42f, 0.34f, 0.03f, cut);
			cross(-0.33f, -0.02f, 0.13f);
			shape(0.31f, 0.02f, 0.08f, 0.08f, 0.04f, cut);
			shape(0.39f, -0.05f, 0.08f, 0.08f, 0.04f, cut);
		}
		else if (key == "vb")
		{
			// the visor and its two lenses, on its stand
			shape(0, 0.18f, 0.1f, 0.32f, 0, body);
			shape(0, 0.39f, 0.62f, 0.08f, 0.04f, body);
			shape(0, -0.15f, 1.0f, 0.4f, 0.12f, body);
			shape(-0.22f, -0.15f, 0.28f, 0.18f, 0.07f, cut);
			shape(0.22f, -0.15f, 0.28f, 0.18f, 0.07f, cut);
		}
		else if (key == "pokemini")
		{
			// small and nearly square, its screen and A
			shape(0, 0, 0.74f, 0.62f, 0.14f, body);
			shape(0, -0.06f, 0.44f, 0.3f, 0.03f, cut);
			shape(0.24f, 0.17f, 0.08f, 0.08f, 0.04f, cut);
		}
		else if (key == "fds")
		{
			// the Disk Card: its label, and the window its disk shows through
			shape(0, 0, 0.8f, 0.98f, 0.05f, body);
			shape(0, -0.26f, 0.6f, 0.34f, 0.03f, cut);
			shape(0, 0.24f, 0.24f, 0.34f, 0.03f, cut);
		}
		else if (key == "sgb")
		{
			// its cartridge, and the Game Boy's in the top of it
			shape(0, -0.34f, 0.4f, 0.34f, 0.04f, body);
			shape(0, -0.36f, 0.26f, 0.16f, 0.02f, cut);
			shape(0, 0.14f, 0.92f, 0.62f, 0.1f, body);
			shape(0, 0.17f, 0.6f, 0.32f, 0.03f, cut);
		}
		else if (key == "gw")
		{
			// one screen, a button either side of it, Game and Time above the right one
			shape(0, 0, 1.0f, 0.64f, 0.08f, body);
			shape(0, -0.02f, 0.5f, 0.42f, 0.02f, cut);
			shape(-0.38f, 0.14f, 0.13f, 0.13f, 0.065f, cut);
			shape(0.38f, 0.14f, 0.13f, 0.13f, 0.065f, cut);
			shape(0.33f, -0.2f, 0.08f, 0.04f, 0.02f, cut);
			shape(0.43f, -0.2f, 0.08f, 0.04f, 0.02f, cut);
		}
		else if (key == "satellaview")
		{
			// a dish turned to the sky, on its stand
			shape(-0.06f, 0.4f, 0.1f, 0.16f, 0, body);
			shape(-0.06f, 0.47f, 0.5f, 0.08f, 0.04f, body);
			shape(-0.06f, -0.04f, 0.74f, 0.74f, 0.37f, body);
			shape(0.06f, -0.16f, 0.62f, 0.62f, 0.31f, cut);
			canvas.Line(cx - 0.06f * s, cy - 0.04f * s, cx + 0.3f * s, cy - 0.36f * s, 0.07f * s, body);
			shape(0.32f, -0.38f, 0.13f, 0.13f, 0.065f, body);
		}
		else if (key == "vs")
		{
			// a cabinet: its marquee, screen, controls and coin slots
			shape(0, 0.04f, 0.62f, 0.92f, 0.06f, body);
			shape(0, -0.42f, 0.72f, 0.14f, 0.03f, body);
			shape(0, -0.14f, 0.46f, 0.32f, 0.03f, cut);
			shape(0, 0.12f, 0.52f, 0.06f, 0, cut);
			shape(-0.08f, 0.31f, 0.06f, 0.12f, 0.02f, cut);
			shape(0.08f, 0.31f, 0.06f, 0.12f, 0.02f, cut);
		}
		else if (key == "ique")
		{
			// the console that is a controller: its cross, buttons and stick
			shape(0, 0.12f, 0.42f, 0.5f, 0.18f, body);
			shape(0, -0.02f, 1.0f, 0.48f, 0.24f, body);
			cross(-0.3f, -0.04f, 0.16f);
			shape(0.26f, -0.08f, 0.09f, 0.09f, 0.045f, cut);
			shape(0.36f, 0.0f, 0.09f, 0.09f, 0.045f, cut);
			shape(0, 0.14f, 0.1f, 0.1f, 0.05f, cut);
		}
		else if (key == "n64dd")
		{
			// the drive the N64 sat on: a flat box, the disk's slot across its front and the eject button beside it
			shape(0, -0.2f, 0.74f, 0.16f, 0.05f, body);
			shape(0, 0.1f, 1.0f, 0.46f, 0.08f, body);
			shape(-0.1f, 0.06f, 0.6f, 0.1f, 0.05f, cut);
			shape(0.34f, 0.06f, 0.12f, 0.1f, 0.04f, cut);
		}
		else
		{
			// a system with no drawing of its own yet: a pad
			shape(0, 0, 0.9f, 0.46f, 0.23f, body);
			cross(-0.24f, 0, 0.18f);
			shape(0.22f, 0, 0.1f, 0.1f, 0.05f, cut);
		}
	}

	void DrawTimelineMark(Canvas& canvas, float cx, float cy, float s, uint32_t body, const uint32_t dots[3])
	{
		// the Timeline's ruler in little: its line with a year's tick at each end, and three consoles' dots
		// on stems of their own heights, as its ruler has them over the years
		auto shape = [&](float x, float y, float w, float h, float r, uint32_t colour) {
			canvas.Rect({cx + (x - w / 2) * s, cy + (y - h / 2) * s, w * s, h * s}, r * s, colour);
		};
		shape(0, 0.3f, 1.0f, 0.08f, 0.04f, body);
		shape(-0.46f, 0.36f, 0.06f, 0.2f, 0.03f, body);
		shape(0.46f, 0.36f, 0.06f, 0.2f, 0.03f, body);
		constexpr float kX[3] = {-0.27f, 0.02f, 0.3f}, kY[3] = {0.0f, -0.32f, -0.12f};
		for (int i = 0; i < 3; i++)
		{
			shape(kX[i], (kY[i] + 0.3f) / 2, 0.05f, 0.3f - kY[i], 0, body);
			shape(kX[i], kY[i], 0.24f, 0.24f, 0.12f, dots[i]);
		}
	}

	const ui::Picture* Shell::ConsoleIcon(System side, float size)
	{
		// RetroArch's XMB Monochrome icons (CC BY 4.0, tools/render-console-icons.py), at 192 and at 64 for
		// the marks drawn small (the layout's 1920 is the screen's 3840: under 48 wide is under 96 pixels);
		// the Switch 2's the Switch's with a raised 2, as a square is written; none for a side the set has
		// no icon of (the Super Game Boy, ...): its drawing stays
		std::string_view name = side == System::WiiU ? "wiiu" : side == System::Switch ? "switch" : side == System::Switch2 ? "switch2" :
								side == System::N3ds ? "3ds" : side == System::Nds ? "ds" : "";
		if (ps5retro::IsRetro((int)side))
			name = ps5retro::Of((int)side).key;
		static constexpr std::string_view kDrawn[] = {"sgb", "satellaview", "vs", "ique", "n64dd"};
		if (name.empty() || std::find(std::begin(kDrawn), std::end(kDrawn), name) != std::end(kDrawn) || m_consoleIcons.empty())
			return nullptr;
		const std::string path = m_consoleIcons + "/" + std::string(name);
		const ui::Picture& picture = m_images->Get(path + (size < 48 ? "-small.png" : ".png"));
		if (picture.texture)
			return &picture;
		// the other size's while this one is read (a controller growing in the bar passes 48 as it opens): never the
		// drawing, in its other colours, for a frame
		const ui::Picture& other = m_images->Get(path + (size < 48 ? ".png" : "-small.png"));
		return other.texture ? &other : nullptr;
	}

	void Shell::DrawMark(Canvas& canvas, float cx, float cy, float radius)
	{
		// a dark disc on every theme, every console's controller in a ring on it in the bar's order from
		// the top, and the open side's larger in the middle
		constexpr uint32_t kGround = 0xff2b1d16, kGroundLow = 0xff1d130e; // #161d2b, #0e131d
		const Box disc{cx - radius, cy - radius, radius * 2, radius * 2};
		canvas.LinearGradient(disc, radius, kGround, kGroundLow, cx, disc.y, cx, disc.Bottom());
		canvas.Ring(disc, radius, 1.5f, kGlassEdge);
		const auto second = Second;
		const float ring = radius * 0.7f;
		const float size = std::min(radius * 0.36f, 2 * ring * std::sin(kTau / 2 / kSides) * 0.95f);
		for (int i = 0; i < kSides; i++)
		{
			const System side = BarSide(i);
			const float angle = kTau * i / kSides - kTau / 4;
			const uint32_t colour = ui::Mix(ui::Mix(Vivid(side), kGroundLow, 0.25f), Vivid(side), FocusMix(FocusKey("the mark", (uint64_t)side), side == m_side));
			DrawConsole(canvas, side, cx + std::cos(angle) * ring, cy + std::sin(angle) * ring, size, colour, kGround, second(side, colour),
				ConsoleIcon(side, size));
		}
		auto middle = [&](System side, float shown) {
			canvas.PushAlpha(shown);
			DrawConsole(canvas, side, cx, cy, radius * 0.72f, Vivid(side), kGround, second(side, Vivid(side)), ConsoleIcon(side, radius * 0.72f));
			canvas.PopAlpha();
		};
		// the console left's gives way to the next one's
		const float mix = m_sideLeft ? m_sideMix.Value(m_now) : 1.0f;
		if (mix < 1)
			middle(*m_sideLeft, 1 - mix);
		middle(m_side, mix);
	}

	void Shell::DrawDial(Canvas& canvas)
	{
		// Orbit's dial: the mark, as large as the screen is tall, its middle off the left edge. Its
		// controllers (the sides shown, in the bar's order) stay upright as it turns, the open side's at
		// the pointer, at three o'clock; Playtendeux's logo in its middle is Home
		constexpr uint32_t kGround = 0xff2b1d16, kGroundLow = 0xff1d130e, kHub = 0xff231711; // #161d2b, #0e131d, #111723
		constexpr float cx = 90, cy = 540, radius = 500, ring = 350, hub = 238, kPointer = 72;
		// and the Timeline, a stop of its own after the last side (6.0)
		int order[kSides + 1];
		int shown = 0, open = 0;
		const int stop = StopShown();
		for (int i = 0; i < kSides; i++)
		{
			if (!SideShown(BarSide(i)))
				continue;
			if (i == stop)
				open = shown;
			order[shown++] = i;
		}
		if (stop == kTimelineBar)
			open = shown;
		order[shown++] = kTimelineBar;
		if (m_dialTurn < 0)
			m_dialTurn = (float)open;
		const float way = std::remainder((float)open - m_dialTurn, (float)shown); // the short way round
		m_dialTurn += way * (m_settings.ui.reduceMotion ? 1.0f : std::min(1.0f, m_dt * 7.0f));
		m_dialTurn = std::fmod(m_dialTurn + shown, (float)shown);

		// A disc with an edge: it stands off the picture behind on its shadow, its rim and its middle's catch the
		// open side's light, which falls on it from the pointer; the light glides to the next side's colour
		const bool plain = m_settings.ui.highContrast;
		// Home's light is white, as the Timeline's: every console's games are there
		const uint32_t wanted = m_orbitHome || stop == kTimelineBar ? 0xffffffff : Vivid(BarSide(stop)); // the one turned to's, at once
		m_dialLight = m_dialLight >> 24 ? ui::Mix(m_dialLight, wanted, m_settings.ui.reduceMotion ? 1.0f : std::min(1.0f, m_dt * 9.0f)) : wanted;
		const uint32_t light = m_dialLight;
		const Box disc{cx - radius, cy - radius, radius * 2, radius * 2};
		canvas.Shadow(disc, radius, 0, 70, 0x99000000);
		canvas.LinearGradient(disc, radius, kGround, kGroundLow, cx, disc.y, cx, disc.Bottom());
		if (!plain)
			canvas.RadialGradient(disc, radius, ui::SetAlpha(light, m_orbitHome ? 0.14f : 0.30f), ui::SetAlpha(light, 0), m_orbitHome ? cx : cx + ring + 60, cy, 430, 430);
		canvas.RingGradient(disc, radius, 3, ui::SetAlpha(ui::Mix(light, 0xffffffff, 0.35f), 0.95f), 0x1effffff, cx + radius, cy, cx + radius * 0.35f, cy);

		// its places, as a dial's marks: one a side along the rim
		const float step = kTau / shown;
		for (int k = 0; k < shown; k++)
		{
			const float off = std::remainder((float)k - m_dialTurn, (float)shown), angle = step * off;
			const float near = m_orbitHome ? 0.0f : std::max(0.0f, 1 - std::abs(off));
			const float x = cx + std::cos(angle) * (radius - 20), y = cy + std::sin(angle) * (radius - 20), r = 3;
			if (x > -r)
				canvas.Rect({x - r, y - r, r * 2, r * 2}, r, ui::WithAlpha(0x4dffffff, 1 - near)); // the pointer stands at its own
		}

		const float size = std::min(radius * 0.21f, 2 * ring * std::sin(kTau / 2 / std::max(shown, 3)) * 0.78f);
		// the one at the pointer has room about it: the rest keep clear of its ring however many there are
		const float push = std::clamp((kPointer + size * 0.5f + 16) / (step * ring) - 1, 0.0f, 0.8f);
		// on Home the dial rests, but for the console the game in focus is on
		const System played = m_orbitHome && !m_homeGames.empty() ? m_homeGames[std::clamp(m_homeIndex, 0, (int)m_homeGames.size() - 1)].side : m_side;
		for (int k = 0; k < shown; k++)
		{
			const float off = std::remainder((float)k - m_dialTurn, (float)shown), away = std::abs(off);
			const float angle = step * (off + std::copysign(push * std::min(away, 1.0f), off));
			const float x = cx + std::cos(angle) * ring, y = cy + std::sin(angle) * ring;
			if (x < -size || y < -size || y > 1080 + size)
				continue;
			// larger and in its own colour as it comes to the pointer; smaller and further into the disc's shade
			// the further it is from it
			const bool on = order[k] == kTimelineBar ? stop == kTimelineBar && !m_orbitHome : m_orbitHome ? BarSide(order[k]) == played : stop == order[k];
			const float lit = FocusMix(FocusKey("the dial's", (uint64_t)order[k]), on); // its colours glide in as the next's
			const float near = m_orbitHome ? 0.0f : std::max(0.0f, 1 - away);
			const float grown = size * (std::max(0.82f, 1.0f - 0.03f * away) + (m_orbitHome ? 0.12f * lit : 0.32f * near));
			const float shade = (1 - lit) * (plain ? 0.2f : m_orbitHome ? 0.55f : std::min(0.3f + 0.045f * away, 0.6f) * (1 - near));
			if (order[k] == kTimelineBar)
			{
				uint32_t dots[3];
				TimelineStopColours(dots);
				for (uint32_t& dot : dots)
					dot = ui::Mix(dot, kGroundLow, shade);
				DrawTimelineMark(canvas, x, y, grown * 0.95f, ui::Mix(0xffffffff, kGroundLow, std::max(shade, 0.45f * (1 - lit))), dots);
				continue;
			}
			const System side = BarSide(order[k]);
			const uint32_t colour = ui::Mix(Vivid(side), kGroundLow, shade);
			DrawConsole(canvas, side, x, y, grown, colour, kGround, Second(side, colour), ConsoleIcon(side, grown));
		}

		// the middle: raised, with Playtendeux's logo on it, Home's: Play over tendeux, as large as the part of it
		// on the screen holds. Away from Home it stands back a little
		const Box middle{cx - hub, cy - hub, hub * 2, hub * 2};
		canvas.Shadow(middle, hub, 10, 50, 0x8c000000);
		canvas.LinearGradient(middle, hub, ui::Mix(kHub, 0xffffffff, 0.06f), kHub, cx, middle.y, cx, middle.Bottom());
		const float home = FocusMix(FocusKey("the dial's middle"), m_orbitHome);
		if (!plain)
			canvas.RadialGradient(middle, hub, ui::SetAlpha(0xffffffff, 0.04f + 0.10f * home), 0x00ffffff, (cx + hub) / 2, cy, hub, hub);
		canvas.PushAlpha(plain ? 1.0f : 0.82f + 0.18f * home);
		DrawLogo(canvas, (cx + hub) / 2, cy, 276);
		canvas.PopAlpha();
		if (m_orbitHome)
		{
			canvas.Glow(middle, hub, 44, 0x59ffffff);
			canvas.Ring(middle, hub, 4, 0xffffffff);
		}
		else
		{
			canvas.RingGradient(middle, hub, 2, ui::SetAlpha(ui::Mix(light, 0xffffffff, 0.35f), 0.6f), 0x14ffffff, cx + hub, cy, cx + hub * 0.2f, cy);
			const Box pointer{cx + ring - kPointer, cy - kPointer, kPointer * 2, kPointer * 2};
			if (!plain)
				canvas.Rect(pointer, kPointer, ui::SetAlpha(light, 0.14f));
			canvas.Glow(pointer, kPointer, 44, ui::SetAlpha(light, 0.42f));
			canvas.Ring(pointer, kPointer, 4, light);
			canvas.Triangle(cx + ring + kPointer + 14, cy - 15, cx + ring + kPointer + 33, cy, cx + ring + kPointer + 14, cy + 15, light);
		}
	}

	float Shell::DrawWordmark(Canvas& canvas, float x, float centreY, float height, uint32_t colour)
	{
		// Playtendeux's name in the approved lettering: Play as the PlayStation logo has it, tendeux in Nu
		// Hanafudaya. Its look (the owner's, 1 December 2026): Play solid in the text's colour, as it always was
		// (white on the dark looks, ink on the light ones), tendeux in the consoles' colours, drawn as they are
		// (tools/render-presentation.py makes both pictures, the same size)
		const float width = height * 1065 / 226;
		const Box box{x, centreY - height / 2, width, height};
		const ui::Picture& play = m_images->Get(m_wordmark);
		if (play.texture)
			canvas.Image(play.texture, box, 0, colour);
		const ui::Picture& letters = m_images->Get(m_wordmarkColour);
		if (letters.texture)
			canvas.Image(letters.texture, box, 0, 0xffffffff);
		return width;
	}

	void Shell::DrawLogo(Canvas& canvas, float centreX, float centreY, float width)
	{
		// The name on two lines, for a round place (the dial's middle): Play over tendeux, both from the
		// wordmark's pictures (Play is their first 361 of 1065 across, tendeux from 369 on, 44 to 178 of 226 down),
		// tendeux as wide as the place and Play larger over it, as the wordmark has it
		constexpr float kWide = 1065, kTall = 226, kPlay = 361, kLeft = 369, kTop = 44, kBottom = 178;
		const float low = width / (kWide - kLeft), high = low * 1.5f;
		const float lowHeight = (kBottom - kTop) * low, highHeight = kTall * high;
		// (the y's tail comes down beside the t, so the two lines overlap by it)
		const float overlap = highHeight * 0.16f, top = centreY - (highHeight - overlap + lowHeight) / 2, x = centreX - width / 2;
		const Box play{x, top, kPlay * high, highHeight}, letters{x, top + highHeight - overlap, width, lowHeight};
		const ui::Picture& first = m_images->Get(m_wordmark);
		if (first.texture)
			canvas.Image(first.texture, play, 0, 0xffffffff, 0, 0, kPlay / kWide, 1);
		const ui::Picture& second = m_images->Get(m_wordmarkColour);
		if (second.texture)
			canvas.Image(second.texture, letters, 0, 0xffffffff, kLeft / kWide, kTop / kTall, 1, kBottom / kTall);
		DrawHat(canvas, play.x + play.w * 0.09f, play.y + play.h * 0.03f, play.w * 0.3f, -0.35f);
	}

	void Shell::DrawBareConsole(Canvas& canvas, System side, const Box& box, float open)
	{
		// a side in the bar's carousel (6.0): only its controller as the mark draws it, on the bar's own
		// ground; the open side's in its colour, the others in one quiet ink
		const uint32_t quiet = ui::Mix(kText, kInk1, 0.45f) | 0xff000000;
		const uint32_t colour = ui::Mix(quiet, LightGround() ? AccentOf(side) : Vivid(side), open); // a light ground's accents are darker
		const uint32_t cut = kInk1 | 0xff000000;
		DrawConsole(canvas, side, box.CentreX(), box.CentreY(), box.w, colour, cut, ui::Mix(quiet, Second(side, Vivid(side)), open), ConsoleIcon(side, box.w));
	}

	// -- the later consoles' motifs: each one's own, in its colour, on the bubbles' places and speeds ----------

	void Shell::DrawConsoleMotif(Canvas& canvas, float alpha)
	{
		const bool still = m_settings.ui.reduceMotion;
		const float t = still ? 0.0f : (float)(m_now - m_start);
		const uint32_t colour = Accent();
		const std::string_view key = ps5retro::Of(SideIndex()).key;
		// a place rising at its speed (times rate), back under the screen once it is above it
		auto rise = [&](Bubble& place, float rate, float margin) {
			if (still)
				return;
			place.y -= place.speed * rate * m_dt;
			if (place.y < -margin)
				place.y = 1080 + margin;
		};
		auto faint = [&](const Bubble& place, float strength) { return std::min(1.0f, place.alpha * 1.6f) * strength * alpha; };
		if (key == "gamecube")
		{
			// cubes, edges drawn, rising slowly: the console's own shape
			for (size_t i = 0; i < m_bubbles.size(); i += 4)
			{
				Bubble& place = m_bubbles[i];
				const float a = 12 + place.radius * 0.9f;
				rise(place, 0.5f, a * 2);
				const float x = place.x, y = place.y, w = a * 0.866f;
				const uint32_t edge = ui::SetAlpha(colour, faint(place, 0.6f));
				const float px[6] = {x, x + w, x + w, x, x - w, x - w}, py[6] = {y - a, y - a / 2, y + a / 2, y + a, y + a / 2, y - a / 2};
				for (int k = 0; k < 6; k++)
					canvas.Line(px[k], py[k], px[(k + 1) % 6], py[(k + 1) % 6], 2.5f, edge);
				canvas.Line(x, y, px[1], py[1], 2.5f, edge);
				canvas.Line(x, y, px[5], py[5], 2.5f, edge);
				canvas.Line(x, y, px[3], py[3], 2.5f, edge);
				canvas.Triangle(px[0], py[0], px[1], py[1], x, y, ui::SetAlpha(colour, faint(place, 0.18f)));
				canvas.Triangle(px[0], py[0], x, y, px[5], py[5], ui::SetAlpha(colour, faint(place, 0.18f)));
			}
		}
		else if (key == "wii")
		{
			// rings spreading slowly from still points, as the Wii Menu's calm
			const uint32_t light = ui::Mix(colour, 0xffffffff, 0.4f);
			for (size_t i = 0; i < m_bubbles.size(); i += 6)
			{
				const Bubble& place = m_bubbles[i];
				const float period = 6 + place.radius * 0.12f;
				for (float offset : {0.0f, 0.5f})
				{
					const float f = still ? 0.3f + offset : std::fmod(t / period + i * 0.37f + offset, 1.0f);
					const float r = 14 + f * (90 + place.radius * 3);
					canvas.Ring({place.x - r, place.y - r, r * 2, r * 2}, r, 2.5f, ui::SetAlpha(light, faint(place, 0.95f) * (1 - f)));
				}
			}
		}
		else if (key == "n64")
		{
			// triangles turning slowly as they rise: the first polygons at home
			for (size_t i = 0; i < m_bubbles.size(); i += 3)
			{
				Bubble& place = m_bubbles[i];
				const float a = 10 + place.radius * 0.8f;
				rise(place, 0.6f, a * 2);
				const float turn = t * (place.drift > 0 ? 0.3f : -0.3f) + i;
				float x[3], y[3];
				for (int k = 0; k < 3; k++)
				{
					x[k] = place.x + std::cos(turn + k * kTau / 3) * a;
					y[k] = place.y + std::sin(turn + k * kTau / 3) * a;
				}
				const uint32_t fill = i % 9 == 0 ? ui::Mix(colour, 0xffffffff, 0.5f) : colour;
				canvas.Triangle(x[0], y[0], x[1], y[1], x[2], y[2], ui::SetAlpha(fill, faint(place, 0.5f)));
			}
		}
		else if (key == "snes")
		{
			// the four buttons in their diamond and their colours, rising
			static constexpr uint32_t kButtons[4] = {0xffd86240, 0xff3f33e5, 0xff30c3f2, 0xff5aae2f}; // X blue, A red, B yellow, Y green
			for (size_t i = 0; i < m_bubbles.size(); i += 5)
			{
				Bubble& place = m_bubbles[i];
				const float u = 4 + place.radius * 0.3f;
				rise(place, 0.55f, u * 4);
				const float dx[4] = {0, 1.6f, 0, -1.6f}, dy[4] = {-1.6f, 0, 1.6f, 0};
				for (int k = 0; k < 4; k++)
				{
					const float x = place.x + dx[k] * u, y = place.y + dy[k] * u;
					canvas.Rect({x - u, y - u, u * 2, u * 2}, u, ui::SetAlpha(kButtons[k], faint(place, 0.55f)));
				}
			}
		}
		else if (key == "nes")
		{
			// the pad's cross rising, and a television's lines across the picture
			for (size_t i = 0; i < m_bubbles.size(); i += 3)
			{
				Bubble& place = m_bubbles[i];
				const float a = 10 + place.radius * 0.9f;
				rise(place, 0.65f, a);
				const uint32_t fill = ui::SetAlpha(colour, faint(place, 0.5f));
				canvas.Rect({place.x - a / 2, place.y - a / 6, a, a / 3}, 0, fill);
				canvas.Rect({place.x - a / 6, place.y - a / 2, a / 3, a / 6 * 2}, 0, fill);
				canvas.Rect({place.x - a / 6, place.y + a / 6, a / 3, a / 6 * 2}, 0, fill);
			}
			for (float y = 0; y < 1080; y += 6)
				canvas.Rect({0, y, 1920, 2}, 0, ui::SetAlpha(0xff000000, 0.035f * alpha));
		}
		else if (key == "gba")
		{
			// streaks of light gliding up and across, as its start's sweep
			const float dx = std::cos(-0.35f), dy = std::sin(-0.35f);
			for (size_t i = 0; i < m_bubbles.size(); i += 5)
			{
				Bubble& place = m_bubbles[i];
				const float length = 140 + place.radius * 7;
				if (!still)
				{
					place.x += place.speed * 1.2f * m_dt;
					place.y -= place.speed * 0.42f * m_dt;
					// its tail off the screen: back in at the other side
					if (place.x - dx * length > 1920)
						place.x -= 1920 + dx * length;
					if (place.y - dy * length < 0)
						place.y += 1080 - dy * length;
				}
				const float width = 2 + place.radius * 0.1f;
				for (int k = 0; k < 3; k++)
				{
					const float from = length * k / 3, to = length * (k + 1) / 3;
					canvas.Line(place.x - dx * from, place.y - dy * from, place.x - dx * to, place.y - dy * to, width,
						ui::SetAlpha(ui::Mix(colour, 0xffffffff, 0.3f), faint(place, 0.95f) * (1 - k / 3.0f)));
				}
			}
		}
		else if (key == "gbc")
		{
			// small pixels in its shells' colours, rising
			static constexpr uint32_t kShells[5] = {0xff7b44e8, 0xffc94f7a, 0xff2ad1a8, 0xff32d1f7, 0xffb5b92b}; // berry, grape, kiwi, dandelion, teal
			for (size_t i = 0; i < m_bubbles.size(); i += 2)
			{
				Bubble& place = m_bubbles[i];
				const float size = 8 + place.radius * 0.5f;
				rise(place, 0.8f, size);
				canvas.Rect({place.x - size / 2, place.y - size / 2, size, size}, size * 0.18f, ui::SetAlpha(kShells[i / 2 % 5], faint(place, 0.8f)));
			}
		}
		else if (key == "gb")
		{
			// its screen's dot matrix, a slow shimmer through its four shades
			constexpr float kCell = 54, kDot = 40;
			for (int row = 0; row * kCell < 1080; row++)
				for (int column = 0; column * kCell < 1920; column++)
				{
					if ((column * 7 + row * 13) % 3)
						continue;
					const float shade = std::floor((std::sin(t * 0.4f + (column + row) * 0.35f) + 1) * 1.99f); // 0 to 3
					canvas.Rect({column * kCell + (kCell - kDot) / 2, row * kCell + (kCell - kDot) / 2, kDot, kDot}, 4,
						ui::SetAlpha(colour, (0.03f + 0.03f * shade) * alpha));
				}
		}
		else if (key == "vb")
		{
			// its red lines on black: a floor of lines running to the horizon, coming closer
			const float horizon = 560, centre = 960;
			const uint32_t line = ui::SetAlpha(colour, 0.16f * alpha);
			const float scroll = still ? 0.0f : std::fmod(t * 0.5f, 1.0f);
			for (int k = 1; k <= 16; k++)
			{
				const float z = k - scroll;
				const float y = horizon + 420 / z;
				if (y < 1080 && z > 0.05f)
					canvas.Line(0, y, 1920, y, 2, ui::SetAlpha(colour, 0.16f * alpha * std::min(1.0f, (y - horizon) / 120)));
			}
			for (int j = -9; j <= 9; j++)
				canvas.Line(centre, horizon, centre + j * 520, 1080 + 260, 2, line);
			canvas.Line(0, horizon, 1920, horizon, 2, ui::SetAlpha(colour, 0.24f * alpha));
		}
		else if (key == "pokemini")
		{
			// little bolts rising, each with a bounce of its own
			for (size_t i = 0; i < m_bubbles.size(); i += 5)
			{
				Bubble& place = m_bubbles[i];
				const float a = 9 + place.radius * 0.6f;
				rise(place, 0.6f, a * 2);
				const float x = place.x, y = place.y + (still ? 0 : std::sin(t * 3 + i) * 4);
				const float px[4] = {x - 0.25f * a, x + 0.18f * a, x - 0.12f * a, x + 0.25f * a}, py[4] = {y - a, y - 0.08f * a, y + 0.06f * a, y + a};
				for (int k = 0; k < 3; k++)
					canvas.Line(px[k], py[k], px[k + 1], py[k + 1], a * 0.22f, ui::SetAlpha(colour, faint(place, 0.9f)));
			}
		}
		else if (key == "fds")
		{
			// Disk Cards rising, their labels along the top
			for (size_t i = 0; i < m_bubbles.size(); i += 4)
			{
				Bubble& place = m_bubbles[i];
				const float w = 14 + place.radius * 0.9f, h = w * 1.22f;
				rise(place, 0.5f, h);
				const Box card{place.x - w / 2, place.y - h / 2, w, h};
				canvas.Ring(card, w * 0.08f, 2.5f, ui::SetAlpha(colour, faint(place, 0.6f)));
				canvas.Rect({card.x + w * 0.16f, card.y + h * 0.1f, w * 0.68f, h * 0.3f}, w * 0.04f, ui::SetAlpha(colour, faint(place, 0.35f)));
			}
		}
		else if (key == "sgb")
		{
			// a border round the picture, as its games drew round theirs, a light going round it
			constexpr float kOuter = 30, kInner = 64, kStep = 40;
			canvas.Ring({kOuter, kOuter, 1920 - 2 * kOuter, 1080 - 2 * kOuter}, 26, 3, ui::SetAlpha(colour, 0.14f * alpha));
			canvas.Ring({kInner, kInner, 1920 - 2 * kInner, 1080 - 2 * kInner}, 18, 2, ui::SetAlpha(colour, 0.1f * alpha));
			const float middle = (kOuter + kInner) / 2, square = 9;
			const float perimeter = 2 * (1920 - 2 * middle) + 2 * (1080 - 2 * middle);
			const float lit = std::fmod(t * 160, perimeter);
			for (float d = 0; d < perimeter; d += kStep)
			{
				float x, y;
				const float w = 1920 - 2 * middle, h = 1080 - 2 * middle;
				if (d < w) x = middle + d, y = middle;
				else if (d < w + h) x = 1920 - middle, y = middle + d - w;
				else if (d < 2 * w + h) x = 1920 - middle - (d - w - h), y = 1080 - middle;
				else x = middle, y = 1080 - middle - (d - 2 * w - h);
				const float near = std::max(0.0f, 1 - std::fabs(d - lit) / 400);
				canvas.Rect({x - square / 2, y - square / 2, square, square}, 2, ui::SetAlpha(colour, (0.08f + 0.22f * near) * alpha));
			}
		}
		else if (key == "gw")
		{
			// a juggler's three arcs in LCD segments, each lit one stepping along as on its screen
			const int step = still ? 2 : (int)(t * 2.5f);
			for (int arc = 0; arc < 3; arc++)
			{
				const float radius = 170 + arc * 90;
				const int lit = (step + arc * 2) % 7;
				for (int k = 0; k < 7; k++)
				{
					const float angle = kTau * (0.56f + 0.065f * (k + (arc % 2 ? 0.5f : 0.0f)));
					const float x = 1420 + std::cos(angle) * radius, y = 760 + std::sin(angle) * radius;
					canvas.Rect({x - 12, y - 12, 24, 24}, 7, ui::SetAlpha(colour, (k == lit ? 0.32f : 0.06f) * alpha));
				}
			}
		}
		else if (key == "satellaview")
		{
			// the broadcast: rings spreading from a satellite above the top right corner
			const float cx = 1780, cy = -120;
			for (int k = 0; k < 7; k++)
			{
				const float f = still ? k / 7.0f : std::fmod(t * 0.06f + k / 7.0f, 1.0f);
				const float r = 160 + f * 1900;
				canvas.Ring({cx - r, cy - r, r * 2, r * 2}, r, 3, ui::SetAlpha(colour, 0.16f * alpha * (1 - f)));
			}
		}
		else if (key == "vs")
		{
			// a cabinet's bulbs down both sides of the screen, their light chasing
			const int step = still ? 0 : (int)(t * 6);
			int bulb = 0;
			for (float y = 150; y < 1060; y += 36, bulb++)
				for (float x : {30.0f, 1890.0f})
				{
					const bool lit = (bulb + step) % 4 == 0;
					canvas.Rect({x - 7, y - 7, 14, 14}, 7, ui::SetAlpha(colour, (lit ? 0.38f : 0.08f) * alpha));
				}
		}
		else if (key == "ique")
		{
			// diamonds rising, drawn in their edges, a dot in each
			for (size_t i = 0; i < m_bubbles.size(); i += 4)
			{
				Bubble& place = m_bubbles[i];
				const float a = 10 + place.radius * 0.7f;
				rise(place, 0.55f, a * 2);
				const uint32_t edge = ui::SetAlpha(colour, faint(place, 0.6f));
				const float x = place.x, y = place.y;
				canvas.Line(x, y - a, x + a, y, 2.5f, edge);
				canvas.Line(x + a, y, x, y + a, 2.5f, edge);
				canvas.Line(x, y + a, x - a, y, 2.5f, edge);
				canvas.Line(x - a, y, x, y - a, 2.5f, edge);
				canvas.Rect({x - a * 0.18f, y - a * 0.18f, a * 0.36f, a * 0.36f}, a * 0.18f, edge);
			}
		}
		else if (key == "n64dd")
		{
			// a disk turning in the lower right: its tracks in rings, a lit mark on each going round under the head
			const float cx = 1560, cy = 860;
			const float turn = still ? 0.8f : t * 0.45f;
			for (int k = 0; k < 6; k++)
			{
				const float r = 130 + k * 72;
				canvas.Ring({cx - r, cy - r, r * 2, r * 2}, r, 3, ui::SetAlpha(colour, 0.07f * alpha));
				const float angle = turn + k * 0.42f;
				const float x = cx + std::cos(angle) * r, y = cy + std::sin(angle) * r;
				canvas.Rect({x - 9, y - 9, 18, 18}, 9, ui::SetAlpha(colour, 0.3f * alpha));
			}
			canvas.Rect({cx - 40, cy - 40, 80, 80}, 40, ui::SetAlpha(colour, 0.12f * alpha));
		}
		else
		{
			// a system with no motif of its own yet: pixels, as the DS's, in its colour
			for (size_t i = 0; i < m_bubbles.size(); i += 3)
			{
				Bubble& place = m_bubbles[i];
				const float size = 8 + place.radius * 0.9f;
				rise(place, 0.7f, size);
				canvas.Rect({place.x - size / 2, place.y - size / 2, size, size}, size * 0.22f, ui::SetAlpha(colour, faint(place, 0.5f)));
			}
		}
	}
}
