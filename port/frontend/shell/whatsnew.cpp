// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PS5-ECAM: What's new, once a version, before anything else: after an update (a first start has its
// setup instead, firststart.cpp), what the version brings, a card each, as its release notes'
// highlights say it. Cross or Circle goes on to what was next: the Setup check, the update's new
// options, or the side.

#include "shell_internal.h"
#include "../../app/updates.h"

#include <algorithm>

namespace ps5shell
{
	using namespace ui::tokens;

	namespace
	{
		struct News
		{
			Icon icon;
			const char* title;
			const char* text;
		};

		// the release notes' highlights: changed with each release that has something to say
		const News kNews[] = {
			// tr: What's new in 6.0: the Library's two new ways to browse
			{Icon::Sparkle, TrMark("Orbit and the Timeline"), TrMark("Turn a dial to pick a console, or see every console's games on one shelf.")},
			// tr: What's new in 6.0: how many consoles the app plays now
			{Icon::Screens, TrMark("21 consoles"), TrMark("From the Game & Watch to the Switch 2, each with its own settings and saves.")},
			// tr: What's new in 6.0: Switch 2 games; Lichii is the emulator's name, left as it is
			{Icon::Play, TrMark("Switch 2"), TrMark("Switch 2 games on Lichii, with your own keys and firmware.")},
			// tr: What's new in 6.0: GameCube and Wii games; Porpoise X is the emulator's name, left as it is
			{Icon::Pad, TrMark("GameCube and Wii"), TrMark("Played by Porpoise X, with menus in Playtendeux's style.")},
			// tr: What's new in 6.0: Settings > Emulator lists every option of a console's emulator
			{Icon::Chip, TrMark("Every emulator option"), TrMark("Settings > Emulator has every option for each console's emulator.")},
			// tr: What's new in 6.0: EmulationStation (ES-DE) as a launcher, downloaded when chosen
			{Icon::Download, TrMark("EmulationStation"), TrMark("Choose ES-DE as your launcher: it downloads when you pick it.")},
			// tr: What's new in 6.0: collections, groups of games the player makes
			{Icon::Folder, TrMark("Collections"), TrMark("Group your games your way, and find them from the Library's filters.")},
			// tr: What's new in 6.0: the menu over a game, redesigned, with button mapping in every emulator
			{Icon::Gear, TrMark("A new in-game menu"), TrMark("One menu for every game, with your own button layout in each emulator.")},
			// tr: What's new in 6.0: the launcher's music and sounds, quieter
			{Icon::Pulse, TrMark("Calmer sound"), TrMark("New, quieter music and soft menu sounds.")},
		};


		constexpr int kColumns = 3;
		constexpr float kGridTop = 322, kGap = 24, kCardHeight = 196, kPad = 26, kIcon = 56;

		// the dark ink a system's colour carries (its tokens' -ink)
		uint32_t InkOf(System side)
		{
			return side == System::N3ds ? kN3dsInk : side == System::Nds ? kNdsInk : side == System::WiiU ? kWiiuInk : kNxInk;
		}
	}

	void Shell::WhatsNewOpen(NewsThen then)
	{
		m_newsThen = then;
		m_onBar = false;
		m_message.clear();
		Show(ScreenId::WhatsNew);
		m_screenAt = m_now;
	}

	void Shell::WhatsNewDone()
	{
		m_feedback.Play(ui::Cue::Select);
		switch (m_newsThen)
		{
		case NewsThen::Welcome: StartOpen(false); break; // then the side
		case NewsThen::Setup: StartAsk([this] { SetupOpen(true); }, false); break; // the reports question first, then the side (FinishStart)
		case NewsThen::NewOptions: WelcomeOpen(); break;
		case NewsThen::Side: OpenSide(m_side, !m_prepared); break;
		}
	}

	void Shell::WhatsNewUpdate(const ui::Press& press)
	{
		if (press.button == Button::Cross || press.button == Button::Circle)
			WhatsNewDone();
	}

