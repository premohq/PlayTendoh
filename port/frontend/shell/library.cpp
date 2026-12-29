// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PS5-ECAM: the Library, where every side opens, the launcher's one layout (Meyer Oscar's, 6.11).
// Recently played first: the side's games by when they were last played, a row of their box art under
// Today, This week and Earlier, the focused one's name, play time, when it was played and its update
// under the row. Then the Library: Sort (Square) and Search (Triangle), its filters with their counts
// (All, Recently added, Favourites, Graphic packs on) when Settings > Launcher has them on, and every
// game on the side as a list, a row
// each with its cover, its name, when it was played and how it runs; L2 and R2 jump to the previous or
// next letter (or year, or status), an index of the letters at the right for A to Z. On the 3DS side the
// list's first row is Artic Base. Every cover is the whole box art at its own shape, never cut to fit.
// Before there is a game to show (a notice, Cemu starting, the first scan, no games yet) a card says
// why, with what to do (6.1: what Home showed). The theme (ui/theme.h) only changes how it looks.

#include "shell_internal.h"
#include "../collections.h"
#include "../actions.h"
#include "../../app/emulator.h"
#include "../../eden/library.h"
#include "../../eglantine/launch.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <random>

namespace ps5shell
{
	using namespace ui::tokens;
	using namespace ps5actions;

	namespace
	{
		// tr: the Library's orders (Square)
		constexpr const char* kSorts[] = {TrMark("Recently played"), TrMark("A to Z"), TrMark("Release year"), TrMark("How it runs")};

		std::vector<std::string> SortNames()
		{
			std::vector<std::string> names;
			for (const char* sort : kSorts)
				names.push_back(Tr(sort));
			return names;
		}

		constexpr int kRecentMost = 8;
		constexpr float kRecentTop = 218, kRecentHeight = 320, kRecentGap = 22, kRecentWidest = 464;
		constexpr float kCardWidth = 468; // what the one in focus opens beside its cover
		constexpr float kBoxRoom = 16;	  // round its 3D box
		constexpr float kListPitch = 96, kSheetPad = 8;

		int StatusRank(const ps5compat::Report* report)
		{
			if (!report)
				return 4;
			const std::string kind = ps5compat::Kind(report->status);
			return kind == "good" ? 0 : kind == "warn" ? 1 : kind == "bad" ? 2 : 3;
		}

		// a game's facts in a line, the empty ones left out
		std::string Facts(const std::vector<std::string>& facts)
		{
			std::string line;
			for (const std::string& fact : facts)
				if (!fact.empty())
					line += (line.empty() ? "" : " · ") + fact;
			return line;
		}

		// when a game was played, as Recently played groups them: 0 today, 1 this week, 2 earlier
		int Group(int64_t when)
		{
			const int64_t now = std::time(nullptr);
			std::tm today{}, then{};
			const std::time_t t0 = now, t1 = when;
			if (localtime_r(&t0, &today) && localtime_r(&t1, &then) && today.tm_yday == then.tm_yday && today.tm_year == then.tm_year)
				return 0;
			return now - when < 7 * 86400 ? 1 : 2;
		}
	}

	int Shell::LibraryFilters() const
	{
		return (IsWiiU() && m_status.coreReady ? 4 : 3) + (HiddenFilter() >= 0 ? 1 : 0);
	}

	// Hidden, after the others while the side has a game hidden (from the game menu); -1 when it has none
	int Shell::HiddenFilter() const
	{
		for (const Game& game : m_games)
			if (game.entry.hidden)
				return IsWiiU() && m_status.coreReady ? 4 : 3;
		return -1;
	}

	int Shell::LibraryFilter() const
	{
		const int filter = m_settings.ui.libraryFilter[SideIndex()];
		return m_settings.ui.libraryFilters && filter < LibraryFilters() ? filter : 0;
	}

	// the collections this side's games are in (the game menu's Collections), by name
	std::vector<std::string> Shell::LibraryCollections() const
	{
		std::vector<std::string> names;
		for (const Game& game : m_games)
			if (!game.entry.hidden)
				names.insert(names.end(), game.entry.collections.begin(), game.entry.collections.end());
		std::sort(names.begin(), names.end());
		names.erase(std::unique(names.begin(), names.end()), names.end());
		return names;
	}

	// a collection picked to browse: only its games listed, with the filter row on All
	void Shell::ShowCollection(const std::string& name)
	{
		m_libraryCollection[SideIndex()] = name;
		if (!name.empty())
			m_settings.ui.libraryFilter[SideIndex()] = 0;
		m_libraryIndex = 0;
		m_libraryFocusTitle = 0;
		LibraryRefresh();
	}

	int Shell::LibraryTop() const
	{
		return !m_recent.empty() ? 0 : m_settings.ui.libraryFilters ? 1 : 2;
	}

	int Shell::LibraryGame() const
	{
		if (m_libraryZone == 0)
			return m_recentIndex >= 0 && m_recentIndex < (int)m_recent.size() && m_recent[m_recentIndex] < (int)m_games.size() ? m_recent[m_recentIndex] : -1;
		const int at = m_libraryIndex - ArticTiles();
		const int game = at >= 0 && at < (int)m_shelf.size() ? m_shelf[at] : -1;
		return game < (int)m_games.size() ? game : -1; // a list of a side being left has none
	}

	Box Shell::CoverBox(Game& game, float x, float bottom, float height, float maxWidth)
	{
		// the box art's own shape once it has loaded, else its case's: the Wii U's tall, the 3DS's and
		// the DS's a little wider than tall
		const ui::Picture& picture = Front(game);
		float aspect = IsWiiU() ? 0.714f : 1.08f;
		if (picture.texture && picture.width > 0 && picture.height > 0)
			aspect = (float)picture.width / picture.height;
		float w = height * aspect, h = height;
		if (w > maxWidth)
		{
			w = maxWidth;
			h = w / aspect;
		}
		return {x, bottom - h, w, h};
	}

