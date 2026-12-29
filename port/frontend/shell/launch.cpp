// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: a game starting. Its cover leaves the shelf for its place on the loading screen every side starts its
// games behind (app/loading_screen.h, app/loading_layout.h), the screen's ground coming over the launcher and the
// game's name in beside it, so that what the emulator draws next is the picture already there: nothing flashes
// between the two. The same picture waits while a game's console opens behind it (a game from Orbit's home, the
// Timeline or a home screen tile) or its files are unpacked or copied, and goes back when it does not start.
#include "shell_internal.h"
#include "../../app/loading_layout.h"

#include <algorithm>
#include <cmath>

namespace ps5shell
{
	using namespace ui::tokens;
	using namespace ps5menu;

	namespace
	{
		// the loading screen's type is set by its line's height, as ImGui has it; the launcher's by the em, which
		// Lexend's line is this many of
		constexpr float kLine = 1.25f;
		// and ImGui rounds where a line's letters stand down to the next pixel: half of this layout's, at 4K
		constexpr float kDown = 0.5f;

		uint32_t FromRgb(uint32_t rgb) { return 0xff000000 | (rgb & 0xff) << 16 | (rgb & 0xff00) | (rgb >> 16 & 0xff); }
	}

	uint64_t Shell::CoverKey(System side, uint64_t titleId)
	{
		return FocusKey("cover", titleId * 64 + (uint64_t)side);
	}

	std::string Shell::LaunchCover(Game& game)
	{
		// the box art, else the icon, as the loading screens have it
		return game.boxArt.empty() ? IconOf(game) : game.boxArt;
	}

	void Shell::LaunchShow(const ps5emu::Game& game, const std::string& cover, const std::string& caption)
	{
		m_launch = {};
		m_launch.up = true;
		m_launch.at = m_now;
		m_launch.side = m_side;
		m_launch.key = CoverKey(m_side, game.titleId);
		m_launch.title = game.ShownName();
		m_launch.cover = cover;
		m_launch.caption = caption;
		// from where its cover was last drawn, the one in focus when there are two
		float nearest = 1e9f;
		for (const CoverDrawn& drawn : m_coversDrawn)
			if (drawn.key == m_launch.key && game.titleId)
				if (const float far = std::hypot(drawn.box.CentreX() - m_ringBox.CentreX(), drawn.box.CentreY() - m_ringBox.CentreY()); far < nearest)
				{
					nearest = far;
					m_launch.from = drawn.box;
				}
		m_feedback.Play(ui::Cue::Launch);
	}

	void Shell::LaunchBack()
	{
		m_status.autoLaunch.clear();
		if (!m_launch.up || m_launch.active || m_launch.backAt >= 0)
			return;
		m_launch.backAt = m_now;
		m_insertAt = 0; // the Timeline's slot gives its game back
	}

	float Shell::LaunchShown() const
	{
		if (!m_launch.up)
			return 0;
		// (out of the dark, it is all there: DrawLaunchDark)
		const float in = m_launch.riseAt >= 0 ? 1.0f : ui::ease::InOut((float)((m_now - m_launch.at) / (m_settings.ui.reduceMotion ? kReducedSeconds : kLaunchSeconds)));
		return m_launch.backAt < 0 ? in : in * (1 - ui::ease::CubicOut((float)((m_now - m_launch.backAt) / kSheetOutSeconds)));
	}

	bool Shell::LaunchHides(uint64_t key, const Box& box) const
	{
		// the cover on its way is the shelf's own: its place there is empty meanwhile
		return m_launch.up && m_launch.backAt < 0 && m_launch.from.w > 0 && key == m_launch.key &&
			std::hypot(box.CentreX() - m_launch.from.CentreX(), box.CentreY() - m_launch.from.CentreY()) < 40;
	}

