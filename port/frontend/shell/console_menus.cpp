// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendoh: the Library's third layout, Console: each side drawn as its console's own menu laid out its
// games, where the side has one; a side without one yet is drawn as Classic. The bar, the backdrop and
// the Library underneath stay the app's: its order, its search, its game menu, Cross to play.
//
// The Wii U's is the first: its games as tiles of glass, five by three a page, the pages side by side
// (Left and Right at a page's edge go on to the next), a dot for each page over them and an arrow at each
// side with a page beyond it. The tile in focus lifts, its frame turns the side's colour with Play under
// its picture, and its game's name is in a bubble over it. Under the tiles, a dock of what the Library has
// besides its games: Search, Sort, Surprise me, Collections, Updates and DLC, the Timeline and Settings.
//
// The Switch's: its games in one row of big tiles from the left, scrolled as little as keeps the one in
// focus in view. That one is framed in the side's colour, a little apart from it, with its game's name over
// it in that colour. Under the row, the dock's tools as round buttons. The Switch 2's is the same, its tiles
// smaller and more of them in view, the one in focus larger.

#include "shell_internal.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace ps5shell
{
	using namespace ui::tokens;

	namespace
	{
		// the consoles with a menu of their own, as the Console layout draws their sides
		enum class Menu
		{
			None,	 // drawn as Classic
			WiiU,	 // pages of tiles and a dock
			Switch,	 // a row of tiles and round buttons
			Switch2, // the same, smaller tiles
		};

		Menu MenuOf(System side)
		{
			return side == System::WiiU ? Menu::WiiU : side == System::Switch ? Menu::Switch : side == System::Switch2 ? Menu::Switch2 : Menu::None;
		}

		// the Wii U's: a page of tiles centred under the bar, the page's dots over it, the dock over the hints
		constexpr int kColumns = 5, kRows = 3, kPage = kColumns * kRows;
		constexpr float kTile = 192, kGapX = 40, kGapY = 32;
		constexpr float kGridWidth = kColumns * kTile + (kColumns - 1) * kGapX, kGridHeight = kRows * kTile + (kRows - 1) * kGapY;
		constexpr float kGridLeft = (1920 - kGridWidth) / 2, kGridTop = 200;
		constexpr float kFrame = 10;	   // the glass around a tile's picture
		constexpr float kPlayStrip = 40;   // the tile in focus: its frame's foot, under the picture, with Play
		constexpr float kLift = 0.06f;	   // and how much larger it is
		constexpr float kDotsY = 150, kDot = 12, kDotGap = 14, kDotOn = 40;
		constexpr float kDockTop = 904, kDockHeight = 84, kDockButton = 64;
		constexpr float kArrow = 84;

		// the Switches': one row from the left, the round buttons under it
		struct Strip
		{
			float tile, gap, top, radius;
			float lift; // how much larger the tile in focus is
		};

		Strip StripOf(Menu menu)
		{
			// the Switch 2's on the same middle as the Switch's
			return menu == Menu::Switch2 ? Strip{256, 28, 304, kRadiusCard, 0.08f} : Strip{360, 24, 252, kRadiusCover, 0.0f};
		}

		constexpr float kRowLeft = kSafeX + 48;
		constexpr float kRingGap = 10; // how far the focus's ring is from the tile in focus
		constexpr float kRound = 96, kRoundGap = 40, kRoundY = 796;

		// how many of a row's tiles are seen whole
		int InView(const Strip& row)
		{
			return std::max(1, (int)((1920 - kRowLeft - kSafeX + row.gap) / (row.tile + row.gap)));
		}

		Box RowSlot(const Strip& row, int i, float first)
		{
			return {kRowLeft + (i - first) * (row.tile + row.gap), row.top, row.tile, row.tile};
		}

		// how a menu's tiles are moved through: the Wii U's by pages of five by three, a Switch's along its
		// row, as one page as long as its games
		struct Grid
		{
			int columns, rows;
			int Page() const { return columns * rows; }
		};

		Grid GridOf(Menu menu)
		{
			return menu == Menu::WiiU ? Grid{kColumns, kRows} : Grid{1 << 20, 1};
		}

		// what the dock has, in its order
		enum class Tool
		{
			Search,
			Sort,
			Surprise,
			Collections,
			Updates,
			Timeline,
			Settings,
		};

		struct DockButton
		{
			Tool tool;
			Icon icon;
			const char* label;
		};

		std::vector<DockButton> Dock(bool collections)
		{
			std::vector<DockButton> dock{{Tool::Search, Icon::Search, Tr("Search")}, {Tool::Sort, Icon::Sort, Tr("Sort")},
				{Tool::Surprise, Icon::Sparkle, Tr("Surprise me")}};
			if (collections)
				dock.push_back({Tool::Collections, Icon::Folder, Tr("Collections")});
			dock.push_back({Tool::Updates, Icon::Download, Tr("Updates and DLC")});
			dock.push_back({Tool::Timeline, Icon::More, Tr("Timeline")});
			dock.push_back({Tool::Settings, Icon::Gear, TrC("tab", "Settings")});
			return dock;
		}

		Box DockShelf()
		{
			return {kGridLeft - 120, kDockTop, kGridWidth + 240, kDockHeight};
		}

		// the centre of the dock's button i of count: spread along the Wii U's shelf, as its were; side by side
		// under a Switch's row
		float DockX(Menu menu, int i, int count)
		{
			if (menu != Menu::WiiU)
				return 960 + (i - (count - 1) * 0.5f) * (kRound + kRoundGap);
			const Box shelf = DockShelf();
			const float left = shelf.x + 80, right = shelf.Right() - 80;
			return count <= 1 ? shelf.CentreX() : left + (right - left) * i / (count - 1);
		}

		// a Wii U tile's place on its page, the pages side by side a screen apart
		Box TileSlot(int i, float page)
		{
			const int on = i % kPage;
			const float dx = (i / kPage - page) * 1920;
			return {kGridLeft + (on % kColumns) * (kTile + kGapX) + dx, kGridTop + (on / kColumns) * (kTile + kGapY), kTile, kTile};
		}

		// the side's colour as a fill under words: deeper on a dark theme (where it is lighter), so they read
		uint32_t Fill(uint32_t accent, bool lightGround)
		{
			return lightGround ? accent : ui::Mix(accent, 0xff000000, 0.25f);
		}

		// the words on it: whichever reads better
		uint32_t On(uint32_t fill)
		{
			return ui::Luminance(fill) > 0.18f ? kInk1Default : 0xffffffff;
		}
	}

	bool Shell::ConsoleMenu() const
	{
		return m_settings.ui.layout == 2 && MenuOf(m_side) != Menu::None;
	}

	bool Shell::ConsoleMenuUpdate(const ui::Press& press)
	{
		{
			std::string kicker, title, text;
			std::vector<std::string> buttons;
			if (LibraryState(kicker, title, text, buttons))
				return false; // no games to show yet: the Library's card, as in Classic
		}
		m_libraryZone = 2;
		const Menu menu = MenuOf(m_side);
		const Button b = press.button;
		const int total = (int)m_shelf.size() + ArticTiles();
		const std::vector<DockButton> dock = Dock(!LibraryCollections().empty());
		auto toDock = [&](float x) {
			// the dock's button nearest where the focus leaves the tiles
			const int count = (int)dock.size();
			int nearest = 0;
			for (int i = 1; i < count; i++)
				if (std::fabs(DockX(menu, i, count) - x) < std::fabs(DockX(menu, nearest, count) - x))
					nearest = i;
			m_consoleDock = nearest;
			m_feedback.Play(ui::Cue::Focus);
		};

		if (m_consoleDock >= 0)
		{
			m_consoleDock = std::min(m_consoleDock, (int)dock.size() - 1);
			switch (b)
			{
			case Button::Left:
			case Button::Right:
			{
				const int next = m_consoleDock + (b == Button::Right ? 1 : -1);
				if (next < 0 || next >= (int)dock.size())
					m_feedback.Play(ui::Cue::Edge, press.repeat);
				else
				{
					m_consoleDock = next;
					m_feedback.Play(ui::Cue::Focus);
				}
				return true;
			}
			case Button::Up:
			case Button::Circle:
				if (total == 0)
				{
					m_consoleDock = -1;
					FocusBar();
					return true;
				}
				// back to the tile it came from
				m_consoleDock = -1;
				m_feedback.Play(b == Button::Circle ? ui::Cue::Back : ui::Cue::Focus);
				return true;
			case Button::Down: m_feedback.Play(ui::Cue::Edge, press.repeat); return true;
			case Button::Options: return true; // no game in focus
			case Button::Cross:
				switch (dock[m_consoleDock].tool)
				{
				case Tool::Search: OpenKeyboard(); break;
				case Tool::Sort: OpenSort(); break;
				case Tool::Surprise:
					SurpriseMe();
					if (!m_shelf.empty())
						m_consoleDock = -1; // on the game it picked
					break;
				case Tool::Collections: OpenCollections(); break;
				case Tool::Updates: UpdatesOpen(0, ScreenId::Library); break;
				case Tool::Timeline: TimelineOpen(); break;
				case Tool::Settings:
					m_feedback.Play(ui::Cue::Select);
					ShowTab(ScreenId::Settings);
					break;
				}
				return true;
			default: return false; // Sort and Search: the Library's own
			}
		}

		if (total == 0)
		{
			// a search or a collection with nothing in it: the dock, or the bar
			if (b == Button::Down)
				toDock(960);
			else if (b == Button::Up)
				FocusBar();
			else
				return false;
			return true;
		}
		const Grid grid = GridOf(menu);
		int& at = m_libraryIndex;
		at = std::clamp(at, 0, total - 1);
		const int page = at / grid.Page(), row = at % grid.Page() / grid.columns, column = at % grid.columns;
		auto move = [&](int to, ui::Cue cue = ui::Cue::Focus) {
			at = std::clamp(to, 0, total - 1);
			m_feedback.Play(cue);
			if (LibraryGame() >= 0)
				m_libraryFocusTitle = m_games[LibraryGame()].entry.game.titleId;
		};
		switch (b)
		{
		case Button::Left:
			// along the row, then on to the page before, on the same row
			if (column > 0)
				move(at - 1);
			else if (page > 0)
				move((page - 1) * grid.Page() + row * grid.columns + grid.columns - 1);
			else
				m_feedback.Play(ui::Cue::Edge, press.repeat);
			return true;
		case Button::Right:
			if (column < grid.columns - 1 && at + 1 < total)
				move(at + 1);
			else if (column == grid.columns - 1 && (page + 1) * grid.Page() < total)
				move((page + 1) * grid.Page() + row * grid.columns); // that row, or the next page's last tile
			else
				m_feedback.Play(ui::Cue::Edge, press.repeat);
			return true;
		case Button::Down:
			// the row under it (its last tile, if it is shorter), else the dock
			if (row < grid.rows - 1 && page * grid.Page() + (row + 1) * grid.columns < total)
				move(at + grid.columns);
			else
				toDock(menu == Menu::WiiU ? TileSlot(at, (float)page).CentreX() : RowSlot(StripOf(menu), at, m_consoleScroll.target).CentreX());
			return true;
		case Button::Up:
			if (row > 0)
				move(at - grid.columns);
			else
				FocusBar();
			return true;
		case Button::Circle:
			// the search let go, then a collection (the Library's own), then the first tile, then the bar
			if (!m_search.empty() || !m_libraryCollection[SideIndex()].empty())
				return false;
			if (at > 0)
				move(0, ui::Cue::Back);
			else
				FocusBar();
			return true;
		default: return false; // Cross, Options, Sort and Search: the Library's own, on the tile in focus
		}
	}

	void Shell::ConsoleMenuDraw(Canvas& canvas)
	{
		DrawBar(canvas, true);
		{
			std::string kicker, title, text;
			std::vector<std::string> buttons;
			if (LibraryState(kicker, title, text, buttons))
			{
				LibraryStateDraw(canvas);
				return;
			}
		}
		m_libraryZone = 2;
		const Menu menu = MenuOf(m_side);
		const int total = (int)m_shelf.size() + ArticTiles();
		m_libraryIndex = std::clamp(m_libraryIndex, 0, std::max(0, total - 1));
		const int dockSize = (int)Dock(!LibraryCollections().empty()).size();
		if (m_consoleDock >= dockSize)
			m_consoleDock = dockSize - 1;
		// where it is scrolled to: the Wii U's page of the tile in focus; a Switch's row as little as keeps
		// that tile in view (from it, on a side opened)
		const bool opened = m_consoleSide != (int)m_side || m_frames > m_consoleFrame + 1;
		float target = (float)(m_libraryIndex / kPage);
		if (menu != Menu::WiiU)
		{
			const int inView = InView(StripOf(menu));
			target = std::clamp(opened ? (float)m_libraryIndex : m_consoleScroll.target, (float)(m_libraryIndex - inView + 1), (float)m_libraryIndex);
			target = std::clamp(target, 0.0f, (float)std::max(0, total - inView));
		}
		// a side opened (or come back to) is shown there at once, and leaves the dock; then it glides
		if (opened)
		{
			m_consoleSide = (int)m_side;
			m_consoleDock = -1;
			m_consoleScroll.value = target;
			m_consoleScroll.velocity = 0;
		}
		m_consoleFrame = m_frames;
		m_consoleScroll.target = target;
		m_consoleScroll.omega = m_settings.ui.reduceMotion ? 60.0f : kScrollOmega;
		m_consoleScroll.Update(m_dt);
		const int game = LibraryGame();
		WantBackdrop(game >= 0 ? &m_games[game] : nullptr);
		if (menu == Menu::WiiU)
			ConsolePagesDraw(canvas, m_consoleScroll.value);
		else
			ConsoleRowDraw(canvas, m_consoleScroll.value);
	}

	uint64_t Shell::ConsoleTileKey(int i) const
	{
		return i < ArticTiles() ? FocusKey("console-artic") : FocusKey(m_games[m_shelf[i - ArticTiles()]].entry.game.path.string(), (uint64_t)m_side + 1);
	}

	void Shell::ConsoleArt(Canvas& canvas, int i, const Box& art, float radius)
	{
		const int offset = ArticTiles();
		if (i < offset)
		{
			// the 3DS's Artic Base, ahead of its games
			canvas.Rect(art, radius, Surface());
			canvas.Draw(Icon::Artic, {art.CentreX() - 32, art.y + 36, 64, 64}, kText);
			canvas.Text(Style({20, ui::Weight::SemiBold, 1.2f}), art.x + 14, art.y + 116, Tr("Play from your 3DS"), kText, art.w - 28, 2);
			return;
		}
		// the game's own icon, as the console's menu showed it; else its box art's top, where its name is;
		// else a card in its colours with its name
		Game& g = m_games[m_shelf[i - offset]];
		const ui::Picture& icon = m_images->Get(IconOf(g));
		const ui::Picture& cover = icon.texture ? icon : Cover(g);
		if (cover.texture)
			canvas.ImageCover(cover.texture, cover.width, cover.height, art, radius, 0xffffffff, icon.texture ? 0.5f : 0.12f);
		else
		{
			const uint32_t ink = ui::LightTheme() ? kInk1Default : kInk1;
			const uint32_t top = g.entry.ambient[0] ? ui::Mix(g.entry.ambient[0], 0xffffffff, 0.1f) : ui::Mix(Fill(Accent(), LightGround()), ink, 0.45f);
			const uint32_t bottom = g.entry.ambient[1] ? g.entry.ambient[1] : ink;
			canvas.LinearGradient(art, radius, top | 0xff000000, bottom | 0xff000000, art.x, art.y, art.x, art.Bottom());
			const ui::TextStyle name{art.w > 240 ? 26.0f : 20.0f, ui::Weight::Bold, 1.1f};
			const ui::TextBlock block = m_fonts.Layout(name, g.entry.game.name, art.w - 28, 4);
			canvas.Text(block, art.x + 14, art.Bottom() - 14 - block.height, 0xffffffff); // on its colours: white, whatever the theme
		}
		StatusBadge(canvas, g, art, 0);
	}

	void Shell::ConsolePagesDraw(Canvas& canvas, float scroll)
	{
		const int offset = ArticTiles();
		const int total = (int)m_shelf.size() + offset;
		const int pages = std::max(1, (total + kPage - 1) / kPage);
		const int page = m_libraryIndex / kPage;
		const std::vector<DockButton> dock = Dock(!LibraryCollections().empty());
		const bool tilesFocused = m_consoleDock < 0 && !m_onBar;

		// a pill of the theme's ground with a point under it, over what it names: the tile's game, the
		// dock's button
		const ui::TextStyle bubbleStyle = Style({26, ui::Weight::SemiBold, 1.0f});
		// (raised from a dark theme's ground, as a sheet is, so it is seen over the dock and the backdrop too)
		const uint32_t bubbleFill = ui::SetAlpha(LightGround() ? kInk1 : ui::Mix(kInk2, kText, 0.12f), 1.0f);
		auto bubble = [&](const std::string& words, float cx, float bottom, float alpha) {
			if (alpha <= 0.01f || words.empty())
				return;
			const ui::TextBlock text = m_fonts.Layout(bubbleStyle, words, 760, 1);
			const float w = text.width + 48, h = 54;
			const Box box{std::clamp(cx - w / 2, kSafeX, 1920 - kSafeX - w), bottom - 12 - h + (1 - alpha) * 8, w, h};
			canvas.PushAlpha(alpha);
			canvas.Shadow(box, kRadiusChip, 8, 24, 0x40000000);
			canvas.Rect(box, kRadiusChip, bubbleFill);
			canvas.Ring(box, kRadiusChip, 1, Wash(0.1f));
			const float point = std::clamp(cx, box.x + 24, box.Right() - 24);
			canvas.Triangle(point - 12, box.Bottom() - 1, point + 12, box.Bottom() - 1, point, box.Bottom() + 11, bubbleFill);
			canvas.Text(text, box.x + 24, box.CentreY() - text.height * 0.5f, kText);
			canvas.PopAlpha();
		};

		// the page's dots: the one shown long and in the side's colour, gliding there
		canvas.PushAlpha(Enter(1));
		{
			const float width = (pages - 1) * (kDot + kDotGap) + kDotOn;
			float x = 960 - width / 2;
			for (int p = 0; p < pages; p++)
			{
				const float mix = FocusMix(FocusKey("console-page", (uint64_t)p + 1), p == page);
				const float w = kDot + (kDotOn - kDot) * mix;
				canvas.Rect({x, kDotsY - kDot / 2, w, kDot}, kDot / 2, ui::Mix(Wash(0.22f), Accent(), mix));
				x += w + kDotGap;
			}
		}

		// an arrow at each side with a page beyond it
		for (int way = -1; way <= 1; way += 2)
		{
			const bool more = way < 0 ? page > 0 : page < pages - 1;
			const float mix = FocusMix(FocusKey("console-arrow", (uint64_t)way + 2), more);
			if (mix <= 0.01f)
				continue;
			const float cx = way < 0 ? kGridLeft - 150 : kGridLeft + kGridWidth + 150;
			const Box arrow{cx - kArrow / 2, kGridTop + kGridHeight / 2 - kArrow / 2, kArrow, kArrow};
			canvas.PushAlpha(mix);
			Glass(canvas, arrow, kArrow / 2, Surface2());
			canvas.Draw(way < 0 ? Icon::ChevronLeft : Icon::ChevronRight, arrow.Inset(24), Secondary());
			canvas.PopAlpha();
		}

		// the tiles: the pages near the one shown, the one in focus drawn last, over its neighbours
		const uint32_t accent = Fill(Accent(), LightGround());
		const uint32_t onAccent = On(accent);
		auto drawTile = [&](int i, const Box& slot, float mix) {
			const float lift = m_settings.ui.reduceMotion ? 0.0f : kLift * mix;
			const Box box = slot.Scaled(1 + lift);
			// the frame: glass, its foot growing with the focus to hold Play, in the side's colour
			const Box frame{box.x, box.y, box.w, box.h + kPlayStrip * mix};
			canvas.Shadow(frame, kRadiusSheet, 8 + 16 * mix, 24 + 30 * mix, ui::SetAlpha(0xff000000, 0.22f + 0.2f * mix));
			Glass(canvas, frame, kRadiusSheet, Surface2());
			if (mix > 0.01f)
				canvas.Rect(frame, kRadiusSheet, ui::SetAlpha(accent, 0.92f * mix));
			const Box art = box.Inset(kFrame);
			ConsoleArt(canvas, i, art, kRadiusSheet - kFrame);
			if (mix > 0.01f)
			{
				// Play, in the frame's foot under the picture
				canvas.PushAlpha(mix);
				const ui::TextBlock play = m_fonts.Layout(Style({22, ui::Weight::SemiBold, 1.0f}), Tr("Play"), frame.w - 24 - 8 - 32, 1);
				const float playY = art.Bottom() + (frame.Bottom() - art.Bottom()) * 0.5f;
				const float playX = frame.CentreX() - (24 + 8 + play.width) * 0.5f;
				canvas.Draw(Icon::Cross, {playX, playY - 12, 24, 24}, onAccent);
				canvas.Text(play, playX + 32, playY - play.height * 0.5f, onAccent);
				canvas.PopAlpha();
			}
			return frame;
		};
		canvas.PushClip({0, kGridTop - 60, 1920, kGridHeight + 120});
		int focused = -1;
		float focusedMix = 0;
		Box focusedFrame{};
		// (how far lifted, the one in focus above any, which), drawn last, the most lifted on top
		std::vector<std::tuple<float, float, int>> lifted;
		for (int i = 0; i < total; i++)
		{
			const Box slot = TileSlot(i, scroll);
			if (slot.Right() < -40 || slot.x > 1960)
				continue;
			const bool on = i == m_libraryIndex && tilesFocused;
			const float mix = FocusMix(ConsoleTileKey(i), on);
			if (mix > 0.002f || on)
				lifted.push_back({mix + (on ? 1 : 0), mix, i});
			else
				drawTile(i, slot, 0);
		}
		std::sort(lifted.begin(), lifted.end());
		for (const auto& [order, mix, i] : lifted)
		{
			const Box frame = drawTile(i, TileSlot(i, scroll), mix);
			if (i == m_libraryIndex && tilesFocused)
			{
				focused = i;
				focusedMix = mix;
				focusedFrame = frame;
				Focus(frame, kRadiusSheet);
			}
		}
		canvas.PopClip();
		canvas.PopAlpha();
		if (focused >= 0)
			bubble(focused < offset ? std::string(Tr("Play from your 3DS")) : m_games[m_shelf[focused - offset]].entry.game.name, focusedFrame.CentreX(),
				focusedFrame.y, focusedMix);

		// the dock: a shelf of glass, its buttons spread along it, the one in focus named over it
		canvas.PushAlpha(Enter(2));
		Glass(canvas, DockShelf(), kDockHeight / 2, Surface());
		for (int i = 0; i < (int)dock.size(); i++)
		{
			const bool on = i == m_consoleDock && !m_onBar;
			const float mix = FocusMix(FocusKey("console-dock", (uint64_t)dock[i].tool + 1), on);
			const float cx = DockX(Menu::WiiU, i, (int)dock.size());
			const Box button = Box{cx - kDockButton / 2, kDockTop + (kDockHeight - kDockButton) / 2, kDockButton, kDockButton}.Scaled(1 + 0.08f * mix);
			canvas.Rect(button, kRadiusCard, ui::Mix(Surface2(), ui::SetAlpha(accent, 0.9f), mix));
			canvas.Draw(dock[i].icon, button.Inset(18), ui::Mix(kText, onAccent, mix));
			if (on)
				Focus(button, kRadiusCard);
			bubble(dock[i].label, cx, button.y - 4, mix);
		}
		canvas.PopAlpha();
	}

	void Shell::ConsoleRowDraw(Canvas& canvas, float scroll)
	{
		const Menu menu = MenuOf(m_side);
		const Strip row = StripOf(menu);
		const int offset = ArticTiles();
		const int total = (int)m_shelf.size() + offset;
		const std::vector<DockButton> dock = Dock(!LibraryCollections().empty());
		const bool tilesFocused = m_consoleDock < 0 && !m_onBar;
		// words in the side's colour, on the ground (Accent is deeper on a light theme already), as the
		// Switch named what was in focus
		const ui::TextStyle nameStyle = Style({30, ui::Weight::SemiBold, 1.0f});
		auto name = [&](const std::string& words, const Box& over, float alpha) {
			if (alpha <= 0.01f || words.empty())
				return;
			const ui::TextBlock text = m_fonts.Layout(nameStyle, words, 1920 - 2 * kSafeX, 1);
			const float x = std::clamp(over.CentreX() - text.width / 2, kSafeX, 1920 - kSafeX - text.width);
			canvas.PushAlpha(alpha);
			canvas.Text(text, x, over.y - 16 - text.height + (1 - alpha) * 8, Accent());
			canvas.PopAlpha();
		};

		// the tiles in view, the one in focus drawn last (over its neighbours, when it is larger)
		canvas.PushAlpha(Enter(1));
		auto drawTile = [&](int i, float mix) {
			const float lift = m_settings.ui.reduceMotion ? 0.0f : row.lift * mix;
			const Box box = RowSlot(row, i, scroll).Scaled(1 + lift);
			canvas.Shadow(box, row.radius, 6 + 10 * mix, 20 + 24 * mix, ui::SetAlpha(0xff000000, 0.2f + 0.15f * mix));
			Glass(canvas, box, row.radius, Surface2());
			ConsoleArt(canvas, i, box, row.radius);
			// where the focus's ring goes (the side's colour already): a little apart from it, as the Switch
			// framed the game in focus
			return box.Inset(-kRingGap);
		};
		int focused = -1;
		float focusedMix = 0;
		Box focusedRing{};
		std::vector<std::tuple<float, float, int>> lifted;
		for (int i = 0; i < total; i++)
		{
			const Box slot = RowSlot(row, i, scroll);
			if (slot.Right() < -40 || slot.x > 1960)
				continue;
			const bool on = i == m_libraryIndex && tilesFocused;
			const float mix = FocusMix(ConsoleTileKey(i), on);
			if (mix > 0.002f || on)
				lifted.push_back({mix + (on ? 1 : 0), mix, i});
			else
				drawTile(i, 0);
		}
		std::sort(lifted.begin(), lifted.end());
		for (const auto& [order, mix, i] : lifted)
		{
			const Box ring = drawTile(i, mix);
			if (i == m_libraryIndex && tilesFocused)
			{
				focused = i;
				focusedMix = mix;
				focusedRing = ring;
				Focus(ring, row.radius + kRingGap);
			}
		}
		if (focused >= 0)
			name(focused < offset ? std::string(Tr("Play from your 3DS")) : m_games[m_shelf[focused - offset]].entry.game.name, focusedRing, focusedMix);
		canvas.PopAlpha();

		// the round buttons, the one in focus filled with the side's colour and named over it
		canvas.PushAlpha(Enter(2));
		const uint32_t fill = Fill(Accent(), LightGround());
		const uint32_t onFill = On(fill);
		for (int i = 0; i < (int)dock.size(); i++)
		{
			const bool on = i == m_consoleDock && !m_onBar;
			const float mix = FocusMix(FocusKey("console-dock", (uint64_t)dock[i].tool + 1), on);
			const float cx = DockX(menu, i, (int)dock.size());
			const Box button = Box{cx - kRound / 2, kRoundY - kRound / 2, kRound, kRound}.Scaled(1 + 0.08f * mix);
			canvas.Shadow(button, kRound / 2, 6, 18, 0x30000000);
			Glass(canvas, button, kRound / 2, Surface2());
			if (mix > 0.01f)
				canvas.Rect(button, kRound / 2, ui::SetAlpha(fill, 0.92f * mix));
			canvas.Draw(dock[i].icon, button.Inset(28), ui::Mix(kText, onFill, mix));
			if (on)
				Focus(button, kRound / 2);
			name(dock[i].label, button, mix);
		}
		canvas.PopAlpha();
	}
}