	bool Shell::LibraryState(std::string& kicker, std::string& title, std::string& text, std::vector<std::string>& buttons) const
	{
		buttons.clear();
		if (!Notice().empty())
		{
			kicker = Tr("Setup");
			title = Tr("Something needs attention");
			text = Notice();
			buttons = {Tr("Setup check"), Tr("Diagnostics")};
			return true;
		}
		// while Cemu's library loads, the games the catalogue has are shown (Play waits for it)
		if (!CoreReady() && (!m_status.coreStarting || m_games.empty()))
		{
			kicker = "Wii U";
			title = Tr("Getting ready");
			text = Tr("Loading settings, graphic packs and controllers, then looking for your games.");
			return true;
		}
		if (!m_games.empty())
			return false;
		if (m_scanning)
		{
			kicker = SystemName(m_side);
			title = Tr("Looking for games…");
			text = TrF("In {0}.", ShortPath(GamesFolder(m_side), 60));
			return true;
		}
		const std::string& folder = GamesFolder(m_side);
		// a look for games everywhere going on (discover.cpp): what it is doing
		if (ps5discover::Busy())
		{
			kicker = SystemName(m_side);
			title = Tr("Looking for games…");
			text = DiscoverStatus();
			return true;
		}
		kicker = Tr("Welcome");
		title = Tr("Your games go here");
		// the console's own games (on a Switch 2, eden/library.h): those it has installed, nothing to put anywhere
		if (IsSwitch() && ps5eden::kConsoleGames)
		{
			// tr: the Switch and Switch 2 Library with no games, where the app runs on a Switch 2
			text = Tr("The games installed on this system show here, and start as they do from its home screen.");
			return true;
		}
		// the side's folder still its own: anywhere is fine, Playtendeux finds them
		if (!ps5settings::ChoseGamesFolder(m_settings, SideName(m_side)))
		{
			// tr: the Library of a system with no games yet; {0} is the drop folder, /data/playtendeux
			text = TrF("Put this system's games anywhere on a USB drive or in {0}, in any folder. Playtendeux finds them each time it starts and when you plug in a drive. Or choose a folder of your own.",
				ps5paths::DropFolderName());
			if (IsSwitch() && !IsSwitch2())
				text += " " + TrF("You also need your Switch's keys in {0}/keys and firmware in {0}/firmware.", ps5eden::GameFilesFolder());
			// tr: the empty Library's button: Playtendeux looks on the drives and in /data now
			buttons = {Tr("Look for games"), Tr("Choose a folder"), Tr("Setup check")};
			if (Is3ds())
				buttons.insert(buttons.begin() + 2, Tr("Play from your 3DS")); // Artic Base needs no games here
			return true;
		}
		// tr: {0} is the games folder
		text = IsRetro() ? TrF("Put this system's games in {0}, or choose any folder, such as one on a USB drive. Subfolders are searched too.", folder) : Is3ds() ? TrF("Put your decrypted 3DS games (.3ds, .cci, .cxi, .3dsx, or in .zip, .7z or .rar) in {0}, or choose any folder, such as one on a USB drive.",
							 folder) :
			IsDs()	   ? TrF("Put your DS games (.nds, or in .zip, .7z or .rar) in {0}, or choose any folder, such as one on a USB drive.",
							 folder) :
			// the Switch 2 side's are Lichii's, with its own keys and firmware: the Setup page's words
			IsSwitch2() ? TrF("Put Switch 2 game folders in {0}. Each needs exefs/main and romfs/ (or base/exefs/main and romfs/). Keep updates in the game's folder.", ps5eden::ScanFolder(folder)) + " " +
							  TrF("Put your own prod.keys in {0}/keys. Playtendeux and Lichii do not include keys.", ps5eglantine::DataFolder()) + " " +
							  TrF("Put your own Switch firmware files in {0}/firmware. Playtendeux and Lichii do not include firmware.", ps5eglantine::DataFolder()) :
			// tr: {1} is Eden's game files folder, which has keys/ and firmware/ in it
			IsSwitch2() ? TrF("Put this system's games in {0}, or choose any folder, such as one on a USB drive. Subfolders are searched too.", folder) :
			IsSwitch() ? TrF("Put your Switch games (.nsp or .xci, each alone or in a folder with its update and DLC) in {0}. You also need your Switch's keys in {1}/keys and firmware in {1}/firmware.",
							 ps5eden::ScanFolder(folder), ps5eden::GameFilesFolder()) :
						 TrF("Put your Wii U games (.wua, .wud, .wux, folders with code, content and meta, or in .zip, .7z or .rar) in {0}, or choose any folder, such as one on a USB drive.",
							 folder);
		buttons = {Tr("Choose a folder"), Tr("Setup check")};
		if (Is3ds())
			buttons.insert(buttons.begin() + 1, Tr("Play from your 3DS")); // Artic Base needs no games here
		return true;
	}

	void Shell::LibraryStateUpdate(const ui::Press& press)
	{
		std::string kicker, title, text;
		std::vector<std::string> buttons;
		LibraryState(kicker, title, text, buttons);
		const Button b = press.button;
		const int count = (int)buttons.size();
		if (b == Button::Up || b == Button::Circle)
			FocusBar();
		else if ((b == Button::Left || b == Button::Right) && count > 0)
		{
			m_stateButton = (m_stateButton + (b == Button::Right ? 1 : count - 1)) % count;
			m_feedback.Play(ui::Cue::Focus);
		}
		else if (b == Button::Cross)
		{
			if (count == 0)
			{
				m_feedback.Play(ui::Cue::Denied);
				return;
			}
			m_feedback.Play(ui::Cue::Select);
			// the buttons are in the menus' language: each is told by its words there
			const std::string& chosen = buttons[std::clamp(m_stateButton, 0, count - 1)];
			if (chosen == Tr("Setup check"))
				SetupOpen(false);
			else if (chosen == Tr("Look for games"))
			{
				m_discovery.announce = true;
				DiscoverStart();
			}
			else if (chosen == Tr("Play from your 3DS"))
			{
				m_pageFrom = ScreenId::Library;
				ArticOpen();
			}
			else if (chosen == Tr("Diagnostics"))
			{
				ShowTab(ScreenId::Settings);
				SettingsOpen("diagnostics");
			}
			else
			{
				m_pageFrom = ScreenId::Library;
				m_filesSide = m_side;
				FilesOpen(0);
			}
		}
	}