	void Shell::DrawLaunch(Canvas& canvas)
	{
		const float shown = LaunchShown();
		if (m_launch.backAt >= 0 && shown <= 0)
		{
			m_launch = {}; // gone back
			return;
		}
		const bool still = m_settings.ui.reduceMotion;
		const Box screen{0, 0, 1920, 1080};
		const uint32_t ground = FromRgb(kLoadingGround);
		if (m_launch.cover.empty() && m_launch.game >= 0 && m_launch.game < (int)m_games.size())
			m_launch.cover = m_games[m_launch.game].boxArt; // downloaded as the game was chosen (CoverFirst)
		const ui::Picture& picture = m_images->Get(m_launch.cover);
		const ui::Picture& colours = m_images->Colours(m_launch.cover);
		m_launch.pictures = (picture.texture || picture.failed) && (colours.texture || colours.failed);
		auto arrived = [&](const ui::Picture& it) { return it.texture ? ui::ease::CubicOut((float)((m_now - it.since) / kTextInSeconds)) : 0.0f; };

		// the ground comes over the launcher
		canvas.PushAlpha(shown);
		canvas.Rect(screen, 0, ground);
		if (colours.texture)
			canvas.ImageCover(colours.texture, colours.width, colours.height, screen, 0, ui::SetAlpha(0xffffffff, kLoadingBlurAlpha / 255.0f * arrived(colours)));
		canvas.LinearGradient(screen, 0, ui::SetAlpha(ground, kLoadingShadeTopLeft / 255.0f), ui::SetAlpha(ground, kLoadingShadeTopRight / 255.0f), 0, 0, 1920, 0);
		canvas.LinearGradient(screen, 0, ui::SetAlpha(ground, 0), ui::SetAlpha(ground, 1 - (1 - kLoadingShadeBottomRight / 255.0f) / (1 - kLoadingShadeTopRight / 255.0f)), 0,
			0, 0, 1080);
		canvas.PopAlpha();

		// the cover, from its shelf to its place
		const bool has = picture.texture && picture.width > 0 && picture.height > 0;
		const Box place{kLoadingCoverX, kLoadingCoverY, kLoadingCoverTall * (has ? (float)picture.width / picture.height : kLoadingNoCoverAspect), kLoadingCoverTall};
		const bool flies = has && m_launch.from.w > 0 && !still;
		const float way = flies ? ui::ease::InOut((float)((m_now - m_launch.at) / kLaunchSeconds)) : 1.0f;
		const Box from = flies ? m_launch.from : place;
		const Box at{from.x + (place.x - from.x) * way, from.y + (place.y - from.y) * way, from.w + (place.w - from.w) * way, from.h + (place.h - from.h) * way};

		// the side's colour, and what is written on it, as the loading screen has them
		const bool retro = ps5retro::IsRetro((int)m_launch.side);
		auto sides = [&](uint32_t wiiu, uint32_t n3ds, uint32_t nds, uint32_t nx) {
			return m_launch.side == System::WiiU ? wiiu : m_launch.side == System::N3ds ? n3ds : m_launch.side == System::Nds ? nds : nx;
		};
		const uint32_t colour = retro ? ps5retro::Of((int)m_launch.side).colour : 0;
		const uint32_t accent = retro ? FromRgb(colour) : sides(kWiiuDefault, kN3dsDefault, kNdsDefault, kNxDefault);
		const uint32_t ink = FromRgb(retro ? InkOn(colour) : sides(kBlueInk, kGoldInk, kGreenInk, kRedInk));

		// its words, under the cover as it comes in
		const float words = shown * (still ? 1.0f : ui::ease::CubicOut((float)((m_now - m_launch.at - kLaunchSeconds * 0.6f) / kTextInSeconds)));
		if (words > 0)
		{
			canvas.PushAlpha(words);
			canvas.PushOffset((1 - words) * 24, 0);
			DrawWordmark(canvas, place.x, place.y - kLoadingWordmarkUp, kLoadingWordmarkTall, kTextDefault);
			const float x = place.Right() + kLoadingWordsGap, width = 1920 - x - kLoadingWordsRight;
			{
				const ui::TextBlock system = m_fonts.Layout(Style({kLoadingChip / kLine, ui::Weight::SemiBold, kLine, 1.5f, true}), SystemName(m_launch.side));
				const Box chip{x, place.y + kLoadingChipDown, 24 + 22 + system.width, 34};
				canvas.Rect(chip, 10, accent);
				canvas.Rect({chip.x + 12, chip.y + 10, 14, 14}, 4, ink);
				canvas.Text(system, chip.x + 34, chip.y + 7 + kDown, ink);
			}
			const float em = kLoadingTitle / kLine;
			canvas.Text(Style({em, ui::Weight::SemiBold, kLoadingTitlePitch / em}), x, place.y + kLoadingTitleDown - (kLoadingTitlePitch - kLoadingTitle) * 0.5f + kDown,
				m_launch.title, kTextDefault, width, 2);
			const float foot = place.Bottom() - kLoadingStepUp;
			canvas.Text(Style({kLoadingStep / kLine, ui::Weight::Regular, kLine}), x, foot + kDown, m_launch.caption, kTextDefault, width, 1);
			const Box track{x, foot + kLoadingBarDown, std::min(width, kLoadingBarWidth), kLoadingBarTall};
			canvas.Rect(track, 3, ui::SetAlpha(0xffffffff, 26 / 255.0f));
			// a longer wait, for a console to open or files to come: the loading screen's light along the bar
			if (const float light = FocusMix(FocusKey("the launch's light"), m_launch.backAt < 0 && m_now - m_launch.at > 1); light > 0)
			{
				const float run = std::fmod((float)(m_now - m_launch.at) * 0.6f, 1.0f);
				const float a = std::max(0.0f, run * 1.3f - 0.3f), b = std::min(1.0f, run * 1.3f);
				canvas.Rect({track.x + track.w * a, track.y, track.w * (b - a), track.h}, 3, ui::SetAlpha(accent, light));
			}
			const ui::TextBlock app = m_fonts.Layout(Style({kLoadingCaption / kLine, ui::Weight::Regular, kLine}), "Playtendeux");
			canvas.Text(app, 1920 - kLoadingCorner - app.width, 1080 - kLoadingCorner + kDown, kText2Default);
			canvas.PopOffset();
			canvas.PopAlpha();
		}

		// the cover itself
		const float radius = kRadiusCover + (kLoadingCoverRadius - kRadiusCover) * way;
		canvas.PushAlpha(flies && m_launch.backAt < 0 ? 1.0f : shown);
		for (int i = 0; i < 8; i++) // (the loading screen's own shadow)
		{
			const float d = 4.0f + i * 5;
			canvas.Rect({at.x - d, at.y - d * 0.5f, at.w + 2 * d, at.h + d * 2}, radius + d, ui::SetAlpha(0xff000000, (22 - i * 2) / 255.0f * way));
		}
		const float here = flies ? 1.0f : arrived(picture);
		if (here < 1)
			canvas.Rect(at, radius, ui::SetAlpha(ink, 1 - here * here));
		if (has)
			canvas.Image(picture.texture, at, radius, ui::SetAlpha(0xffffffff, here));
		canvas.Ring(at, radius, 1.5f, ui::SetAlpha(0xffffffff, 30 / 255.0f));
		canvas.PopAlpha();
	}

	void Shell::DrawLaunchDark(Canvas& canvas)
	{
		// out of the dark the app starts in, for a tile's game, and into it, for the program that plays the game
		float dark = 0;
		if (m_launch.up && m_launch.riseAt >= 0)
			dark = 1 - ui::ease::InOut((float)((m_now - m_launch.riseAt) / kLaunchSeconds));
		if (m_launch.up && m_launch.darkAt >= 0)
			dark = std::max(dark, ui::ease::InOut((float)((m_now - m_launch.darkAt) / kSheetOutSeconds)));
		if (dark > 0)
			canvas.Rect({0, 0, 1920, 1080}, 0, ui::SetAlpha(0xff000000, dark));
	}
}
