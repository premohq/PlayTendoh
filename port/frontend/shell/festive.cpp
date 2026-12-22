// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: Christmas mode in the launcher (Settings > Launcher): snow falling behind every screen and lying along
// its foot, a string of lights along its top, and a hat on the logo. Where the lights and flakes are is app/festive.h's,
// which the loading screens and the in-game menus draw too. It goes behind what a screen has on it (the snow at
// the foot under the hints), so it is never in the way of a word.

#include "shell_internal.h"
#include "../../app/festive.h"

#include <cmath>

namespace ps5shell
{
	using namespace ui::tokens;

	void Shell::DrawFestive(Canvas& canvas)
	{
		if (!ps5festive::s_on)
			return;
		const float t = (float)(m_now - m_start);
		// on a light ground (the Timeline's paper is one on every theme) snow has a cool shade round it, to be seen
		const bool light = ui::LightTheme() || m_screen == ScreenId::Timeline;
		if (!m_settings.ui.highContrast)
		{
			for (int i = 0; i < ps5festive::kFlakes; i++)
			{
				const ps5festive::Flake flake = ps5festive::FlakeAt(i, t);
				const float r = flake.size / 2;
				if (flake.crystal)
				{
					// six arms, a pair of barbs on each
					const uint32_t ink = light ? ui::SetAlpha(kSnowShade, flake.alpha * 0.8f) : ui::SetAlpha(kSnow, flake.alpha * 0.7f);
					for (int arm = 0; arm < 6; arm++)
					{
						const float a = flake.turn + arm * 1.0471976f;
						const float cx = std::cos(a), sy = std::sin(a);
						canvas.Line(flake.x, flake.y, flake.x + cx * r, flake.y + sy * r, 1.6f, ink);
						for (float side : {-0.8f, 0.8f})
							canvas.Line(flake.x + cx * r * 0.55f, flake.y + sy * r * 0.55f, flake.x + cx * r * 0.55f + std::cos(a + side) * r * 0.32f,
								flake.y + sy * r * 0.55f + std::sin(a + side) * r * 0.32f, 1.6f, ink);
					}
					continue;
				}
				const Box round{flake.x - r, flake.y - r, flake.size, flake.size};
				if (light)
					canvas.Rect(round.Inset(-1.5f), r + 1.5f, ui::SetAlpha(kSnowShade, flake.alpha * 0.7f));
				canvas.Rect(round, r, ui::SetAlpha(kSnow, light ? 1.0f : flake.alpha));
			}
		}
		// the lights: the wire in short lengths, then each bulb in its cap, its light round it
		constexpr float kStep = 20;
		for (float x = 0; x < 1920; x += kStep)
			canvas.Line(x, ps5festive::WireY(x), x + kStep, ps5festive::WireY(x + kStep), 2, kFestiveWire);
		const uint32_t colours[ps5festive::kBulbColours] = {kFestiveRed, kFestiveGold, kFestiveGreen, kFestiveBlue};
		for (int i = 0; i < ps5festive::kBulbs; i++)
		{
			const ps5festive::Bulb bulb = ps5festive::BulbAt(i, t);
			const uint32_t colour = colours[bulb.colour];
			const float cx = bulb.x, cy = bulb.y + 11, reach = 30;
			canvas.RadialGradient({cx - reach, cy - reach, reach * 2, reach * 2}, 0, ui::SetAlpha(colour, (light ? 0.42f : 0.5f) * bulb.light), ui::SetAlpha(colour, 0), cx, cy,
				reach, reach);
			canvas.Rect({cx - 3, bulb.y - 1, 6, 6}, 1.5f, kFestiveWire);
			canvas.Rect({cx - 5, bulb.y + 4, 10, 15}, 5, ui::Mix(ui::Mix(colour, 0xff000000, 0.3f), colour, bulb.light));
			canvas.Rect({cx - 2.5f, bulb.y + 7, 3, 5}, 1.5f, ui::SetAlpha(0xffffffff, 0.35f + 0.4f * bulb.light)); // its glint
		}
	}

	void Shell::DrawSnowBank(Canvas& canvas)
	{
		// what has settled, along the screen's foot under the hints: two banks, one behind the other. Over the screen,
		// whose lists fade out down there
		if (!ps5festive::s_on || m_settings.ui.highContrast)
			return;
		const bool light = ui::LightTheme() || m_screen == ScreenId::Timeline;
		const float tau = 6.2831853f;
		canvas.Wave({0, 1030, 1920, 50}, 1056, 9, 760 / tau, 0.6f, ui::SetAlpha(light ? ui::Mix(kSnow, kSnowShade, 0.4f) : kSnow, light ? 0.8f : 0.3f));
		canvas.Wave({0, 1040, 1920, 40}, 1066, 6, 1130 / tau, 2.4f, ui::SetAlpha(kSnow, light ? 1.0f : 0.75f));
	}

	void Shell::DrawHat(Canvas& canvas, float x, float y, float size, float tilt)
	{
		// the middle of its brim at x, y, size its brim's length, leaning by tilt (radians): a red cap folded over to the
		// right, its white brim and pompom
		if (!ps5festive::s_on)
			return;
		const float cosine = std::cos(tilt), sine = std::sin(tilt);
		auto px = [&](float u, float v) { return x + (u * cosine - v * sine) * size; };
		auto py = [&](float u, float v) { return y + (u * sine + v * cosine) * size; };
		auto cap = [&](float u0, float v0, float u1, float v1, float u2, float v2, uint32_t colour) {
			canvas.Triangle(px(u0, v0), py(u0, v0), px(u1, v1), py(u1, v1), px(u2, v2), py(u2, v2), colour, 0, size * 0.04f);
		};
		auto ball = [&](float u, float v, float r, uint32_t colour) {
			canvas.Rect({px(u, v) - r * size, py(u, v) - r * size, r * size * 2, r * size * 2}, r * size, colour);
		};
		cap(-0.42f, 0, 0.42f, 0, 0.1f, -0.72f, kFestiveRed);
		cap(-0.04f, -0.5f, 0.12f, -0.72f, 0.56f, -0.3f, ui::Mix(kFestiveRed, 0xff000000, 0.16f));
		ball(0.55f, -0.28f, 0.13f, kSnow);
		const float width = size * 0.24f;
		canvas.Line(px(-0.42f, 0), py(-0.42f, 0), px(0.42f, 0), py(0.42f, 0), width, kSnow);
		ball(-0.42f, 0, 0.12f, kSnow);
		ball(0.42f, 0, 0.12f, kSnow);
	}
}