	void Shell::LibraryStateDraw(Canvas& canvas)
	{
		std::string kicker, title, text;
		std::vector<std::string> buttons;
		LibraryState(kicker, title, text, buttons);
		WantBackdrop(nullptr);
		m_stateButtons.clear();
		canvas.PushAlpha(Enter(1));
		// beside Orbit's dial, under the console's name
		const Box card{Orbit() ? 680.0f : kSafeX, Orbit() ? 340.0f : 300.0f, 1100, 520};
		canvas.Text(Style(kOverlineStyle), card.x, card.y, kicker, Kicker());
		const ui::TextBlock titleBlock = canvas.Text(Style(kDisplayStyle), card.x, card.y + 36, title, kText, card.w, 2);
		const ui::TextBlock textBlock = canvas.Text(Style(kBodyStyle), card.x, card.y + 56 + titleBlock.height, text, Secondary(), 960, 5);
		float x = card.x;
		m_stateButton = std::clamp(m_stateButton, 0, std::max(0, (int)buttons.size() - 1));
		for (int i = 0; i < (int)buttons.size(); i++)
		{
			const Box b = PillButton(canvas, x, card.y + 96 + titleBlock.height + textBlock.height, buttons[i], i == 0, !m_onBar && m_stateButton == i);
			m_stateButtons.push_back(b);
			Target(b, b.h / 2, !m_onBar && m_stateButton == i, [this, i] { m_onBar = false, m_stateButton = i; });
			x += b.w + 20;
		}
		canvas.PopAlpha();
	}

	void Shell::LibraryRefresh()
	{
		const int side = SideIndex();
		const int filter = LibraryFilter();
		const int sort = std::clamp(m_settings.ui.librarySort[side], 0, 3);
		const int focused = LibraryGame();
		if (focused >= 0)
			m_libraryFocusTitle = m_games[focused].entry.game.titleId;
		const int64_t recent = std::time(nullptr) - 30 * 86400;
		const std::string search = Lower(m_search);
		const int hidden = HiddenFilter();
		std::string& collection = m_libraryCollection[side];
		if (!collection.empty())
		{
			const std::vector<std::string> names = LibraryCollections();
			if (!std::binary_search(names.begin(), names.end(), collection))
				collection.clear();
		}
		m_shelf.clear();
		for (int i = 0; i < (int)m_games.size(); i++)
		{
			Game& game = m_games[i];
			if (!ps5collections::Matches(game.entry, collection))
				continue;
			// a hidden game in the Hidden filter alone, and found by a search
			if (hidden >= 0 && filter == hidden ? !game.entry.hidden : game.entry.hidden && search.empty())
				continue;
			if (filter == 1 && game.entry.added < recent)
				continue;
			if (filter == 2 && !game.entry.favourite)
				continue;
			if (filter == 3 && IsWiiU() && filter != hidden)
			{
				if (game.packsOn < 0) // none known while Cemu's library loads; asked again once it has
					game.packsOn = m_status.coreReady ? ps5emu::EnabledGraphicPackCount(game.entry.game.titleId) : 0;
				if (game.packsOn == 0)
					continue;
			}
			// the keyboard's letters are Latin: a name in another script is found by GameTDB's English one too
			if (!search.empty() && Lower(game.entry.game.name).find(search) == std::string::npos && Lower(game.shown).find(search) == std::string::npos &&
				Lower(game.info.title).find(search) == std::string::npos)
				continue;
			m_shelf.push_back(i);
		}
		std::stable_sort(m_shelf.begin(), m_shelf.end(), [&](int a, int b) {
			const Game& x = m_games[a];
			const Game& y = m_games[b];
			switch (sort)
			{
			case 0:
				if (x.entry.lastPlayed != y.entry.lastPlayed)
					return x.entry.lastPlayed > y.entry.lastPlayed;
				break;
			case 2:
				if (x.year != y.year)
					return (x.year ? x.year : -1) > (y.year ? y.year : -1);
				break;
			case 3:
				if (StatusRank(x.report) != StatusRank(y.report))
					return StatusRank(x.report) < StatusRank(y.report);
				break;
			default: break;
			}
			return x.sortName < y.sortName;
		});
		// the focus stays on the game it was on (or goes to the one asked for: the one played last)
		const int offset = ArticTiles();
		if (m_libraryIndex < 0 && !m_shelf.empty())
			m_libraryIndex = offset; // the first game, unless the one asked for is found below
		m_libraryIndex = std::clamp(m_libraryIndex, 0, std::max(0, (int)m_shelf.size() + offset - 1));
		for (int i = 0; i < (int)m_shelf.size(); i++)
			if (m_games[m_shelf[i]].entry.game.titleId == m_libraryFocusTitle)
				m_libraryIndex = i + offset;

		// Recently played: the games last played, the last first; the focus on its game, else on the one asked for
		m_recent.clear();
		for (int i = 0; i < (int)m_games.size(); i++)
			if (m_games[i].entry.lastPlayed > 0 && !m_games[i].entry.hidden)
				m_recent.push_back(i);
		std::stable_sort(m_recent.begin(), m_recent.end(), [&](int a, int b) { return m_games[a].entry.lastPlayed > m_games[b].entry.lastPlayed; });
		if ((int)m_recent.size() > kRecentMost)
			m_recent.resize(kRecentMost);
		m_recentIndex = 0;
		for (int i = 0; i < (int)m_recent.size(); i++)
			if (m_games[m_recent[i]].entry.game.titleId == m_libraryFocusTitle)
				m_recentIndex = i;
		m_libraryZone = std::max(m_libraryZone, LibraryTop());
		if (m_libraryZone == 1 && !m_settings.ui.libraryFilters)
			m_libraryZone = 2;
	}

	// Surprise me: the focus on a game of the list as it is (its filter and search, no hidden game), by
	// chance, never the one it is on when there are others
	void Shell::SurpriseMe()
	{
		if (m_shelf.empty())
		{
			m_feedback.Play(ui::Cue::Denied);
			return;
		}
		static std::mt19937 chance{std::random_device{}()};
		const int offset = ArticTiles();
		int pick = (int)(chance() % m_shelf.size());
		if (m_shelf.size() > 1 && m_libraryZone == 2 && pick + offset == m_libraryIndex)
			pick = (pick + 1) % (int)m_shelf.size();
		m_libraryZone = 2;
		m_libraryIndex = pick + offset;
		const Game& game = m_games[m_shelf[pick]];
		m_libraryFocusTitle = game.entry.game.titleId;
		m_feedback.Play(ui::Cue::Select);
		// tr: Surprise me's answer: {0} is the game it picked, now in focus in the Library
		Toast(TrF("How about {0}?", game.shown));
	}