	void Shell::WhatsNewDraw(Canvas& canvas)
	{
		// the cards' colours, the four systems' in turn
		static constexpr System kColours[] = {System::Switch, System::WiiU, System::N3ds, System::Nds};
		const bool light = LightGround();
		// what this is: the version in a chip of the side's colour, the heading large, and under it a line of
		// that colour running out
		canvas.PushAlpha(Enter(0));
		{
			const ui::TextStyle chipStyle = Style(kOverlineStyle);
			const ui::TextBlock version = m_fonts.Layout(chipStyle, TrF("Playtendeux {0}", ps5update::Readable(PS5CEMU_VERSION)), 1100, 1);
			const Box chip{kSafeX, kGrid * 10, version.width + kGrid * 4, chipStyle.size + kGrid * 2};
			canvas.Rect(chip, kRadiusPill, ui::SetAlpha(Accent(), light ? 0.14f : 0.2f));
			canvas.Text(version, chip.x + kGrid * 2, chip.CentreY() - version.height * 0.5f, Kicker());
			// tr: the heading of the screen a new version opens on, once: what it brings
			const ui::TextBlock title = m_fonts.Layout(Style(kDisplayStyle), Tr("What's new"), 1920 - 2 * kSafeX, 1);
			const float titleY = chip.Bottom() + kGrid * 2;
			canvas.Text(title, kSafeX, titleY, kText);
			const Box line{kSafeX + 2, titleY + title.height + kGrid, kGrid * 30, kGrid / 2};
			canvas.LinearGradient(line, line.h / 2, Accent(), ui::SetAlpha(Accent(), 0), line.x, line.y, line.Right(), line.y);
			canvas.Text(Style({24, ui::Weight::Regular, 1.3f}), kSafeX, line.Bottom() + kGrid * 2,
				Tr("The highlights. See the release notes on GitHub for everything."), Secondary(), 1920 - 2 * kSafeX, 2);
		}
		canvas.PopAlpha();

		// the cards, each in its colour: lit from its corner, its icon on a tile of it, its number under that; they
		// come in one after another, along the grid's diagonal
		const float width = (1920 - 2 * kSafeX - (kColumns - 1) * kGap) / kColumns;
		const float textWidth = width - kPad - kIcon - 22 - kPad;
		const int count = (int)std::size(kNews);
		for (int i = 0; i < count; i++)
		{
			const int row = i / kColumns, column = i % kColumns;
			const float enter = Enter(2 + row + column);
			canvas.PushAlpha(enter);
			canvas.PushOffset(0, (1 - enter) * 24);
			const Box card{kSafeX + column * (width + kGap), kGridTop + row * (kCardHeight + kGap), width, kCardHeight};
			const uint32_t colour = AccentOf(kColours[i % std::size(kColours)]);
			Glass(canvas, card, kRadiusCard, Surface());
			canvas.RadialGradient(card, kRadiusCard, ui::SetAlpha(colour, light ? 0.14f : 0.2f), ui::SetAlpha(colour, 0), card.x, card.y, card.w * 0.75f,
				card.h * 1.2f);
			// the title and its line, as many lines as the card holds, in the card's middle
			const ui::TextBlock title = m_fonts.Layout(Style({26, ui::Weight::SemiBold, 1.15f}), Tr(kNews[i].title), textWidth, 2);
			const ui::TextStyle textStyle = Style({20, ui::Weight::Regular, 1.4f});
			const int lines = std::clamp((int)((kCardHeight - 2 * kPad + 4 - title.height - 8) / (textStyle.size * textStyle.lineHeight)), 1, 4);
			const ui::TextBlock text = m_fonts.Layout(textStyle, Tr(kNews[i].text), textWidth, lines);
			const float top = card.y + std::max(kPad, (kCardHeight - (title.height + 8 + text.height)) * 0.5f);
			const Box icon{card.x + kPad, top, kIcon, kIcon};
			canvas.LinearGradient(icon, kRadiusCover, ui::Mix(colour, 0xffffffff, 0.18f), ui::Mix(colour, 0xff000000, 0.18f), icon.x, icon.y, icon.Right(),
				icon.Bottom());
			canvas.Draw(kNews[i].icon, icon.Inset(13), InkOf(kColours[i % std::size(kColours)]));
			const float tx = icon.Right() + 22;
			canvas.Text(title, tx, top, kText);
			canvas.Text(text, tx, top + title.height + 8, Secondary());
			// its number, small, under its icon
			canvas.Text(Style(kOverlineStyle), icon.x, icon.Bottom() + kGrid, fmt::format("{:02}", i + 1), Tertiary(), kIcon, 1, ui::Align::Centre);
			canvas.PopOffset();
			canvas.PopAlpha();
		}
	}
}
