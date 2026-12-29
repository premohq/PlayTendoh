// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux: the Library's second layout, Orbit, and the layouts' pictures for the question that picks
// one (firststart.cpp). The mark, every console's controller in a ring, is a dial as tall as the screen
// (DrawDial, consoles.cpp) that L1 and R1 turn; the side at its pointer is open beside it, its games in a
// row under the one in focus, whose picture fills the screen under a dark shade. R3 goes to the NES pad in
// its middle, Home: the games played last, on every side. The same Library underneath: its order, its
// search, its game menu.

#include "shell_internal.h"
#include "../../app/paths.h"
#include "../collections.h"

#include "../../melonds/melonds.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace ps5shell
{
	using namespace ui::tokens;

	namespace
	{
		constexpr float kColumn = 680; // right of the dial
		constexpr float kRight = 1920 - kSafeX;
		constexpr float kRailBottom = 972, kCoverHeight = 224, kCoverWidest = 300, kRailGap = 22, kFocusScale = 1.16f, kFocusRoom = 12;
		constexpr float kButtonsTop = 614, kButtonHeight = 64; // Play and Options, in one place whatever the game's name
		constexpr int kHomeMost = 12;
		constexpr uint32_t kNight = 0xff180f0b; // #0b0f18

		constexpr uint32_t Rgb(uint32_t rgb)
		{
			return 0xff000000u | (rgb & 0xff) << 16 | (rgb & 0xff00) | (rgb >> 16 & 0xff);
		}

		// a side's box, how wide beside its height, until a game's own art is in
		float BoxShape(System side)
		{
			const bool tall = side == System::WiiU || side == System::Switch || side == System::Switch2 || side == System::GameCube || side == System::Wii ||
							  side == System::Nes;
			return tall ? 0.71f : 1.1f;
		}
	}

	// -- what the sides are asked for from any side -------------------------------------------------

	void Shell::StartFromAnySide(System side, const Game& game)
	{
		// as a home screen tile's game starts: once its side has it listed, and its emulator is up
		m_status.autoLaunch = game.entry.game.path.string();
		m_status.autoLaunchSide = side;
		m_status.autoLaunchResume = false;
		m_status.autoLaunchSafe.reset();
		m_status.autoLaunchFrontend = false;
		// its picture comes first, and its console opens behind it (PollAutoLaunch)
		Game chosen = game;
		AsSide(side, [&] { LaunchShow(chosen.entry.game, LaunchCover(chosen), Tr("Getting ready")); });
	}

	void Shell::GameMenuFromAnySide(System side, const Game& game)
	{
		const uint64_t title = game.entry.game.titleId;
		m_orbitHome = false;
		if (side != m_side)
			ChangeSide(side);
		m_libraryFocusTitle = title;
		LibraryRefresh();
		m_libraryZone = 2;
		if (LibraryGame() >= 0)
			OpenGameMenu(LibraryGame());
	}

	std::string Shell::StateShot(const Game& game) const
	{
		namespace fs = std::filesystem;
		const fs::path& path = game.entry.game.path;
		const std::string stem = path.stem().string();
		std::vector<fs::path> pictures;
		std::error_code ec;
		if (IsRetro() && ps5porpoise::Plays(SideIndex()))
		{
			// Porpoise's own, a thumbnail for each slot and for where it quit
			for (const fs::directory_entry& file : fs::directory_iterator(ps5porpoise::Data() + "/states/" + ps5porpoise::GameKey(path.string()), ec))
				if (file.path().extension() == ".png")
					pictures.push_back(file.path());
		}
		else if (IsRetro() || IsDs())
		{
			// ps5shots::SaveStatePicture's, beside each slot and the resume slot
			const std::string base = IsDs() ? ps5paths::NdsStates() + "/" + stem + ".ml" : ps5paths::RetroStates(ps5retro::Of(SideIndex()).key, ps5retro::Of(SideIndex()).data) + "/" + stem + ".state";
			for (int slot = 1; slot <= ps5saves::kResumeSlot; slot++)
				pictures.push_back(base + std::to_string(slot) + ".png");
		}
		std::string newest;
		fs::file_time_type latest{};
		for (const fs::path& picture : pictures)
		{
			std::error_code timeError;
			const fs::file_time_type when = fs::last_write_time(picture, timeError);
			if (!timeError && (newest.empty() || when > latest))
			{
				latest = when;
				newest = picture.string();
			}
		}
		return newest;
	}

	// -- Orbit ----------------------------------------------------------------------------------------

	void Shell::OrbitHomeOpen(bool home)
	{
		m_orbitHome = home;
		if (home)
			m_timelineStop = false;
		Arrive(home ? -1 : 1);
		m_feedback.Play(home ? ui::Cue::Select : ui::Cue::Back);
		if (!home)
			return;
		// the catalogue has every side's games as last seen: the ones played last, on the sides shown
		struct Found
		{
			System side;
			const ps5catalog::Entry* entry;
		};
		std::vector<Found> found;
		for (int i = 0; i < kSides; i++)
		{
			const System side = BarSide(i);
			if (!SideShown(side))
				continue;
			for (const ps5catalog::Entry& entry : ps5catalog::Games((ps5catalog::System)SideIndex(side)))
				if (entry.lastPlayed > 0 && !entry.hidden)
					found.push_back({side, &entry});
		}
		std::stable_sort(found.begin(), found.end(), [](const Found& a, const Found& b) { return a.entry->lastPlayed > b.entry->lastPlayed; });
		if ((int)found.size() > kHomeMost)
			found.resize(kHomeMost);
		m_homeGames.clear();
		for (const Found& one : found)
		{
			SideGame game{one.side, {}};
			AsSide(one.side, [&] { MakeGame(game.game, *one.entry); });
			m_homeGames.push_back(std::move(game));
		}
		m_homeIndex = 0;
		m_orbitRail.list = 0; // the row afresh
	}

	bool Shell::OrbitUpdate(const ui::Press& press)
	{
		const Button b = press.button;
		if (b == Button::R3)
		{
			OrbitHomeOpen(!m_orbitHome);
			return true;
		}
		if (m_orbitHome)
		{
			const int count = (int)m_homeGames.size();
			switch (b)
			{
			case Button::Left:
			case Button::Right:
			{
				const int next = m_homeIndex + (b == Button::Right ? 1 : -1);
				if (next < 0 || next >= count)
					m_feedback.Play(ui::Cue::Edge, press.repeat);
				else
				{
					m_homeIndex = next;
					m_feedback.Play(ui::Cue::Focus);
				}
				break;
			}
			case Button::Up: FocusBar(); break;
			case Button::Cross:
				if (count > 0)
				{
					const SideGame chosen = m_homeGames[std::clamp(m_homeIndex, 0, count - 1)];
					StartFromAnySide(chosen.side, chosen.game);
				}
				else if (!AnyGames() && !ps5discover::Busy())
				{
					// no games on any console yet: Home's Look for games
					m_feedback.Play(ui::Cue::Select);
					m_discovery.announce = true;
					DiscoverStart();
				}
				else
					m_feedback.Play(ui::Cue::Denied);
				break;
			case Button::Options:
				if (count > 0)
				{
					const SideGame chosen = m_homeGames[std::clamp(m_homeIndex, 0, count - 1)];
					GameMenuFromAnySide(chosen.side, chosen.game);
				}
				break;
			case Button::Circle: OrbitHomeOpen(false); break;
			default: break;
			}
			return true;
		}
		{
			std::string kicker, title, text;
			std::vector<std::string> buttons;
			if (LibraryState(kicker, title, text, buttons))
			{
				// a console with no games yet: Circle goes Home, as it does from a console's games (not up to
				// the bar, where Classic's goes); the rest are its card's buttons, as in Classic
				if (b != Button::Circle)
					return false;
				OrbitHomeOpen(true);
				return true;
			}
		}
		// the Library's list, as a row: its own Cross, Options, Sort and Search go on working on it
		// (LibraryUpdate)
		m_libraryZone = 2;
		const int total = (int)m_shelf.size() + ArticTiles();
		switch (b)
		{
		case Button::Left:
		case Button::Right:
		{
			// held, faster the longer it is held (ui::Stride); a step past either end stops at it
			const int step = b == Button::Right ? ui::Stride(press) : -ui::Stride(press);
			const int next = total > 0 ? std::clamp(m_libraryIndex + step, 0, total - 1) : -1;
			if (next < 0 || next == m_libraryIndex)
				m_feedback.Play(ui::Cue::Edge, press.repeat);
			else
			{
				m_libraryIndex = next;
				m_feedback.Play(ui::Cue::Focus);
				if (LibraryGame() >= 0)
					m_libraryFocusTitle = m_games[LibraryGame()].entry.game.titleId;
			}
			return true;
		}
		case Button::Up: FocusBar(); return true;
		case Button::Down: m_feedback.Play(ui::Cue::Edge, press.repeat); return true;
		case Button::Circle:
			if (!m_search.empty() || !m_libraryCollection[SideIndex()].empty())
				return false; // the search, then a collection, let go first (LibraryUpdate)
			OrbitHomeOpen(true);
			return true;
		default: return false;
		}
	}

	void Shell::DrawOrbitBackdrop(Canvas& canvas, float pictureMix)
	{
		const Box screen{0, 0, 1920, 1080};
		canvas.Rect(screen, 0, kNight);
		if (m_settings.ui.gamePictures && !m_settings.ui.highContrast)
		{
			DrawBackdropPictures(canvas, pictureMix, 1);
		}
		// the dark shade that keeps it from distracting, darkest beside the dial and at the foot
		canvas.Rect(screen, 0, ui::SetAlpha(kNight, 0.7f));
		canvas.LinearGradient(screen, 0, kNight, ui::SetAlpha(kNight, 0), 0, 0, 1150, 0);
		canvas.LinearGradient(screen, 0, ui::SetAlpha(kNight, 0.55f), ui::SetAlpha(kNight, 0), 0, 0, 0, 200);
		canvas.LinearGradient(screen, 0, ui::SetAlpha(kNight, 0), ui::SetAlpha(kNight, 0.9f), 0, 626, 0, 1080);
		const float home = FocusMix(FocusKey("orbit's light"), m_orbitHome); // from the pointer to the middle, and back
		const uint32_t glow = ui::Mix(Accent(), Rgb(0xff7043), home);
		canvas.RadialGradient(screen, 0, ui::SetAlpha(glow, 0.26f), ui::SetAlpha(glow, 0), 440 - 350 * home, 540, 420, 420);
		canvas.Grain(screen, Wash(0.05f));
	}

	void Shell::OrbitDraw(Canvas& canvas)
	{
		m_libraryZone = 2;
		DrawDial(canvas);
		DrawBar(canvas, true);
		const float x = kColumn, width = 1920 - kSafeX - x;
		canvas.PushAlpha(Enter(0));
		DrawWordmark(canvas, x, 72, 38, kText);
		DrawHat(canvas, x + 5, 55, 28, -0.35f);
		canvas.PopAlpha();
		const Turning turning(*this, canvas); // the rest is the console's
		std::string kicker, stateTitle, stateText;
		std::vector<std::string> buttons;
		const bool state = !m_orbitHome && LibraryState(kicker, stateTitle, stateText, buttons);

		int place = 0, sides = 0;
		for (int i = 0; i < kSides; i++)
			if (SideShown(BarSide(i)))
			{
				sides++;
				if (BarSide(i) == m_side)
					place = sides;
			}

		Game* focus = nullptr;
		System focusSide = m_side;
		if (m_orbitHome)
		{
			if (!m_homeGames.empty())
			{
				m_homeIndex = std::clamp(m_homeIndex, 0, (int)m_homeGames.size() - 1);
				focus = &m_homeGames[m_homeIndex].game;
				focusSide = m_homeGames[m_homeIndex].side;
			}
		}
		else if (LibraryGame() >= 0)
			focus = &m_games[LibraryGame()];

		// the console at the pointer, or Home
		canvas.PushAlpha(Enter(1));
		// tr: Orbit's dial: which console of those it shows is at its pointer ({0} of {1})
		const std::string overline = m_orbitHome ? std::string(Tr("Home")) : TrF("Console {0} of {1}", place, sides);
		const std::string name = m_orbitHome ? std::string(Tr("Continue")) : SystemName(m_side);
		canvas.Text(Style(kOverlineStyle), x, 150, overline, Kicker(), width, 1);
		// the console as a heading: the dial says which it is, and the screen's largest words are the game's
		const ui::TextBlock head = canvas.Text(Style(kTitleStyle), x, 178, name, kText, width, 1);
		const float lineY = 178 + head.height + 10;
		canvas.Rect({x, lineY + 7, 12, 12}, 6, m_orbitHome ? Rgb(0xff7043) : Accent());
		std::string line;
		if (m_orbitHome)
			// tr: under Orbit's Home: what its row shows
			line = Tr("Recently played on every console");
		else
		{
			// a collection browsed (Square, Collections): its name, its games
			const std::string& collection = m_libraryCollection[SideIndex()];
			const int listed = (int)std::count_if(m_games.begin(), m_games.end(), [&](const Game& g) {
				return !g.entry.hidden && ps5collections::Matches(g.entry, collection);
			});
			uint32_t minutes = 0;
			for (const Game& g : m_games)
				if (ps5collections::Matches(g.entry, collection))
					minutes += g.entry.minutesPlayed;
			line = (collection.empty() ? std::string() : collection + " · ") + TrP(listed, "{0} game", "{0} games");
			if (minutes >= 60)
				line += " · " + TrP(minutes / 60, "{0} h played", "{0} h played");
		}
		canvas.Text(Style({24, ui::Weight::Regular, 1.0f}), x + 26, lineY, line, Secondary(), width - 26, 1);
		canvas.PopAlpha();

		if (state)
		{
			LibraryStateDraw(canvas);
			return;
		}
		AsSide(focusSide, [&] { WantBackdrop(focus); });

		// the game in focus
		canvas.PushAlpha(Enter(2));
		if (focus)
		{
			Game& g = *focus;
			const float arrival = Arrival(FocusKey(g.entry.game.path.string(), (uint64_t)focusSide + 1));
			// what there is to say of it, as chips in a row: how many fit
			struct Fact
			{
				std::string words;
				const char* kind;
			};
			std::vector<Fact> facts;
			if (g.report)
				facts.push_back({TrC("status", g.report->status), ps5compat::Kind(g.report->status)});
			const std::string last = LastPlayedWords(g.entry.lastPlayed);
			if (!last.empty())
				// tr: a game's chip in Orbit: {0} is when, as "yesterday" or "3 days ago"
				facts.push_back({TrF("Last played {0}", last), ""});
			facts.push_back({Played(g), ""});
			AsSide(focusSide, [&] { facts.push_back({About(g), ""}); });
			facts.erase(std::remove_if(facts.begin(), facts.end(), [](const Fact& fact) { return fact.words.empty(); }), facts.end());
			constexpr float kChips = 40;
			const bool chips = m_orbitHome || !facts.empty();
			const float chipsTop = kButtonsTop - 30 - kChips;
			// its name above them, its last line always in the same place, so Play and Options never move
			ui::TextStyle nameStyle = Style(kDisplayStyle);
			nameStyle.size = m_fonts.Fit(nameStyle, g.shown, width, 2, nameStyle.size * 0.66f, 2);
			const ui::TextBlock title = m_fonts.Layout(nameStyle, g.shown, width, 2);
			canvas.PushAlpha(0.2f + 0.8f * arrival);
			canvas.PushOffset(m_settings.ui.reduceMotion ? 0.0f : 18 * (1 - arrival), 0);
			canvas.Text(title, x, (chips ? chipsTop - 24 : kButtonsTop - 34) - title.height, kText);
			float chipX = x;
			if (m_orbitHome)
				chipX += Badge(canvas, chipX, chipsTop, focusSide, kChips) + 12; // on Home, its console first
			for (const Fact& fact : facts)
			{
				if (chipX + ChipWidth(fact.words, fact.kind) > x + width)
					break;
				chipX += Chip(canvas, chipX, chipsTop, fact.words, fact.kind, kChips) + 12;
			}
			canvas.PopOffset();
			canvas.PopAlpha();
			const Box play = PillButton(canvas, x, kButtonsTop, Tr("Play"), true, false, Icon::Cross, true, kButtonHeight);
			const Box options = PillButton(canvas, play.Right() + 16, kButtonsTop, Tr("Options"), false, false, Icon::Options, true, kButtonHeight);
			KeyTarget(play, Button::Cross);
			KeyTarget(options, Button::Options);
		}
		else if (m_orbitHome && AnyGames())
			// tr: Orbit's Home before any game was played
			canvas.Text(Style(kBodyStyle), x, 410, Tr("The games you play show up here."), Secondary(), width, 2);
		else if (m_orbitHome)
		{
			// no games on any console yet: where they can go, and a look for them now (discover.cpp)
			const bool looking = ps5discover::Busy();
			const ui::TextBlock text = canvas.Text(Style(kBodyStyle), x, 410,
				looking ? DiscoverStatus() :
						  // tr: Orbit's Home with no games on any console; {0} is the drop folder, /data/playtendeux
						  TrF("Put your games anywhere on a USB drive or in {0}, in any folders. Playtendeux finds them each time it starts and when you plug in a drive.",
							  ps5paths::DropFolderName()),
				Secondary(), width, 4);
			if (!looking)
				KeyTarget(PillButton(canvas, x, 410 + text.height + 32, Tr("Look for games"), true, !m_onBar, Icon::Search, true, 64), Button::Cross);
		}

		OrbitRailDraw(canvas);
		canvas.PopAlpha();
	}

	void Shell::OrbitRailDraw(Canvas& canvas)
	{
		// The row of games: the one in focus under its own name, at the column's edge, and the ones after it at
		// its right, as far as the screen goes (Slide). What has gone by fades before the dial
		const int offset = m_orbitHome ? 0 : ArticTiles();
		const int total = m_orbitHome ? (int)m_homeGames.size() : (int)m_shelf.size() + offset;
		if (total == 0)
			return;
		const int at = std::clamp(m_orbitHome ? m_homeIndex : m_libraryIndex, 0, total - 1);
		auto sideAt = [&](int i) { return m_orbitHome ? m_homeGames[i].side : m_side; };
		auto gameAt = [&](int i) { return m_orbitHome ? &m_homeGames[i].game : i < offset ? nullptr : &m_games[m_shelf[i - offset]]; }; // none: Artic Base
		auto widthOf = [&](int i) {
			const Game* g = gameAt(i);
			return std::min(kCoverHeight * (g && g->shape > 0 ? g->shape : BoxShape(sideAt(i))), kCoverWidest);
		};
		// each tile's lift glides: the one gaining the focus grows and makes room as the one losing it settles
		// back, rather than both jumping (6.0). Only those on the screen are asked
		constexpr int kBefore = 10, kAfter = 14;
		const int first = std::max(0, at - kBefore), last = std::min(total - 1, at + kAfter);
		std::vector<float> mixes(last - first + 1);
		for (int i = first; i <= last; i++)
		{
			const Game* g = gameAt(i);
			mixes[i - first] = FocusMix(g ? FocusKey(g->entry.game.path.string(), (uint64_t)sideAt(i) + 1) : FocusKey("artic"), i == at);
		}
		auto mixOf = [&](int i) { return i >= first && i <= last ? mixes[i - first] : 0.0f; };
		const float scale = m_settings.ui.reduceMotion ? 1.0f : kFocusScale;
		auto grown = [&](int i) { return 1 + (scale - 1) * mixOf(i); };
		auto step = [&](int i) { return widthOf(i) * grown(i) + kRailGap + kFocusRoom * (mixOf(i) + mixOf(i + 1)); }; // from a tile to the next

		Slide(m_orbitRail,
			FocusKey(m_orbitHome ? std::string("home") : m_libraryCollection[SideIndex()] + "\n" + m_search,
				((uint64_t)m_side * 8 + (uint64_t)m_settings.ui.librarySort[SideIndex()]) * 65536 + (uint64_t)total),
			at, total, kColumn, kRight, kRailGap, [&](int i) { return widthOf(i) * (i == at ? scale : 1) + kRailGap + (i == at || i + 1 == at ? kFocusRoom : 0); },
			step);

		auto draw = [&](int i, float left) {
			const float w = widthOf(i) * grown(i), h = kCoverHeight * grown(i);
			const Box box{left, kRailBottom - h, w, h};
			const float gone = i == at ? 0.0f : std::clamp((kColumn - 30 - left) / 130, 0.0f, 1.0f);
			if (gone >= 1 || left > 1920 + 40)
				return;
			const bool focused = i == at && !m_onBar;
			canvas.PushAlpha(1 - gone);
			if (Game* g = gameAt(i))
				AsSide(sideAt(i), [&] {
					const ui::Picture& art = Front(*g);
					if (art.texture && art.width > 0 && art.height > 0)
						g->shape = (float)art.width / art.height;
					DrawCover(canvas, *g, box, focused, 0, true);
				});
			else
			{
				// the 3DS's Artic Base, ahead of its games
				Panel(canvas, box, kRadiusCover);
				canvas.Text(Style({20, ui::Weight::SemiBold, 1.2f}), box.x + 16, box.y + 20, Tr("Play from your 3DS"), kText, box.w - 32, 4);
				if (focused)
					Focus(box, kRadiusCover);
			}
			canvas.PopAlpha();
			if (m_orbitHome && !focused)
				Target(box, kRadiusCover, false, [this, i] { m_onBar = false, m_homeIndex = i; }, Button::Count);
			else if (m_orbitHome)
				Target(box, kRadiusCover, true, std::function<void()>());
			else
				GameTarget(box, kRadiusCover, i, focused);
		};
		if (!m_onBar)
			WheelAcross();
		std::vector<std::pair<float, int>> lifted; // (how far lifted, which), drawn last, the most lifted on top
		std::vector<float> lefts(mixes.size());
		lefts[at - first] = m_orbitRail.left.value;
		for (int i = at + 1; i <= last; i++)
			lefts[i - first] = lefts[i - 1 - first] + step(i - 1);
		for (int i = at - 1; i >= first; i--)
			lefts[i - first] = lefts[i + 1 - first] - step(i);
		for (int i = first; i <= last; i++)
			if (mixOf(i) > 0.002f || i == at)
				lifted.push_back({mixOf(i) + (i == at ? 1 : 0), i});
			else
				draw(i, lefts[i - first]);
		std::sort(lifted.begin(), lifted.end());
		for (const auto& [mix, i] : lifted)
			draw(i, lefts[i - first]);

		// where in the row the focus is, while there is more of it than is seen
		if (m_orbitRail.more)
		{
			constexpr float kRoom = kRight - kColumn;
			const float thumb = std::clamp(kRoom * 6 / (float)total, 72.0f, kRoom * 0.7f);
			m_orbitPlace.target = total > 1 ? (float)at / (total - 1) : 0.0f;
			m_orbitPlace.omega = m_orbitRail.left.omega;
			m_orbitPlace.Update(m_dt);
			canvas.Rect({kColumn, 1000, kRoom, 4}, 2, Wash(0.12f));
			canvas.Rect({kColumn + (kRoom - thumb) * std::clamp(m_orbitPlace.value, 0.0f, 1.0f), 1000, thumb, 4}, 2, ui::SetAlpha(kText, 0.7f));
		}
	}

	std::vector<Hint> Shell::OrbitHints(bool state) const
	{
		// the keys its dial has, then the Library's: in the row every screen has (DrawHints)
		std::vector<Hint> hints;
		// tr: Orbit's hints: L1 and R1 turn its dial
		hints.push_back({Icon::R1, m_orbitHome ? Tr("Back to the dial") : Tr("Turn the dial")});
		hints.push_back({Icon::Cross, m_orbitHome ? Tr("Back") : Tr("Home"), "R3"});
		if (m_timelineStop)
			hints.push_back({Icon::Cross, Tr("Open")});
		else if (state)
			hints.push_back({Icon::Cross, Tr("Choose")});
		else if (m_orbitHome && m_homeGames.empty() && !AnyGames())
		{
			// no games on any console yet: Home's Look for games
			if (!ps5discover::Busy())
				hints.push_back({Icon::Cross, Tr("Look for games")});
		}
		else
		{
			hints.push_back({Icon::Cross, Tr("Play")});
			if (!m_orbitHome)
				hints.push_back({Icon::Square, Tr("Sort")});
			hints.push_back({Icon::Options, Tr("Options")});
		}
		hints.push_back({Icon::R2, Tr("Library or Settings")});
		return hints;
	}

	// -- the layouts, small, on the layout question's cards (firststart.cpp) --------------------------

	void Shell::LayoutClassicPreview(Canvas& canvas, const Box& box)
	{
		// the Library as Classic has it, small
		const float px = box.x, py = box.y;
		const uint32_t line = 0x38fbf7f5, strong = 0x99fbf7f5;
		canvas.RadialGradient(box, 16, 0x808a3a1e, 0x008a3a1e, px + 610, py + 30, 240, 170);
		DrawMark(canvas, px + 42, py + 26, 13);
		canvas.Rect({px + 62, py + 22, 46, 8}, 4, line);
		// five consoles at a time, as the carousel shows them
		constexpr System kTiles[5] = {System::Snes, System::N64, System::WiiU, System::Switch, System::Nds};
		for (int i = 0; i < 5; i++)
		{
			const float away = std::abs(i - 2.0f);
			const float size = away < 1 ? 26.0f : 18.0f;
			const Box tile{px + 322 + (i - 2) * 46 - size / 2, py + 25 - size / 2, size, size};
			canvas.PushAlpha(1.0f - 0.22f * away);
			DrawBareConsole(canvas, kTiles[i], tile, i == 2);
			canvas.PopAlpha();
		}
		canvas.Rect({px + 296, py + 46, 52, 5}, 2.5f, 0x66fbf7f5);
		canvas.Rect({px + 600, py + 14, 86, 22}, 11, 0x14ffffff);
		canvas.Rect({px + 603, py + 17, 40, 16}, 8, 0xfffbf7f5);
		canvas.Rect({px + 36, py + 68, 70, 5}, 2.5f, line);
		constexpr uint32_t kCovers[5][2] = {{Rgb(0x1e3a8a), Rgb(0xe11d48)}, {Rgb(0x65a30d), Rgb(0x7c3aed)}, {Rgb(0x0c1a3a), Rgb(0x0ea5e9)},
			{Rgb(0xdc2626), Rgb(0xf59e0b)}, {Rgb(0x1f1235), Rgb(0xc026d3)}};
		for (int i = 0; i < 5; i++)
		{
			const Box cover = i == 0 ? Box{px + 36, py + 84, 63, 88} : Box{px + 41 + i * 66, py + 90, 58, 82};
			canvas.LinearGradient(cover, 6, kCovers[i][0], kCovers[i][1], cover.x, cover.y, cover.Right(), cover.Bottom());
			if (i == 0)
				canvas.Ring(cover, 6, 2, 0xffffffff);
		}
		const Box panel{px + 500, py + 84, 184, 104};
		canvas.Rect(panel, 10, 0x0fffffff);
		canvas.Ring(panel, 10, 1, 0x1affffff);
		canvas.Rect({px + 514, py + 98, 110, 9}, 4, strong);
		canvas.Rect({px + 514, py + 116, 150, 5}, 2.5f, line);
		canvas.Rect({px + 514, py + 160, 54, 18}, 9, 0xfffbf7f5);
		canvas.Rect({px + 36, py + 206, 60, 9}, 4, strong);
		for (int i = 0; i < 4; i++)
		{
			const float y = py + 232 + i * 38;
			if (i == 0)
			{
				canvas.Rect({px + 30, y, 656, 34}, 8, 0x14ffffff);
				canvas.Ring({px + 30, y, 656, 34}, 8, 1, 0xb3ffffff);
			}
			canvas.LinearGradient({px + 40, y + 4, 18, 26}, 3, kCovers[i][0], kCovers[i][1], px + 40, y + 4, px + 58, y + 30);
			canvas.Rect({px + 68, y + 10, 130.0f - i * 10, 7}, 3.5f, i == 0 ? strong : 0x73fbf7f5);
			canvas.Rect({px + 68, y + 22, 84, 4}, 2, line);
		}
	}

	void Shell::LayoutOrbitPreview(Canvas& canvas, const Box& box)
	{
		// the same, as Orbit has it: a game's picture under its shade, and the dial
		const float px = box.x, py = box.y;
		const uint32_t line = 0x38fbf7f5, strong = 0xb3fbf7f5;
		constexpr uint32_t kNightPreview = 0xff180f0b;
		canvas.LinearGradient(box, 16, Rgb(0x0d3a5a), Rgb(0x6fb7d8), px, py, px, box.Bottom());
		canvas.PushClip(box, 16);
		canvas.Rect({px, py + 250, box.w, 155}, 0, Rgb(0x0e5a40));
		canvas.PopClip();
		canvas.Rect(box, 16, ui::SetAlpha(kNightPreview, 0.72f));
		canvas.LinearGradient(box, 16, kNightPreview, ui::SetAlpha(kNightPreview, 0), px, py, px + 450, py);
		canvas.PushClip(box, 16);
		DrawMark(canvas, px + 33, py + 202, 187);
		canvas.PopClip();
		const uint32_t accent = Rgb(0x2bc994);
		canvas.Ring({px + 140, py + 177, 50, 50}, 25, 2, accent);
		canvas.Rect({px + 262, py + 22, 60, 10}, 5, strong);
		canvas.Rect({px + 262, py + 64, 70, 5}, 2.5f, line);
		canvas.Rect({px + 262, py + 78, 210, 20}, 6, 0xd9fbf7f5);
		canvas.Rect({px + 262, py + 106, 110, 5}, 2.5f, line);
		canvas.Rect({px + 262, py + 148, 240, 14}, 5, strong);
		canvas.Rect({px + 262, py + 172, 50, 12}, 4, 0x1fffffff);
		canvas.Rect({px + 318, py + 172, 40, 12}, 4, 0x4da3d63d);
		canvas.Rect({px + 262, py + 196, 76, 24}, 12, 0xfffbf7f5);
		canvas.Rect({px + 346, py + 196, 70, 24}, 12, 0x24ffffff);
		constexpr uint32_t kCovers[4][2] = {{Rgb(0x064e3b), Rgb(0xeab308)}, {Rgb(0x92400e), Rgb(0xeab308)}, {Rgb(0x1d4ed8), Rgb(0xeab308)}, {Rgb(0xb91c1c), Rgb(0x16a34a)}};
		for (int i = 0; i < 4; i++)
		{
			const Box cover = i == 0 ? Box{px + 264, py + 286, 58, 82} : Box{px + 272 + i * 60, py + 296, 52, 72};
			canvas.LinearGradient(cover, 6, kCovers[i][0], kCovers[i][1], cover.x, cover.y, cover.Right(), cover.Bottom());
			if (i == 0)
				canvas.Ring(cover, 6, 2, 0xffffffff);
		}
	}

	void Shell::LayoutConsolePreview(Canvas& canvas, const Box& box)
	{
		// the same, as Console has it on the first side, the Wii U's: a page of tiles, the one in focus framed
		// in its colour with its name over it, the dock under them
		const float px = box.x, py = box.y;
		const uint32_t line = 0x38fbf7f5, strong = 0x99fbf7f5;
		const uint32_t accent = Rgb(0x5aa9ff);
		canvas.RadialGradient(box, 16, 0x80e87f2f, 0x00e87f2f, px + 360, py + 150, 320, 220);
		DrawMark(canvas, px + 42, py + 26, 13);
		canvas.Rect({px + 62, py + 22, 46, 8}, 4, line);
		constexpr System kTiles[5] = {System::GameCube, System::Wii, System::WiiU, System::Switch, System::Switch2};
		for (int i = 0; i < 5; i++)
		{
			const float away = std::abs(i - 2.0f);
			const float size = away < 1 ? 26.0f : 18.0f;
			const Box tile{px + 322 + (i - 2) * 46 - size / 2, py + 25 - size / 2, size, size};
			canvas.PushAlpha(1.0f - 0.22f * away);
			DrawBareConsole(canvas, kTiles[i], tile, i == 2);
			canvas.PopAlpha();
		}
		canvas.Rect({px + 600, py + 14, 86, 22}, 11, 0x14ffffff);
		canvas.Rect({px + 603, py + 17, 40, 16}, 8, 0xfffbf7f5);
		// the page's dots
		canvas.Rect({px + 344, py + 56, 16, 6}, 3, strong);
		canvas.Rect({px + 366, py + 56, 6, 6}, 3, line);
		// two rows of five, some with art and some with just their names
		constexpr uint32_t kCovers[5][2] = {{Rgb(0x65a30d), Rgb(0xeab308)}, {Rgb(0x0ea5e9), Rgb(0x1e3a8a)}, {Rgb(0xdc2626), Rgb(0xf59e0b)},
			{Rgb(0x7c3aed), Rgb(0xc026d3)}, {Rgb(0x0f766e), Rgb(0x5eead4)}};
		constexpr float kSize = 82, kGap = 18, kLeft = (720 - 5 * kSize - 4 * kGap) / 2;
		for (int i = 0; i < 10; i++)
		{
			const Box tile{px + kLeft + (i % 5) * (kSize + kGap), py + 92 + (i / 5) * (kSize + 18), kSize, kSize};
			if (i == 1)
				continue;
			if (i % 3 == 2)
			{
				canvas.Rect(tile, 10, Rgb(0x0f1d3a));
				canvas.Ring(tile, 10, 1, 0x1affffff);
				canvas.Rect({tile.x + 10, tile.Bottom() - 26, 50, 6}, 3, strong);
				canvas.Rect({tile.x + 10, tile.Bottom() - 15, 34, 5}, 2.5f, line);
			}
			else
				canvas.LinearGradient(tile, 10, kCovers[i % 5][0], kCovers[i % 5][1], tile.x, tile.y, tile.Right(), tile.Bottom());
		}
		// the one in focus: lifted, framed, Play under its picture, its name in a bubble over it
		const Box frame{px + kLeft + kSize + kGap - 6, py + 86, kSize + 12, kSize + 26};
		canvas.Shadow(frame, 12, 6, 18, 0x66000000);
		canvas.Rect(frame, 12, accent);
		const Box picture{frame.x + 6, frame.y + 6, kSize, kSize};
		canvas.LinearGradient(picture, 8, kCovers[1][0], kCovers[1][1], picture.x, picture.y, picture.Right(), picture.Bottom());
		canvas.Rect({frame.CentreX() - 16, frame.Bottom() - 13, 32, 5}, 2.5f, 0xfffbf7f5);
		canvas.Rect({frame.CentreX() - 60, py + 66, 120, 16}, 8, 0xf2fbf7f5);
		canvas.Rect({frame.CentreX() - 48, py + 71, 96, 6}, 3, 0x991b0f0a);
		// the arrow to the next page
		canvas.Ring({px + 664, py + 166, 28, 28}, 14, 1.5f, line);
		// the dock
		const Box dock{px + 170, py + 312, 380, 44};
		canvas.Rect(dock, 22, 0x14ffffff);
		canvas.Ring(dock, 22, 1, 0x1affffff);
		for (int i = 0; i < 6; i++)
			canvas.Rect({dock.x + 34 + i * 62 - 7, dock.CentreY() - 7, 14, 14}, 7, i == 0 ? strong : line);
	}

	void Shell::LayoutEsdePreview(Canvas& canvas, const Box& box)
	{
		// ES-DE as its default theme has it, small: a system's art large in the middle, the systems either side,
		// then a system's game list with the focused game's details
		const float px = box.x, py = box.y;
		const uint32_t line = 0x38fbf7f5, strong = 0xb3fbf7f5;
		canvas.LinearGradient(box, 16, Rgb(0x1b1f2a), Rgb(0x0b0d12), px, py, px, box.Bottom());
		canvas.Rect({px + 30, py + 24, 120, 10}, 5, strong);
		canvas.Rect({px + 560, py + 24, 130, 8}, 4, line);
		constexpr System kSystems[5] = {System::N64, System::Snes, System::WiiU, System::Switch, System::N3ds};
		for (int i = 0; i < 5; i++)
		{
			const float away = std::abs(i - 2.0f);
			const float size = away < 1 ? 84.0f : away < 2 ? 54.0f : 40.0f;
			const Box tile{px + 360 + (i - 2) * 130 - size / 2, py + 120 - size / 2, size, size};
			canvas.PushAlpha(1.0f - 0.25f * away);
			DrawBareConsole(canvas, kSystems[i], tile, i == 2);
			canvas.PopAlpha();
		}
		canvas.Rect({px + 300, py + 178, 120, 8}, 4, strong);
		canvas.Rect({px + 320, py + 194, 80, 5}, 2.5f, line);
		canvas.Rect({px + 24, py + 222, 672, 1}, 0, 0x1fffffff);
		for (int i = 0; i < 5; i++)
		{
			const float y = py + 238 + i * 30;
			if (i == 1)
				canvas.Rect({px + 24, y - 6, 380, 26}, 6, 0x2effffff);
			canvas.Rect({px + 36, y + 3, 150.0f + (i % 3) * 40, 7}, 3.5f, i == 1 ? strong : 0x73fbf7f5);
		}
		const Box cover{px + 430, py + 236, 92, 128};
		canvas.LinearGradient(cover, 6, Rgb(0xdc2626), Rgb(0xf59e0b), cover.x, cover.y, cover.Right(), cover.Bottom());
		canvas.Rect({px + 540, py + 240, 140, 8}, 4, strong);
		for (int i = 0; i < 4; i++)
			canvas.Rect({px + 540, py + 262 + i * 16, 150.0f - i * 18, 5}, 2.5f, line);
	}
}