	void Shell::OpenSort()
	{
		// the orders, then Surprise me, which goes to a game of the list by chance and keeps the order
		const int side = SideIndex();
		std::vector<std::string> choices = SortNames();
		// tr: the last choice of the Library's Sort list: a game of the list picked by chance, the order kept
		choices.push_back(Tr("Surprise me"));
		// Orbit, a console's own menu, or the filters off: the collections are picked here, not on the filter row
		const bool collections = (Orbit() || ConsoleMenu() || !m_settings.ui.libraryFilters) && !LibraryCollections().empty();
		if (collections)
			choices.push_back(Tr("Collections"));
		OpenPicker(TrC("tab", "Library"), Tr("Sort"), choices, m_settings.ui.librarySort[side], [this, side](int choice) {
			if (choice == (int)std::size(kSorts))
			{
				SurpriseMe();
				return;
			}
			if (choice == (int)std::size(kSorts) + 1)
			{
				OpenCollections();
				return;
			}
			m_settings.ui.librarySort[side] = choice;
			SaveSettings();
			LibraryRefresh();
		});
	}

	void Shell::LibraryUpdate(const ui::Press& press)
	{
		if (m_timelineStop)
		{
			TimelineStopUpdate(press); // the console lists' Timeline (timeline.cpp)
			return;
		}
		if (Orbit() && OrbitUpdate(press))
			return;
		if (ConsoleMenu() && ConsoleMenuUpdate(press))
			return;
		const Button b = press.button;
		{
			std::string kicker, title, text;
			std::vector<std::string> buttons;
			if (LibraryState(kicker, title, text, buttons))
			{
				LibraryStateUpdate(press);
				return;
			}
		}
		const int side = SideIndex();
		const int offset = ArticTiles();
		const int total = (int)m_shelf.size() + offset;
		const int top = LibraryTop();
		const bool filters = m_settings.ui.libraryFilters;
		m_libraryZone = std::max(m_libraryZone, top);
		if (m_libraryZone == 1 && !filters)
			m_libraryZone = 2;
		// from one of the Library's parts to the next (Recently played, the filters, the games): a fresh press only, so a
		// held Up or Down stops at the end of the part it scrolls through
		auto zone = [&](int to) {
			if (press.repeat)
			{
				m_feedback.Play(ui::Cue::Edge, true);
				return;
			}
			m_libraryZone = to;
			m_feedback.Play(ui::Cue::Focus);
		};
		switch (b)
		{
		case Button::Square: OpenSort(); return;
		case Button::Triangle: OpenKeyboard(); return;
		case Button::Circle:
			// the search let go, then up to the top, then the bar: the Library is where a side opens
			if (!m_libraryCollection[side].empty() && m_search.empty())
			{
				ShowCollection("");
				m_feedback.Play(ui::Cue::Back);
				return;
			}
			if (!m_search.empty())
			{
				m_search.clear();
				LibraryRefresh();
				m_feedback.Play(ui::Cue::Back);
			}
			else if (m_libraryZone > top)
			{
				m_libraryZone = top;
				m_feedback.Play(ui::Cue::Back);
			}
			else
				FocusBar();
			return;
		case Button::Options:
			if (LibraryGame() >= 0)
				OpenGameMenu(LibraryGame());
			return;
		case Button::Cross:
			if (m_libraryZone == 1)
			{
				if (total > 0)
					zone(2);
				else
					m_feedback.Play(ui::Cue::Edge, press.repeat);
			}
			else if (m_libraryZone == 2 && m_libraryIndex < offset)
			{
				m_feedback.Play(ui::Cue::Select);
				m_pageFrom = ScreenId::Library;
				ArticOpen();
			}
			else if (LibraryGame() >= 0)
				Launch(LibraryGame());
			else
				m_feedback.Play(ui::Cue::Denied);
			return;
		default: break;
		}
		if (m_libraryZone == 0)
		{
			switch (b)
			{
			case Button::Left:
			case Button::Right:
			{
				const int next = m_recentIndex + (b == Button::Right ? 1 : -1);
				if (next < 0 || next >= (int)m_recent.size())
					m_feedback.Play(ui::Cue::Edge, press.repeat);
				else
				{
					m_recentIndex = next;
					m_feedback.Play(ui::Cue::Focus);
				}
				break;
			}
			case Button::Up: FocusBar(); break;
			case Button::Down:
				if (filters || total > 0)
					zone(filters ? 1 : 2);
				else
					m_feedback.Play(ui::Cue::Edge, press.repeat);
				break;
			default: break;
			}
		}
		else if (m_libraryZone == 1)
		{
			int& filter = m_settings.ui.libraryFilter[side];
			switch (b)
			{
			case Button::Left:
			case Button::Right:
			{
				// the filters, then a pill for each collection
				const std::vector<std::string> names = LibraryCollections();
				const int filters = LibraryFilters();
				const auto it = std::find(names.begin(), names.end(), m_libraryCollection[side]);
				const int at = it != names.end() ? filters + (int)(it - names.begin()) : LibraryFilter();
				const int next = at + (b == Button::Right ? 1 : -1);
				if (next < 0 || next >= filters + (int)names.size())
					m_feedback.Play(ui::Cue::Edge, press.repeat);
				else
				{
					if (next < filters)
					{
						filter = next;
						m_libraryCollection[side].clear();
					}
					else
						m_libraryCollection[side] = names[next - filters];
					if (next >= filters)
						filter = 0;
					SaveSettings();
					m_libraryIndex = 0;
					m_libraryFocusTitle = 0;
					LibraryRefresh();
					m_feedback.Play(ui::Cue::Focus);
				}
				break;
			}
			case Button::Up:
				if (top == 0)
					zone(0);
				else
					FocusBar();
				break;
			case Button::Down:
				if (total > 0)
					zone(2);
				else
					m_feedback.Play(ui::Cue::Edge, press.repeat);
				break;
			default: break;
			}
		}
		else if (total > 0)
		{
			int& at = m_libraryIndex;
			at = std::clamp(at, 0, total - 1);
			auto move = [&](int to) {
				to = std::clamp(to, 0, total - 1);
				if (to == at)
					m_feedback.Play(ui::Cue::Edge, press.repeat);
				else
				{
					at = to;
					m_feedback.Play(ui::Cue::Focus);
				}
			};
			// held, it goes faster the longer it is held (ui::Stride): a thousand games are seconds away
			switch (b)
			{
			case Button::Up:
				if (at > 0)
					move(at - ui::Stride(press));
				else if (top < 2)
					zone(filters ? 1 : 0);
				else
					FocusBar();
				break;
			case Button::Down: move(at + ui::Stride(press)); break;
			default: break;
			}
		}
		else if (b == Button::Up)
		{
			if (top < 2)
				zone(filters ? 1 : 0);
			else
				FocusBar();
		}
		if (LibraryGame() >= 0)
			m_libraryFocusTitle = m_games[LibraryGame()].entry.game.titleId;
	}

	void Shell::DrawFoot(Canvas& canvas, bool list)
	{
		// the list fades into the page under its last row seen, over the hints; from one console's list to the
		// next's it stays, as the page does
		if (m_footFrame + 1 != m_frames)
			m_foot.Snap(list ? 1.0f : 0.0f);
		else if (list != (m_foot.to > 0))
			m_foot.Go(list ? 1.0f : 0.0f, m_now, m_settings.ui.reduceMotion ? kReducedSeconds : kTextInSeconds);
		m_footFrame = m_frames;
		if (const float shown = m_foot.Value(m_now); shown > 0)
			canvas.LinearGradient({0, 880, 1920, 200}, 0, ui::SetAlpha(kInk0, 0), ui::SetAlpha(kInk0, shown), 0, 880, 0, 1020);
	}

	void Shell::LibraryCard(Canvas& canvas, Game& game, const Box& card)
	{
		// The game in focus, beside its cover in Recently played: how it runs, its name, who made it and when or
		// its region, its play time, when it was last played, its update and DLC, and what Cross and Options do
		// with it. Glass and words, nothing behind them
		const float x = card.x + 30, width = card.w - 30 - 28;
		const float buttons = card.Bottom() - 26 - 56;
		float y = card.y + 26;
		if (game.report)
		{
			Chip(canvas, x, y, TrC("status", game.report->status), ps5compat::Kind(game.report->status), 34);
			y += 34 + 16;
		}
		ui::TextStyle nameStyle = Style({32, ui::Weight::SemiBold, 1.1f});
		nameStyle.size = m_fonts.Fit(nameStyle, game.shown, width, 2, nameStyle.size * 0.72f, 1);
		y += canvas.Text(nameStyle, x, y, game.shown, kText, width, 2).height + 14;
		std::vector<std::string> added;
		const ps5emu::Game& entry = game.entry.game;
		if (IsWiiU() && entry.hasUpdate)
			// tr: the update a Wii U game has installed ({0}: its version, as 208)
			added.push_back(TrF("Update v{0}", entry.version));
		else if (IsSwitch() && entry.hasUpdate && !entry.versionName.empty())
			added.push_back(TrF("Update v{0}", entry.versionName)); // a Switch game's, as it shows it (1.2.0)
		if (entry.dlcCount)
			added.push_back(TrP(entry.dlcCount, "{0} DLC", "{0} DLC"));
		// as many lines as there is room for, what the player did with it first
		const ui::TextStyle style = Style({20, ui::Weight::Medium, 1.0f});
		for (const std::string& line : {Facts({Played(game), LastPlayedWords(game.entry.lastPlayed)}), Facts(added), About(game)})
		{
			if (line.empty() || y + style.size > buttons - 12)
				continue;
			y += canvas.Text(style, x, y, line, Secondary(), width, 1).height + 10;
		}
		const Box play = PillButton(canvas, x, buttons, Tr("Play"), true, false, Icon::Cross, true, 56, width * 0.5f);
		const Box options = PillButton(canvas, play.Right() + 14, buttons, Tr("Options"), false, false, Icon::Options, true, 56, card.Right() - 24 - play.Right() - 14);
		KeyTarget(play, Button::Cross);
		KeyTarget(options, Button::Options);
	}

	void Shell::LibraryRecent(Canvas& canvas)
	{
		// Recently played: its box art in a row, and the one in focus open, its cover on a card with the rest of
		// it beside (6.0 had that card apart, at the row's end). A step closes the one and opens the next
		constexpr float kRight = 1920 - kSafeX, kBottom = kRecentTop + kRecentHeight;
		const int total = (int)m_recent.size(), at = std::clamp(m_recentIndex, 0, total - 1);
		canvas.Text(Style({32, ui::Weight::SemiBold, 1.0f}), kSafeX, 130, Tr("Recently played"), kText, 900, 1);
		// open while the row has the focus, or had it before the bar; the list below it has rows of its own words
		const bool zone = m_libraryZone == 0;
		if (zone && !m_onBar)
			WheelAcross();
		std::vector<float> widths(total), opens(total);
		for (int i = 0; i < total; i++)
		{
			Game& g = m_games[m_recent[i]];
			widths[i] = CoverBox(g, 0, kBottom, kRecentHeight, kRecentWidest).w;
			opens[i] = FocusMix(FocusKey(g.entry.game.path.string(), (uint64_t)m_side + 101), zone && i == at);
		}
		Slide(m_recentRail, FocusKey("recent", (uint64_t)m_side * 64 + (uint64_t)total), at, total, kSafeX, kRight, kRecentGap,
			[&](int i) { return widths[i] + (zone && i == at ? kCardWidth : 0) + kRecentGap; },
			[&](int i) { return widths[i] + opens[i] * kCardWidth + kRecentGap; });
		std::vector<float> lefts(total);
		lefts[at] = m_recentRail.left.value;
		for (int i = at + 1; i < total; i++)
			lefts[i] = lefts[i - 1] + widths[i - 1] + opens[i - 1] * kCardWidth + kRecentGap;
		for (int i = at - 1; i >= 0; i--)
			lefts[i] = lefts[i + 1] - widths[i] - opens[i] * kCardWidth - kRecentGap;

		// tr: when the games in Recently played were last played: the labels over the row
		const char* groups[3] = {Tr("Today"), Tr("This week"), Tr("Earlier")};
		float limit = 1e6f; // a label whose first games have gone by stays at the row's left until the next comes to it
		for (int i = total - 1; i >= 0; i--)
		{
			const int group = Group(m_games[m_recent[i]].entry.lastPlayed);
			if (i > 0 && Group(m_games[m_recent[i - 1]].entry.lastPlayed) == group)
				continue;
			const ui::TextBlock label = m_fonts.Layout(Style(kOverlineStyle), groups[group]);
			const float x = std::min(std::max(lefts[i], kSafeX), limit - label.width - 28);
			canvas.PushAlpha(std::clamp(1 - (kSafeX - x) / (label.width + 28), 0.0f, 1.0f));
			canvas.Text(label, x, kRecentTop - 34, Secondary());
			canvas.PopAlpha();
			limit = x;
		}

		canvas.PushClip({0, 116, 1920, kBottom + 100 - 116});
		for (int pass = 0; pass < 2; pass++) // the one open, or opening, over its neighbours' shadows
			for (int i = 0; i < total; i++)
			{
				const float open = opens[i];
				if ((pass == 1) != (open > 0.002f) || lefts[i] > 1920 + 40 || lefts[i] + widths[i] + open * kCardWidth < -60)
					continue;
				Game& g = m_games[m_recent[i]];
				const Box cover = CoverBox(g, lefts[i], kBottom, kRecentHeight, kRecentWidest);
				const bool focused = zone && i == at && !m_onBar;
				if (pass == 0)
				{
					DrawCover(canvas, g, cover, false, 0, true);
					Target(cover, kRadiusCover, false, [this, i] { m_onBar = false, m_libraryZone = 0, m_recentIndex = i; }, Button::Count);
					continue;
				}
				const float radius = kRadiusCard * 0.8f;
				const Box tile{cover.x, kRecentTop, cover.w + kCardWidth * open, kRecentHeight};
				const bool light = LightGround();
				canvas.PushAlpha(std::min(1.0f, open * 1.6f)); // gone by the time it has closed
				canvas.Shadow(tile, radius, 16, 50, ui::SetAlpha(light ? kText : 0xff000000, (light ? 0.24f : 0.5f) * open));
				Panel(canvas, tile, radius);
				if (focused && !m_settings.ui.highContrast)
					canvas.LinearGradient(tile, radius, ui::SetAlpha(Accent(), (light ? 0.16f : 0.24f) * open), ui::SetAlpha(Accent(), 0.03f), cover.Right(), tile.y,
						cover.Right() + kCardWidth, tile.Bottom());
				canvas.PopAlpha();
				// the words once there is room for them
				const float words = std::clamp((open - 0.45f) / 0.55f, 0.0f, 1.0f);
				if (words > 0)
				{
					canvas.PushClip(tile, radius);
					canvas.PushAlpha(words);
					canvas.PushOffset(m_settings.ui.reduceMotion ? 0.0f : -24 * (1 - words), 0);
					LibraryCard(canvas, g, {cover.Right(), tile.y, kCardWidth, tile.h});
					canvas.PopOffset();
					canvas.PopAlpha();
					canvas.PopClip();
				}
				DrawCover(canvas, g, Box3d(g) ? cover.Inset(kBoxRoom * open) : cover, false, 0, open < 0.5f); // a 3D box stands clear of the card's edge
				if (focused)
				{
					uint32_t glow = g.entry.ambient[0] ? g.entry.ambient[0] : Cover(g).ambient[0];
					Focus(tile, radius, ui::Mix(glow ? glow : Accent(), 0xffffffff, 0.25f) | 0xff000000, true);
				}
			}
		canvas.PopClip();
	}

	void Shell::LibraryDraw(Canvas& canvas)
	{
		if (m_timelineStop)
		{
			DrawFoot(canvas, false);
			TimelineStopDraw(canvas); // the console lists' Timeline (timeline.cpp)
			return;
		}
		if (Orbit())
		{
			OrbitDraw(canvas);
			return;
		}
		if (ConsoleMenu())
		{
			ConsoleMenuDraw(canvas);
			return;
		}
		DrawBar(canvas, true);
		{
			std::string kicker, title, text;
			std::vector<std::string> buttons;
			if (LibraryState(kicker, title, text, buttons))
			{
				DrawFoot(canvas, m_arriveBy >= 0 && m_foot.to > 0); // (kept while a new console's first games are found)
				const Turning turning(*this, canvas);
				LibraryStateDraw(canvas);
				return;
			}
		}
		const int side = SideIndex();
		const int offset = ArticTiles();
		const int total = (int)m_shelf.size() + offset;
		const bool recent = !m_recent.empty(), filters = m_settings.ui.libraryFilters;
		m_libraryZone = std::max(m_libraryZone, LibraryTop());
		const float headTop = recent ? kRecentTop + kRecentHeight + 44 : 132.0f, filterTop = headTop + 62, listTop = filterTop + (filters ? 72 : 4) + kSheetPad;
		const int game = LibraryGame();
		WantBackdrop(game >= 0 ? &m_games[game] : nullptr);

		// the page scrolls as one: past the list's first row, Recently played goes up and away, the
		// Library's heading at the top; then only as far as the focused row needs to be seen
		float target = m_libraryScroll.target;
		if (m_libraryZone < 2 || m_libraryIndex == 0)
			target = 0;
		else
		{
			const float rowTop = listTop + m_libraryIndex * kListPitch, rowBottom = rowTop + kListPitch;
			if (rowBottom - target > 960)
				target = rowBottom - 960;
			if (rowTop - target < 204)
				target = rowTop - 204;
			target = std::max(target, headTop - 132);
		}
		m_libraryScroll.target = target;
		m_libraryScroll.omega = m_settings.ui.reduceMotion ? 60.0f : kScrollOmega;
		m_libraryScroll.Update(m_dt);
		const float scroll = m_libraryScroll.value;

		canvas.PushAlpha(Enter(1));
		std::optional<Turning> turning(std::in_place, *this, canvas); // what is the console's goes and comes with it
		canvas.PushClip({0, 116, 1920, 964});
		canvas.PushOffset(0, -scroll);
		const ui::TextStyle heading = Style({32, ui::Weight::SemiBold, 1.0f});
		const ui::TextStyle tool = Style({24, ui::Weight::Medium, 1.0f});

		if (recent)
			LibraryRecent(canvas);

		// the Library: its heading and count, Sort and Search at the right
		const std::string& collection = m_libraryCollection[side];
		const ui::TextBlock title = canvas.Text(heading, kSafeX, headTop, collection.empty() ? std::string(TrC("tab", "Library")) : collection, kText, 600, 1);
		const int listed = (int)std::count_if(m_games.begin(), m_games.end(), [&](const Game& g) {
			return !g.entry.hidden && ps5collections::Matches(g.entry, collection);
		}); // as All counts them
		// tr: how many games the Library has
		const ui::TextBlock count = canvas.Text(tool, kSafeX + title.width + 24, headTop + 9, TrP(listed, "{0} game", "{0} games"), Tertiary(), 300, 1);
		if (m_scanning)
			canvas.Text(Style(kCaptionStyle), kSafeX + title.width + 24 + count.width + 24, headTop + 11, Tr("Looking for new games…"), Tertiary(), 360, 1);
		else if (m_status.lastLook[side])
			// tr: the Library's list is the one found on the network share last time (#75); Look for games now is in Settings > Game files
			canvas.Text(Style(kCaptionStyle), kSafeX + title.width + 24 + count.width + 24, headTop + 11, Tr("From the last search"), Tertiary(), 360, 1);
		{
			// Sort and Search as the buttons they are, each with its own
			float right = 1920 - kSafeX;
			auto button = [&](Icon icon, const std::string& words, bool on) {
				const ui::TextBlock text = m_fonts.Layout(tool, words, 520, 1);
				const Box pill{right - text.width - 18 - 30 - 10 - 22, headTop - 4, text.width + 18 + 30 + 10 + 22, 46};
				Glass(canvas, pill, pill.h / 2, on ? ui::SetAlpha(Accent(), 0.22f) : Surface(), 0.8f);
				if (on)
					canvas.Ring(pill, pill.h / 2, 1.5f, ui::SetAlpha(Accent(), 0.5f));
				canvas.Draw(icon, {pill.x + 18, pill.CentreY() - 15, 30, 30}, kText);
				canvas.Text(text, pill.x + 58, pill.CentreY() - text.height * 0.5f, kText);
				right = pill.x - 12;
			};
			button(Icon::Triangle, m_search.empty() ? std::string(Tr("Search")) : TrF("Search: {0}", m_search), !m_search.empty());
			button(Icon::Square, TrF("Sort: {0}", Tr(kSorts[std::clamp(m_settings.ui.librarySort[side], 0, 3)])), false);
		}

		// the filters, with their counts (Settings > Launcher)
		if (filters)
		{
			const int64_t added = std::time(nullptr) - 30 * 86400;
			const int hidden = HiddenFilter();
			int counts[5] = {0, 0, 0, 0, 0};
			for (Game& g : m_games)
			{
				if (g.entry.hidden)
				{
					counts[4]++;
					continue;
				}
				counts[0]++;
				counts[1] += g.entry.added >= added;
				counts[2] += g.entry.favourite;
				counts[3] += g.packsOn > 0;
			}
			// tr: the Library's filters, each with its count after it
			const char* names[5] = {TrC("filter", "All"), Tr("Recently added"), Tr("Favourites"), Tr("Graphic packs on"),
				// tr: the Library's filter of the games hidden from its list (the game menu's Hide from the Library)
				TrC("filter", "Hidden")};
			if (hidden >= 0)
			{
				// Hidden in the place after the others (the Wii U's Graphic packs on, or Favourites)
				names[hidden] = names[4];
				counts[hidden] = counts[4];
			}
			// then a pill for each collection, with its games on this side
			std::vector<std::string> pills(names, names + LibraryFilters());
			std::vector<int> numbers(counts, counts + LibraryFilters());
			const std::vector<std::string> collections = LibraryCollections();
			for (const std::string& name : collections)
			{
				pills.push_back(name);
				numbers.push_back((int)std::count_if(m_games.begin(), m_games.end(), [&](const Game& g) {
					return !g.entry.hidden && ps5collections::Matches(g.entry, name);
				}));
			}
			const int count = (int)pills.size();
			const auto chosen = std::find(collections.begin(), collections.end(), m_libraryCollection[side]);
			const int filter = chosen != collections.end() ? LibraryFilters() + (int)(chosen - collections.begin()) : LibraryFilter();
			ui::TextStyle pillStyle = Style({24, ui::Weight::Medium, 1.0f});
			ui::TextStyle countStyle = Style({20, ui::Weight::SemiBold, 1.0f, 0, false, true});
			auto filtersWidth = [&] {
				float width = 0;
				for (int i = 0; i < count; i++)
					width += 24 + m_fonts.Width(pillStyle, pills[i]) + 12 + m_fonts.Width(countStyle, std::to_string(numbers[i])) + 24 + 14;
				return width;
			};
			// a step smaller at a time in a language whose words do not fit the row
			for (int step = 0; step < 6 && filtersWidth() > 1920 - 2 * kSafeX; step++)
			{
				pillStyle.size -= 2;
				countStyle.size -= 1;
			}
			float x = kSafeX;
			for (int i = 0; i < count; i++)
			{
				const bool on = i == filter;
				const std::string number = i == 3 && i != hidden && counts[3] == 0 ? "" : std::to_string(numbers[i]);
				const float w = 24 + m_fonts.Width(pillStyle, pills[i]) + (number.empty() ? 0 : 12 + m_fonts.Width(countStyle, number)) + 24;
				const Box pill{x, filterTop, w, 48};
				Glass(canvas, pill, 24, on ? ui::SetAlpha(Accent(), 0.22f) : Surface(), 0.7f);
				if (on)
					canvas.Ring(pill, 24, 1.5f, ui::SetAlpha(Accent(), 0.5f));
				const ui::TextBlock text = m_fonts.Layout(pillStyle, pills[i]);
				canvas.Text(text, x + 24, pill.CentreY() - text.height * 0.5f, on ? kText : Secondary());
				if (!number.empty())
				{
					const ui::TextBlock digits = m_fonts.Layout(countStyle, number);
					canvas.Text(digits, x + 24 + text.width + 12, pill.CentreY() - digits.height * 0.5f, on ? Accent() : Tertiary());
				}
				if (!m_onBar && m_libraryZone == 1 && on)
					Focus(pill, 24);
				if (!on)
					Target(pill, 24, false, [this] { m_onBar = false, m_libraryZone = 1; }, i > filter ? Button::Right : Button::Left, std::abs(i - filter));
				x += w + 14;
			}
		}

		// the list
		if (total == 0)
		{
			const int filter = LibraryFilter();
			canvas.Text(Style(kBodyStyle), kSafeX, listTop + 10,
				!m_search.empty() ? TrF("Nothing matches “{0}”. Circle clears the search.", m_search) :
				m_scanning		  ? std::string(Tr("Looking for games…")) :
				filter == 2		  ? std::string(Tr("Press Options on a game and choose Favourite to add it here.")) :
				filter			  ? std::string(Tr("All shows every game.")) :
									std::string(Tr("No games yet. See Settings > Game files.")),
				Secondary(), 1200, 2);
		}
		else
			// the list on one sheet of glass, its rows ruled apart, the one in focus lit in its console's colour
			Glass(canvas, {kSafeX, listTop - kSheetPad, 1920 - 2 * kSafeX, total * kListPitch + 2 * kSheetPad}, kRadiusCard + kSheetPad, Surface(), 0.8f);
		for (int index = 0; index < total; index++)
		{
			const float rowTop = listTop + index * kListPitch;
			if (rowTop - scroll > 1080 || rowTop + kListPitch - scroll < 116)
				continue;
			const bool focused = !m_onBar && m_libraryZone == 2 && index == m_libraryIndex;
			// a row each: a small cover, its name and what it is, play time and when it was played, how it runs
			const Box row{kSafeX + kSheetPad, rowTop, 1920 - 2 * kSafeX - 2 * kSheetPad, kListPitch};
			Game* g = index < offset ? nullptr : &m_games[m_shelf[index - offset]];
			const float mix = FocusMix(FocusKey(g ? g->entry.game.path.string() : "artic", (uint64_t)m_side + 201), focused);
			if (index > 0 && !focused && !(m_libraryZone == 2 && !m_onBar && index == m_libraryIndex + 1))
				canvas.Rect({row.x + 120, rowTop - 0.5f, row.w - 120 - 16, 1}, 0, Wash(0.10f));
			if (mix > 0.002f)
			{
				// the one in focus in its console's colour, strongest by its cover
				const uint32_t accent = Accent();
				canvas.LinearGradient(row, kRadiusCard, ui::SetAlpha(accent, (LightGround() ? 0.24f : 0.34f) * mix), ui::SetAlpha(accent, 0.08f * mix),
					row.x, row.y, row.x + row.w * 0.6f, row.y);
			}
			if (focused)
				Focus(row, kRadiusCard, index < offset ? kN3ds : 0);
			GameTarget(row, kRadiusCard, index, focused);
			constexpr float kName = 124, kWhen = 1160; // where its name and its play time start
			const ui::TextStyle nameStyle = Style({26, ui::Weight::SemiBold, 1.0f}), lineStyle = Style({20, ui::Weight::Regular, 1.0f});
			// two lines about the row's middle, or the one there is
			auto lines = [&](float at, float width, const std::string& first, const ui::TextStyle& style, const std::string& second) {
				const ui::TextBlock top = m_fonts.Layout(style, first, width, 1);
				const ui::TextBlock under = m_fonts.Layout(lineStyle, second, width, 1);
				const float gap = first.empty() || second.empty() ? 0.0f : 10.0f;
				const float height = (first.empty() ? 0.0f : top.height) + gap + (second.empty() ? 0.0f : under.height);
				float y = row.CentreY() - height * 0.5f;
				if (!first.empty())
					canvas.Text(top, at, y, kText), y += top.height + gap;
				if (!second.empty())
					canvas.Text(under, at, y, Secondary());
			};
			if (!g)
			{
				// Artic Base: a game from your 3DS
				lines(row.x + kName, 1000, Tr("Play from your 3DS"), nameStyle, Tr("Artic Base, over your network"));
				continue;
			}
			const Box cover = CoverBox(*g, row.x + 14, row.CentreY() + 38, 76, 92);
			DrawCover(canvas, *g, cover.Offset((92 - cover.w) * 0.5f, (cover.h - 76) * 0.5f), false, 0);
			lines(row.x + kName, kWhen - kName - 40, g->shown, nameStyle, About(*g));
			// the facts in a column of their own, so they are read down the list
			lines(row.x + kWhen, 300, Played(*g), Style({24, ui::Weight::Medium, 1.0f}), LastPlayedWords(g->entry.lastPlayed));
			if (g->report)
			{
				const std::string status = TrC("status", g->report->status);
				const char* kind = ps5compat::Kind(g->report->status);
				Chip(canvas, row.Right() - 20 - ChipWidth(status, kind), row.CentreY() - 18, status, kind, 36);
			}
		}
		canvas.PopOffset();
		canvas.PopClip();

		turning.reset();
		DrawFoot(canvas, true);
		turning.emplace(*this, canvas);
		const float viewTop = std::max(listTop - scroll, 196.0f), view = 960 - viewTop;
		std::vector<char> letters;
		if (m_settings.ui.librarySort[side] == 1 && m_shelf.size() > 12 && view > 160)
			for (int index : m_shelf)
			{
				const char c = m_games[index].sortName.empty() ? '#' : (char)std::toupper((unsigned char)m_games[index].sortName[0]);
				const char letter = std::isalpha((unsigned char)c) ? c : '#';
				if (std::find(letters.begin(), letters.end(), letter) == letters.end())
					letters.push_back(letter);
			}
		if (letters.size() > 1) // (names all in another script would have the one #)
		{
			// sorted A to Z: an index of the letters at the right, the focused game's lit
			const char current = game >= 0 && !m_games[game].sortName.empty() && std::isalpha((unsigned char)m_games[game].sortName[0]) ?
				(char)std::toupper((unsigned char)m_games[game].sortName[0]) :
				'#';
			const float step = std::min(25.0f, (view - 20) / letters.size());
			float y = viewTop + (view - letters.size() * step) / 2;
			for (char letter : letters)
			{
				const bool on = letter == current && game >= 0 && m_libraryZone == 2;
				if (on)
					canvas.Rect({1864 - 15, y - 2, 30, 30}, 15, Accent());
				canvas.Text(Style({18, ui::Weight::SemiBold, 1.0f}), 1864, y + 6, std::string(1, letter), on ? kInk1 : Tertiary(), 0, 0, ui::Align::Centre);
				y += step;
			}
		}
		else
		{
			// where in the list the page is: a thin bar at the right, while it has more than is seen
			const float content = total * kListPitch;
			if (total > 0 && content > view + 1 && view > 80)
			{
				const float seen = std::clamp(scroll + viewTop - listTop, 0.0f, content - view);
				const float thumb = std::max(48.0f, view * view / content);
				const float x = 1920 - 52 - 4;
				canvas.Rect({x, viewTop, 4, view}, 2, Wash(0.08f));
				canvas.Rect({x, viewTop + (view - thumb) * seen / std::max(1.0f, content - view), 4, thumb}, 2, Wash(0.4f));
			}
		}
		turning.reset();
		canvas.PopAlpha();
	}
}
