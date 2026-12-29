// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: the Library's third layout, Console: each side drawn in its console's own style, as its menu
// laid out its games, or (a console without a menu) as its games would stand on a shelf. The bar, the
// backdrop and the Library underneath stay the app's: its order, its search, its game menu, Cross to play.
// Under the games, the tools the Library has besides them (Search, Sort, Surprise me, Collections, Updates
// and DLC, the Timeline, Settings), placed as each console placed its own.
//
// The Wii U: its games as tiles of glass, five by three a page, the pages side by side (Left and Right at a
// page's edge go on to the next), a dot for each page over them and an arrow at each side with a page beyond
// it, its last page's empty places outlined. The tile in focus lifts, its frame turns the side's colour with Play under its picture, and its game's
// name is in a bubble over it. The tools: a dock under the tiles.
//
// The Switch: one row of big tiles from the left, scrolled as little as keeps the one in focus in view, the
// focus's ring a little apart from it and its game's name over it in the side's colour; the tools as round
// buttons under the row, each in a colour of its own, and the hints under a line across the screen. The
// Switch 2's tiles are smaller, the one in focus larger, its tools in one bar. The iQue Player's row keeps the
// one in focus in the middle, as its menu did.
//
// The 3DS and the DS: two screens, one over the other. The 3DS's top one shows what is in focus as a banner,
// standing on a floor over its name; its bottom one has the tools along its top, the games as a grid three
// icons high with its empty places outlined, and Play across its foot. The DS's top one has a clock and the
// month; its bottom one the game in focus as a card, the games as a row under it, the one in focus in the
// middle, and the tools along its foot.
//
// The Wii: pages of channels four by three, a page's empty slots kept, as sets with nothing on; under them a
// bar across the screen, its edge a curve in the side's colour that dips for the clock, what is in focus named
// under it and the tools at its ends.
//
// The GameCube: its games as their discs (GameTDB's pictures of them, else a disc with the box art on it), the one
// in focus large in the middle, the others along a curve.
//
// The rest had no menu: their games stand on a shelf as what they came on, as the Timeline has them (DrawMedia):
// the picture of the real cartridge or Game & Watch unit, else its body with the box art on its label. The VS.
// System's are cabinets, and the Satellaview's a street of the town its menu was. The one in focus is lifted with
// its name over it.

#include "shell_internal.h"
#include "../../app/festive.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <tuple>

namespace ps5shell
{
	using namespace ui::tokens;

	namespace
	{
		// how the Console layout draws a side
		enum class Menu
		{
			None,	  // drawn as Classic
			WiiU,	  // pages of tiles and a dock
			Switch,	  // a row of tiles and round buttons
			Switch2,  // the same, smaller tiles
			Ique,	  // a row, the one in focus in the middle
			N3ds,	  // two screens: what is in focus over a grid of icons
			Nds,	  // two screens: what is in focus over a row of icons
			Wii,	  // pages of channels and a clock bar
			GameCube, // discs
			Shelf,	  // what the games came on, on a shelf
		};

		Menu MenuOf(System side)
		{
			if (ps5retro::IsRetro((int)side))
			{
				const std::string_view key = ps5retro::Of((int)side).key;
				return key == "gamecube" ? Menu::GameCube : key == "wii" ? Menu::Wii : key == "ique" ? Menu::Ique : Menu::Shelf;
			}
			return side == System::WiiU ? Menu::WiiU : side == System::Switch ? Menu::Switch : side == System::Switch2 ? Menu::Switch2 :
				side == System::N3ds	? Menu::N3ds : side == System::Nds	   ? Menu::Nds :
																			 Menu::None;
		}

		// the Wii U's: a page of tiles centred under the bar, the page's dots over it, the dock over the hints
		constexpr int kColumns = 5, kRows = 3, kPage = kColumns * kRows;
		constexpr float kTile = 192, kGapX = 60, kGapY = 32; // spread across the screen, as its were
		constexpr float kGridWidth = kColumns * kTile + (kColumns - 1) * kGapX, kGridHeight = kRows * kTile + (kRows - 1) * kGapY;
		constexpr float kGridLeft = (1920 - kGridWidth) / 2, kGridTop = 200;
		constexpr float kFrame = 14;	   // the glass around a tile's picture, thick as the Wii U's plastic
		constexpr float kPlayStrip = 40;   // the tile in focus: its frame's foot, under the picture, with Play
		constexpr float kLift = 0.06f;	   // and how much larger it is
		constexpr float kDotsY = 150, kDot = 12, kDotGap = 14, kDotOn = 40;
		constexpr float kDockTop = 904, kDockHeight = 84, kDockButton = 84, kDockGlyph = 52; // a tool's place, and its glyph in it
		constexpr float kArrow = 84;

		// the Wii's: pages of channels four by three, and under them the bar with the clock and the tools
		constexpr int kChannelColumns = 4, kChannelRows = 3, kChannelPage = kChannelColumns * kChannelRows;
		constexpr float kChannelW = 352, kChannelH = 198, kChannelGapX = 28, kChannelGapY = 24;
		constexpr float kChannelsW = kChannelColumns * kChannelW + (kChannelColumns - 1) * kChannelGapX;
		constexpr float kChannelsH = kChannelRows * kChannelH + (kChannelRows - 1) * kChannelGapY;
		constexpr float kChannelsLeft = (1920 - kChannelsW) / 2, kChannelsTop = 150;
		// its bar: from kCurve - kDip at the screen's sides down to kCurve + kDip in the middle, under the clock
		constexpr float kCurve = 864, kDip = 46, kClockButton = 84, kClockButtonsY = 920;

		// the 3DS's and the DS's two screens, one over the other (the 3DS's top one wider, as its was)
		Box TopScreen(Menu menu)
		{
			return menu == Menu::N3ds ? Box{640, 140, 640, 384} : Box{704, 140, 512, 384};
		}

		Box BottomScreen()
		{
			return {704, 548, 512, 384};
		}

		// what stands on a shelf, by the console: what its games came on (the Timeline's, DrawMedia), a cabinet or a
		// building, and its size
		enum class Body
		{
			Media,
			Cabinet,
			Building,
		};

		struct Look
		{
			Body body;
			float w, h;
		};

		Look LookOf(System side)
		{
			const std::string_view key = ps5retro::IsRetro((int)side) ? ps5retro::Of((int)side).key : "";
			if (key == "vs")
				return {Body::Cabinet, 250, 440};
			if (key == "satellaview")
				return {Body::Building, 290, 380};
			const float w = key == "snes" ? 330 : key == "n64" || key == "gw" ? 340 : key == "gba" ? 320 : key == "fds" ? 290 : key == "nes" ? 300 :
				key == "pokemini"																	   ? 210 :
																										 250;
			return {Body::Media, w, w * MediaShapeOf(side).body};
		}

		// the plank's top, what is on the shelf standing on it: as low as the tallest (the cabinets) needs, higher
		// for what is shorter, so it stands in the middle of the screen
		float ShelfY(const Look& look)
		{
			return std::clamp(560 + look.h / 2, 640.0f, 760.0f);
		}

		constexpr float kShelfLift = 56; // how far the one in focus is lifted from it

		// the Switches' and the iQue's rows: from the left, and the tile in focus
		constexpr float kRowLeft = kSafeX + 48;
		constexpr float kRingGap = 10; // how far the focus's ring is from the tile in focus

		struct RowLook
		{
			float top, radius;
			float lift; // how much larger the tile in focus is
		};

		RowLook RowLookOf(Menu menu)
		{
			// on the same middle as the Switch's
			return menu == Menu::Switch2 ? RowLook{304, kRadiusCard, 0.08f} : menu == Menu::Ique ? RowLook{312, kRadiusCard, 0.2f} : RowLook{252, kRadiusCover, 0.0f};
		}

		// the menus whose games are in a lane of columns, moved through along it: a column of how many games (1:
		// a row), where the lane is seen, a column's width and the step from one to the next, and whether the
		// column in focus is kept in the middle (else the lane is scrolled as little as keeps it in view)
		struct Lane
		{
			int rows;
			float left, width;
			float item, pitch;
			bool centred;
		};

		Lane LaneOf(Menu menu, System side)
		{
			const float wide = 1920 - kRowLeft - kSafeX;
			const Box bottom = BottomScreen();
			switch (menu)
			{
			case Menu::Switch: return {1, kRowLeft, wide, 360, 384, false};
			case Menu::Switch2: return {1, kRowLeft, wide, 256, 284, false};
			case Menu::Ique: return {1, 0, 1920, 240, 288, true};
			case Menu::N3ds: return {3, bottom.x + 27, bottom.w - 54, 78, 95, false};
			case Menu::Nds: return {1, bottom.x, bottom.w, 88, 112, true};
			case Menu::GameCube: return {1, 0, 1920, 400, 330, true};
			default:
			{
				const Look look = LookOf(side);
				return {1, kRowLeft, wide, look.w, look.w + 36, false};
			}
			}
		}

		// the left of column c, the lane scrolled to scroll
		float LaneX(const Lane& lane, int column, float scroll)
		{
			return lane.centred ? lane.left + (lane.width - lane.item) / 2 + (column - scroll) * lane.pitch : lane.left + (column - scroll) * lane.pitch;
		}

		// how many columns are seen whole
		int InView(const Lane& lane)
		{
			return std::max(1, (int)((lane.width - lane.item) / lane.pitch) + 1);
		}

		// how the paged menus' tiles are moved through: by pages of columns by rows
		bool Paged(Menu menu)
		{
			return menu == Menu::WiiU || menu == Menu::Wii;
		}

		struct Grid
		{
			int columns, rows;
			int Page() const { return columns * rows; }
		};

		Grid GridOf(Menu menu)
		{
			return menu == Menu::Wii ? Grid{kChannelColumns, kChannelRows} : Grid{kColumns, kRows};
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

		// a Wii U tool's colour, its own as the Wii U's were (the browser's blue, Miiverse's green, the eShop's
		// yellow, the friend list's orange, TVii's red, the notifications' teal), the theme's (a light one has
		// them deeper); Settings in the theme's words' colour, as its grey was
		uint32_t WiiUToolInk(Tool tool)
		{
			switch (tool)
			{
			case Tool::Search: return kWiiu;
			case Tool::Sort: return kNds;
			case Tool::Surprise: return kN3ds;
			case Tool::Collections: return kWarn;
			case Tool::Updates: return kNx;
			case Tool::Timeline: return kGood;
			default: return kText;
			}
		}

		Box DockShelf()
		{
			return {kGridLeft - 120, kDockTop, kGridWidth + 240, kDockHeight};
		}

		// the dock's button i of count: spread along the Wii U's foot, as its were; at the ends of the Wii's
		// clock bar; along the foot of the 3DS's and the DS's bottom screen; else round, side by side under the
		// games
		Box ToolBox(Menu menu, int i, int count)
		{
			const float middle = (count - 1) * 0.5f;
			switch (menu)
			{
			case Menu::WiiU:
			{
				const Box shelf = DockShelf();
				const float left = shelf.x + 80, right = shelf.Right() - 80;
				const float x = count <= 1 ? shelf.CentreX() : left + (right - left) * i / (count - 1);
				return {x - kDockButton / 2, kDockTop + (kDockHeight - kDockButton) / 2, kDockButton, kDockButton};
			}
			case Menu::Wii:
			{
				const int left = (count + 1) / 2;
				const float x = i < left ? kSafeX + 46 + i * 104 : 1920 - kSafeX - 46 - (count - 1 - i) * 104;
				return {x - kClockButton / 2, kClockButtonsY - kClockButton / 2, kClockButton, kClockButton};
			}
			case Menu::N3ds: // along the top of the bottom screen, as its were
			{
				const Box screen = BottomScreen();
				return {screen.CentreX() + (i - middle) * 64 - 22, screen.y + 12, 44, 44};
			}
			case Menu::Nds:
			{
				const Box screen = BottomScreen();
				return {screen.CentreX() + (i - middle) * 64 - 24, screen.Bottom() - 18 - 48, 48, 48};
			}
			case Menu::Switch2: return {960 + (i - middle) * 112 - 44, 796 - 44, 88, 88};
			case Menu::Switch:
			case Menu::Ique: return {960 + (i - middle) * 136 - 48, 796 - 48, 96, 96};
			default: return {960 + (i - middle) * 112 - 40, 884 - 40, 80, 80};
			}
		}

		// a Wii U tile's place on its page, the pages side by side a screen apart
		Box TileSlot(int i, float page)
		{
			const int on = i % kPage;
			const float dx = (i / kPage - page) * 1920;
			return {kGridLeft + (on % kColumns) * (kTile + kGapX) + dx, kGridTop + (on / kColumns) * (kTile + kGapY), kTile, kTile};
		}

		// a Wii channel's
		Box ChannelSlot(int i, float page)
		{
			const int on = i % kChannelPage;
			const float dx = (i / kChannelPage - page) * 1920;
			return {kChannelsLeft + (on % kChannelColumns) * (kChannelW + kChannelGapX) + dx, kChannelsTop + (on / kChannelColumns) * (kChannelH + kChannelGapY),
				kChannelW, kChannelH};
		}

		// a place on a page with no game in it, outlined in the theme's words' colour
		void EmptyPlace(Canvas& canvas, const Box& box, float radius)
		{
			canvas.Rect(box, radius, ui::SetAlpha(kText, 0.04f));
			canvas.Ring(box, radius, 1.5f, ui::SetAlpha(kText, 0.12f));
		}

		// the hour and the minute, as the bar has them
		std::string ClockWords(std::tm& local)
		{
			char clock[16] = "";
			const std::time_t now = std::time(nullptr);
			if (localtime_r(&now, &local))
				std::strftime(clock, sizeof(clock), "%H:%M", &local);
			return clock;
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

		// a solid grey of the theme's own: its ground lifted toward its words, light on a light theme and
		// dark on a dark one (the glass colours are see-through white on a dark theme, so not those)
		uint32_t Solid(float lift)
		{
			return ui::SetAlpha(ui::Mix(kInk2, kText, lift), 1.0f);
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
			// the dock's button nearest where the focus leaves the games
			const int count = (int)dock.size();
			int nearest = 0;
			for (int i = 1; i < count; i++)
				if (std::fabs(ToolBox(menu, i, count).CentreX() - x) < std::fabs(ToolBox(menu, nearest, count).CentreX() - x))
					nearest = i;
			m_consoleDock = nearest;
			m_feedback.Play(ui::Cue::Focus);
		};

		const bool over = menu == Menu::N3ds; // its tools are over its games, not under them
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
				if (total == 0 || (over && b == Button::Up))
				{
					m_consoleDock = -1;
					FocusBar();
					return true;
				}
				// back to the game it came from
				m_consoleDock = -1;
				m_feedback.Play(b == Button::Circle ? ui::Cue::Back : ui::Cue::Focus);
				return true;
			case Button::Down:
				if (over && total > 0)
				{
					m_consoleDock = -1;
					m_feedback.Play(ui::Cue::Focus);
				}
				else
					m_feedback.Play(ui::Cue::Edge, press.repeat);
				return true;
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
		int& at = m_libraryIndex;
		at = std::clamp(at, 0, total - 1);
		auto move = [&](int to, ui::Cue cue = ui::Cue::Focus) {
			at = std::clamp(to, 0, total - 1);
			m_feedback.Play(cue);
			if (LibraryGame() >= 0)
				m_libraryFocusTitle = m_games[LibraryGame()].entry.game.titleId;
		};
		if (b == Button::Circle)
		{
			// the search let go, then a collection (the Library's own), then the first game, then the bar
			if (!m_search.empty() || !m_libraryCollection[SideIndex()].empty())
				return false;
			if (at > 0)
				move(0, ui::Cue::Back);
			else
				FocusBar();
			return true;
		}
		if (b != Button::Left && b != Button::Right && b != Button::Up && b != Button::Down)
			return false; // Cross, Options, Sort and Search: the Library's own, on the game in focus

		if (Paged(menu))
		{
			const Grid grid = GridOf(menu);
			const int page = at / grid.Page(), row = at % grid.Page() / grid.columns, column = at % grid.columns;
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
				break;
			case Button::Right:
				if (column < grid.columns - 1 && at + 1 < total)
					move(at + 1);
				else if (column == grid.columns - 1 && (page + 1) * grid.Page() < total)
					move((page + 1) * grid.Page() + row * grid.columns); // that row, or the next page's last tile
				else
					m_feedback.Play(ui::Cue::Edge, press.repeat);
				break;
			case Button::Down:
				// the row under it (its last tile, if it is shorter), else the dock
				if (row < grid.rows - 1 && page * grid.Page() + (row + 1) * grid.columns < total)
					move(at + grid.columns);
				else
					toDock((menu == Menu::Wii ? ChannelSlot(at, (float)page) : TileSlot(at, (float)page)).CentreX());
				break;
			default:
				if (row > 0)
					move(at - grid.columns);
				else
					FocusBar();
				break;
			}
			return true;
		}

		// a lane: along it by columns, down a column, then the dock
		const Lane lane = LaneOf(menu, m_side);
		const int column = at / lane.rows, row = at % lane.rows;
		switch (b)
		{
		case Button::Left:
			if (column > 0)
				move(at - lane.rows);
			else
				m_feedback.Play(ui::Cue::Edge, press.repeat);
			break;
		case Button::Right:
			if (at + lane.rows < total)
				move(at + lane.rows);
			else if ((column + 1) * lane.rows < total)
				move(total - 1); // the last column, shorter: its last game
			else
				m_feedback.Play(ui::Cue::Edge, press.repeat);
			break;
		case Button::Down:
			if (row < lane.rows - 1 && at + 1 < total)
				move(at + 1);
			else if (over)
				m_feedback.Play(ui::Cue::Edge, press.repeat);
			else
				toDock(LaneX(lane, column, m_consoleScroll.target) + lane.item / 2);
			break;
		default:
			if (row > 0)
				move(at - 1);
			else if (over)
				toDock(LaneX(lane, column, m_consoleScroll.target) + lane.item / 2);
			else
				FocusBar();
			break;
		}
		return true;
	}

	void Shell::ConsoleMenuDraw(Canvas& canvas)
	{
		DrawBar(canvas, true);
		const Turning turning(*this, canvas); // the rest is the console's: it goes and comes with it, as Classic's and Orbit's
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
		// where it is scrolled to: a paged menu's page of the game in focus; a lane's column of it, kept in the
		// middle, or scrolled as little as keeps it in view (from it, on a side opened)
		const bool opened = m_consoleSide != (int)m_side || m_frames > m_consoleFrame + 1;
		float target = 0;
		if (Paged(menu))
			target = (float)(m_libraryIndex / GridOf(menu).Page());
		else
		{
			const Lane lane = LaneOf(menu, m_side);
			const int column = m_libraryIndex / lane.rows, columns = (total + lane.rows - 1) / lane.rows, inView = InView(lane);
			target = (float)column;
			if (!lane.centred)
			{
				target = std::clamp(opened ? (float)column : m_consoleScroll.target, (float)(column - inView + 1), (float)column);
				target = std::clamp(target, 0.0f, (float)std::max(0, columns - inView));
			}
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
		const float scroll = m_consoleScroll.value;
		switch (menu)
		{
		case Menu::WiiU: ConsolePagesDraw(canvas, scroll); break;
		case Menu::Wii: ConsoleChannelsDraw(canvas, scroll); break;
		case Menu::N3ds:
		case Menu::Nds: ConsoleScreensDraw(canvas, scroll); break;
		case Menu::GameCube: ConsoleDiscsDraw(canvas, scroll); break;
		case Menu::Shelf: ConsoleShelfDraw(canvas, scroll); break;
		default: ConsoleRowDraw(canvas, scroll); break;
		}
	}

	uint64_t Shell::ConsoleTileKey(int i) const
	{
		return i < ArticTiles() ? FocusKey("console-artic") : FocusKey(m_games[m_shelf[i - ArticTiles()]].entry.game.path.string(), (uint64_t)m_side + 1);
	}

	bool Shell::ConsoleTilesRead()
	{
		// The tiles a side opens on (its page of the game in focus, or as much of its lane as is seen), each with
		// the picture it shows read, or none to read: its real disc or cartridge where it has come, else its own
		// icon (not a shelf's boxes), else its box art, as ConsoleArt and DrawMedia draw them. An icon is looked
		// for one game a frame (IconOf), so this is asked again each frame until they are all there
		const Menu menu = MenuOf(m_side);
		const int offset = ArticTiles(), total = (int)m_shelf.size() + offset, at = std::clamp(m_libraryIndex, 0, std::max(0, total - 1));
		int first = 0, last = total;
		if (Paged(menu))
		{
			const int page = GridOf(menu).Page();
			first = at / page * page, last = first + page;
		}
		else
		{
			const Lane lane = LaneOf(menu, m_side);
			const int inView = InView(lane), column = at / lane.rows, columns = (total + lane.rows - 1) / lane.rows;
			const int from = lane.centred ? column - inView / 2 - 1 : std::clamp(column, 0, std::max(0, columns - inView));
			first = from * lane.rows, last = (from + inView + (lane.centred ? 2 : 1)) * lane.rows;
		}
		const bool boxes = menu == Menu::Shelf && LookOf(m_side).body == Body::Media;
		for (int i = std::max(first, offset); i < std::min(last, total); i++)
		{
			Game& game = m_games[m_shelf[i - offset]];
			if (const std::string& real = RealMedia(m_side, game); !real.empty())
			{
				const ui::Picture& scan = m_images->Get(real);
				if (scan.texture)
					continue;
				if (!scan.failed)
					return false;
			}
			if (!boxes)
			{
				const std::string icon = IconOf(game);
				if (!game.iconLooked)
					return false;
				const ui::Picture& own = icon.empty() ? Cover(game) : m_images->Get(icon);
				if (own.texture)
					continue;
				if (!own.failed && !icon.empty())
					return false;
			}
			const ui::Picture& cover = Cover(game);
			if (!cover.texture && !cover.failed)
				return false;
		}
		return true;
	}

	std::string Shell::ConsoleFocusName() const
	{
		if (m_onBar)
			return {};
		if (m_consoleDock >= 0)
		{
			const std::vector<DockButton> dock = Dock(!LibraryCollections().empty());
			return m_consoleDock < (int)dock.size() ? dock[m_consoleDock].label : "";
		}
		const int offset = ArticTiles();
		if (m_libraryIndex < 0 || m_libraryIndex >= (int)m_shelf.size() + offset)
			return {};
		return m_libraryIndex < offset ? std::string(Tr("Play from your 3DS")) : m_games[m_shelf[m_libraryIndex - offset]].entry.game.ShownName();
	}

	void Shell::ConsoleArt(Canvas& canvas, int i, const Box& art, float radius, bool round)
	{
		const int offset = ArticTiles();
		if (i < offset)
		{
			// the 3DS's Artic Base, ahead of its games (its words where there is room)
			canvas.Rect(art, radius, Surface());
			const float icon = std::min(64.0f, art.w * 0.4f);
			const bool words = art.w >= 150;
			const float iconY = words ? art.y + art.h * 0.21f : art.CentreY() - icon / 2;
			canvas.Draw(Icon::Artic, {art.CentreX() - icon / 2, iconY, icon, icon}, kText);
			if (words)
				canvas.Text(Style({20, ui::Weight::SemiBold, 1.2f}), art.x + 14, iconY + icon + 16, Tr("Play from your 3DS"), kText, art.w - 28, 2);
			return;
		}
		// the game's own icon, as the console's menu showed it; else its box art's top, where its name is, from
		// under the case's band (the Wii U's blue, the Switch's red: about a tenth of the box), whatever the
		// place's shape; else a card in its colours with its name
		Game& g = m_games[m_shelf[i - offset]];
		const ui::Picture& icon = m_images->Get(IconOf(g));
		const ui::Picture& cover = icon.texture ? icon : Cover(g);
		if (cover.texture)
		{
			const float shown = (float)cover.width / std::max(1, cover.height) * art.h / art.w; // of its height
			const float from = icon.texture || shown >= 1 ? 0.5f : std::min(1.0f, 0.1f / (1 - shown));
			canvas.ImageCover(cover.texture, cover.width, cover.height, art, radius, 0xffffffff, from);
		}
		else
		{
			const uint32_t ink = ui::LightTheme() ? kInk1Default : kInk1;
			const uint32_t top = g.entry.ambient[0] ? ui::Mix(g.entry.ambient[0], 0xffffffff, 0.1f) : ui::Mix(Fill(Accent(), LightGround()), ink, 0.45f);
			const uint32_t bottom = g.entry.ambient[1] ? g.entry.ambient[1] : ink;
			canvas.LinearGradient(art, radius, top | 0xff000000, bottom | 0xff000000, art.x, art.y, art.x, art.Bottom());
			const ui::TextStyle name{art.w > 240 ? 26.0f : 20.0f, ui::Weight::Bold, 1.1f};
			// on its colours: white, whatever the theme; on a disc, across its lower half, clear of the hub
			if (round)
			{
				const ui::TextBlock block = m_fonts.Layout(name, g.entry.game.ShownName(), art.w * 0.6f, 2);
				canvas.Text(block, art.x + art.w * 0.2f, art.CentreY() + art.h * 0.2f, 0xffffffff, ui::Align::Centre, art.w * 0.6f);
			}
			else if (art.w >= 120) // a small icon (the 3DS's and DS's) has no room: its top screen names it
			{
				const ui::TextBlock block = m_fonts.Layout(name, g.entry.game.ShownName(), art.w - 28, 4);
				canvas.Text(block, art.x + 14, art.Bottom() - 14 - block.height, 0xffffffff);
			}
		}
		if (!round)
			StatusBadge(canvas, g, art, 0);
	}

	void Shell::ConsoleNameOver(Canvas& canvas, const std::string& words, const Box& over, float alpha, float size)
	{
		// words in the side's colour, on the ground (Accent is deeper on a light theme already), as the Switch
		// named what was in focus
		if (alpha <= 0.01f || words.empty())
			return;
		const ui::TextBlock text = m_fonts.Layout(Style({size, ui::Weight::SemiBold, 1.0f}), words, 1920 - 2 * kSafeX, 1);
		const float x = std::clamp(over.CentreX() - text.width / 2, kSafeX, 1920 - kSafeX - text.width);
		canvas.PushAlpha(alpha);
		canvas.Text(text, x, over.y - 16 - text.height + (1 - alpha) * 8, Accent());
		canvas.PopAlpha();
	}

	void Shell::ConsoleToolsDraw(Canvas& canvas, bool named)
	{
		// the dock's buttons where the menu has them, the one in focus filled with the side's colour (and named
		// over it, where nothing else names it)
		const Menu menu = MenuOf(m_side);
		const std::vector<DockButton> dock = Dock(!LibraryCollections().empty());
		const bool square = menu == Menu::N3ds || menu == Menu::Nds;
		const bool bar = menu == Menu::Switch2; // all of them in one
		const uint32_t fill = Fill(Accent(), LightGround());
		const uint32_t onFill = On(fill);
		// the Switch's, each in a colour of its own
		const uint32_t colours[] = {kNx, kWiiu, kN3ds, kNds};
		if (bar && !dock.empty())
		{
			const Box first = ToolBox(menu, 0, (int)dock.size()), last = ToolBox(menu, (int)dock.size() - 1, (int)dock.size());
			const Box pill = Box{first.x, first.y, last.Right() - first.x, first.h}.Inset(-12);
			canvas.Shadow(pill, pill.h / 2, 6, 20, 0x30000000);
			Glass(canvas, pill, pill.h / 2, Surface2());
			canvas.Ring(pill, pill.h / 2, 1, Wash(0.08f));
		}
		for (int i = 0; i < (int)dock.size(); i++)
		{
			const bool on = i == m_consoleDock && !m_onBar;
			const float mix = FocusMix(FocusKey("console-dock", (uint64_t)dock[i].tool + 1), on);
			const Box rest = ToolBox(menu, i, (int)dock.size());
			const float radius = square ? kRadiusChip : rest.w / 2;
			const Box button = rest.Scaled(1 + 0.08f * mix);
			if (!square && !bar)
				canvas.Shadow(button, radius, 6, 18, 0x30000000);
			if (menu == Menu::Wii)
			{
				// on its own solid bar: glass would show the backdrop through it
				canvas.Rect(button, radius, LightGround() ? Surface2() : Solid(0.12f));
				canvas.Ring(button, radius, 1.5f, Wash(0.1f));
			}
			else if (!bar)
				Glass(canvas, button, radius, Surface2());
			if (mix > 0.01f)
				canvas.Rect(button, radius, ui::SetAlpha(fill, 0.92f * mix));
			const uint32_t ink = menu == Menu::Switch && dock[i].tool != Tool::Settings ? colours[i % 4] : kText;
			canvas.Draw(dock[i].icon, button.Inset(button.w * 0.29f), ui::Mix(ink, onFill, mix));
			if (on)
				Focus(button, radius);
			Target(button, radius, on, [this, i] { m_onBar = false, m_consoleDock = i; });
			if (named)
				ConsoleNameOver(canvas, dock[i].label, button, mix, 26);
		}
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
			// its rim lit along the top and shaded along the foot, as the Wii U's plastic was, the picture set into it
			canvas.RingGradient(frame, kRadiusSheet, 1.5f, ui::SetAlpha(0xffffffff, 0.9f), ui::SetAlpha(0xff000000, 0.16f), frame.x, frame.y, frame.x,
				frame.Bottom());
			const Box art = box.Inset(kFrame);
			ConsoleArt(canvas, i, art, kRadiusSheet - kFrame);
			canvas.Ring(art.Inset(-1), kRadiusSheet - kFrame + 1, 1.5f, ui::SetAlpha(0xff000000, LightGround() ? 0.14f : 0.3f));
			if (mix > 0.01f)
			{
				// Play, in the frame's foot under the picture
				canvas.PushAlpha(mix);
				const ui::TextBlock play = m_fonts.Layout(Style({24, ui::Weight::SemiBold, 1.0f}), Tr("Play"), frame.w - 24 - 8 - 32, 1);
				const float playY = art.Bottom() + (frame.Bottom() - art.Bottom()) * 0.5f;
				const float playX = frame.CentreX() - (24 + 8 + play.width) * 0.5f;
				canvas.Draw(Icon::Cross, {playX, playY - 12, 24, 24}, onAccent);
				canvas.Text(play, playX + 32, playY - play.height * 0.5f, onAccent);
				canvas.PopAlpha();
			}
			return frame;
		};
		canvas.PushClip({0, kGridTop - 60, 1920, kGridHeight + 120});
		for (int i = total; i < pages * kPage; i++) // the last page's places with nothing in them
			if (const Box slot = TileSlot(i, scroll); slot.Right() > -40 && slot.x < 1960)
				EmptyPlace(canvas, slot.Inset(4), kRadiusSheet - 4);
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
				GameTarget(drawTile(i, slot, 0), kRadiusSheet, i, false);
		}
		std::sort(lifted.begin(), lifted.end());
		for (const auto& [order, mix, i] : lifted)
		{
			const Box frame = drawTile(i, TileSlot(i, scroll), mix);
			GameTarget(frame, kRadiusSheet, i, i == m_libraryIndex && tilesFocused);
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
			bubble(focused < offset ? std::string(Tr("Play from your 3DS")) : m_games[m_shelf[focused - offset]].entry.game.ShownName(), focusedFrame.CentreX(),
				focusedFrame.y, focusedMix);

		// the dock: its tools standing on their own along the foot, each in a colour of its own, as the Wii U's
		// were; the one in focus on a pane of glass and larger, named over it. With high contrast each has its
		// pane and the theme's words' colour, so none is lost on the backdrop
		canvas.PushAlpha(Enter(2));
		const bool panes = m_settings.ui.highContrast;
		for (int i = 0; i < (int)dock.size(); i++)
		{
			const bool on = i == m_consoleDock && !m_onBar;
			const float mix = FocusMix(FocusKey("console-dock", (uint64_t)dock[i].tool + 1), on);
			const Box button = ToolBox(Menu::WiiU, i, (int)dock.size());
			if (panes || mix > 0.01f)
			{
				canvas.PushAlpha(panes ? 1.0f : mix);
				canvas.Shadow(button, kRadiusCard, 6, 18, 0x30000000);
				Glass(canvas, button, kRadiusCard, Surface2());
				canvas.PopAlpha();
			}
			const float grow = m_settings.ui.reduceMotion ? 0.0f : 0.12f * mix;
			const Box glyph = button.Inset((kDockButton - kDockGlyph) / 2).Scaled(1 + grow);
			if (!panes) // lifted off the ground a little, as the Wii U's were
				canvas.Draw(dock[i].icon, {glyph.x, glyph.y + 3, glyph.w, glyph.h}, ui::SetAlpha(0xff000000, LightGround() ? 0.14f : 0.3f));
			canvas.Draw(dock[i].icon, glyph, panes ? kText : WiiUToolInk(dock[i].tool));
			if (on)
				Focus(button, kRadiusCard);
			Target(button, kRadiusCard, on, [this, i] { m_onBar = false, m_consoleDock = i; });
			bubble(dock[i].label, button.CentreX(), button.y - 4, mix);
		}
		canvas.PopAlpha();
	}

	void Shell::ConsoleRowDraw(Canvas& canvas, float scroll)
	{
		WheelAcross();
		const Menu menu = MenuOf(m_side);
		const Lane lane = LaneOf(menu, m_side);
		const RowLook look = RowLookOf(menu);
		const int offset = ArticTiles();
		const int total = (int)m_shelf.size() + offset;
		const bool tilesFocused = m_consoleDock < 0 && !m_onBar;

		// the tiles in view, the one in focus drawn last (over its neighbours, when it is larger); a row kept on
		// its middle dims those further from it
		canvas.PushAlpha(Enter(1));
		auto drawTile = [&](int i, float mix) {
			const float lift = m_settings.ui.reduceMotion ? 0.0f : look.lift * mix;
			const Box box = Box{LaneX(lane, i, scroll), look.top, lane.item, lane.item}.Scaled(1 + lift);
			const float dim = lane.centred ? std::clamp(1.3f - 0.3f * std::fabs(i - scroll), 0.35f, 1.0f) : 1.0f;
			canvas.PushAlpha(dim);
			canvas.Shadow(box, look.radius, 6 + 10 * mix, 20 + 24 * mix, ui::SetAlpha(0xff000000, 0.2f + 0.15f * mix));
			Glass(canvas, box, look.radius, Surface2());
			ConsoleArt(canvas, i, box, look.radius);
			canvas.PopAlpha();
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
			const float x = LaneX(lane, i, scroll);
			if (x + lane.item < -40 || x > 1960)
				continue;
			const bool on = i == m_libraryIndex && tilesFocused;
			const float mix = FocusMix(ConsoleTileKey(i), on);
			if (mix > 0.002f || on)
				lifted.push_back({mix + (on ? 1 : 0), mix, i});
			else
				GameTarget(drawTile(i, 0), look.radius + kRingGap, i, false);
		}
		std::sort(lifted.begin(), lifted.end());
		for (const auto& [order, mix, i] : lifted)
		{
			const Box ring = drawTile(i, mix);
			GameTarget(ring, look.radius + kRingGap, i, i == m_libraryIndex && tilesFocused);
			if (i == m_libraryIndex && tilesFocused)
			{
				focused = i;
				focusedMix = mix;
				focusedRing = ring;
				Focus(ring, look.radius + kRingGap);
			}
		}
		if (focused >= 0)
			ConsoleNameOver(canvas, ConsoleFocusName(), focusedRing, focusedMix);
		canvas.PopAlpha();

		canvas.PushAlpha(Enter(2));
		ConsoleToolsDraw(canvas, true);
		if (menu != Menu::Ique)
			canvas.Rect({48, 980, 1920 - 96, 2}, 0, Wash(0.2f)); // over the hints
		canvas.PopAlpha();
	}

	void Shell::ConsoleScreensDraw(Canvas& canvas, float scroll)
	{
		const Menu menu = MenuOf(m_side);
		const bool grid = menu == Menu::N3ds;
		const Box top = TopScreen(menu), bottom = BottomScreen();
		const Lane lane = LaneOf(menu, m_side);
		const int offset = ArticTiles();
		const int total = (int)m_shelf.size() + offset;
		const bool tilesFocused = m_consoleDock < 0 && !m_onBar;

		// the two screens, and the hinge between them
		canvas.PushAlpha(Enter(1));
		for (const Box& screen : {top, bottom})
		{
			canvas.Shadow(screen, kRadiusCard, 10, 30, 0x30000000);
			Glass(canvas, screen, kRadiusCard, Surface());
			canvas.Ring(screen, kRadiusCard, 1, Wash(0.1f));
		}
		canvas.Rect({bottom.x + 20, top.Bottom() + 6, bottom.w - 40, 12}, 6, Wash(0.14f));

		// the bottom screen's games: the 3DS's a grid three high under the tools, scrolled at its edge; the DS's a row
		// under the card of the one in focus, that one in the middle and larger, the others dimmer away from it
		const float rowsTop = grid ? bottom.y + 70 : bottom.y + 164;
		const float lift = grid ? 0.12f : 0.2f;
		const float pitchY = grid ? 88 : lane.pitch;
		auto slotOf = [&](int i) {
			return Box{LaneX(lane, i / lane.rows, scroll), rowsTop + (i % lane.rows) * pitchY, lane.item, lane.item};
		};
		auto drawIcon = [&](int i, float mix) {
			const Box box = slotOf(i).Scaled(1 + (m_settings.ui.reduceMotion ? 0.0f : lift * mix));
			const float dim = grid ? 1.0f : std::clamp(1.25f - 0.25f * std::fabs(i - scroll), 0.4f, 1.0f);
			canvas.PushAlpha(dim);
			canvas.Shadow(box, kRadiusChip, 4 + 6 * mix, 12 + 12 * mix, ui::SetAlpha(0xff000000, 0.18f + 0.12f * mix));
			canvas.Rect(box, kRadiusChip, Surface2());
			ConsoleArt(canvas, i, box, kRadiusChip);
			canvas.PopAlpha();
			return box;
		};
		canvas.PushClip(bottom, kRadiusCard);
		if (grid)
			for (int i = total; i < std::max(((total + 2) / 3) * 3, ((int)std::ceil(scroll) + InView(lane)) * 3); i++) // its places with nothing in them
				EmptyPlace(canvas, slotOf(i).Inset(3), kRadiusChip);
		int focused = -1;
		float focusedMix = 0;
		std::vector<std::tuple<float, float, int>> lifted;
		for (int i = 0; i < total; i++)
		{
			const Box slot = slotOf(i);
			if (slot.Right() < bottom.x - 40 || slot.x > bottom.Right() + 40)
				continue;
			const bool on = i == m_libraryIndex && tilesFocused;
			const float mix = FocusMix(ConsoleTileKey(i), on);
			if (mix > 0.002f || on)
				lifted.push_back({mix + (on ? 1 : 0), mix, i});
			else
				GameTarget(drawIcon(i, 0), kRadiusChip, i, false);
		}
		std::sort(lifted.begin(), lifted.end());
		for (const auto& [order, mix, i] : lifted)
		{
			const Box box = drawIcon(i, mix);
			GameTarget(box, kRadiusChip, i, i == m_libraryIndex && tilesFocused);
			if (i == m_libraryIndex && tilesFocused)
			{
				focused = i;
				focusedMix = mix;
				Focus(box.Inset(-6), kRadiusChip + 6);
			}
		}
		canvas.PopClip();

		// a scrollbar under them, as both had: how much of the games is in view, and where
		{
			const int columns = std::max(1, (total + lane.rows - 1) / lane.rows);
			const Box track{bottom.x + 48, rowsTop + (grid ? 3 * pitchY - 3 : lane.item * (1 + lift) + 14), bottom.w - 96, grid ? 4.0f : 6.0f};
			const float share = lane.centred ? 1.0f / columns : std::min(1.0f, (float)InView(lane) / columns);
			const float w = std::max(32.0f, track.w * share);
			const float along = lane.centred ? scroll / std::max(1, columns - 1) : columns > InView(lane) ? scroll / (columns - InView(lane)) : 0.0f;
			canvas.Rect(track, 3, Wash(0.1f));
			canvas.Rect({track.x + (track.w - w) * std::clamp(along, 0.0f, 1.0f), track.y, w, track.h}, 3, Accent());
		}

		// what is in focus: a game, its name and who made it; a tool; the console, when the bar has the focus
		const std::string name = ConsoleFocusName(), title = name.empty() ? std::string(SystemName(m_side)) : name;
		const std::string by = focused >= offset ? Byline(m_games[m_shelf[focused - offset]]) : std::string();
		const std::vector<DockButton> dock = Dock(!LibraryCollections().empty());
		const bool tool = !m_onBar && m_consoleDock >= 0 && m_consoleDock < (int)dock.size();
		const uint32_t accent = Fill(Accent(), LightGround());
		auto picture = [&](const Box& art, float radius) {
			if (focused >= offset)
			{
				canvas.Rect(art, radius, Surface2());
				ConsoleArt(canvas, focused, art, radius);
			}
			else
			{
				canvas.Rect(art, radius, ui::Mix(Solid(LightGround() ? 0.0f : 0.12f), accent, 0.16f));
				if (tool || focused >= 0) // (the 3DS's Artic Base has no picture, and its words are its name)
					canvas.Draw(tool ? dock[m_consoleDock].icon : Icon::Artic, art.Inset(art.w * 0.28f), Accent());
				else
					DrawConsole(canvas, m_side, art.CentreX(), art.CentreY(), art.w * 0.6f, Accent(), Solid(0.1f), Accent(), ConsoleIcon(m_side, art.w * 0.6f));
			}
		};
		std::tm local{};
		const std::string clock = ClockWords(local);
		// both top screens: a strip across the top, the console's name and the time
		{
			canvas.PushClip(top, kRadiusCard);
			canvas.Rect({top.x, top.y, top.w, 40}, 0, Wash(0.07f));
			canvas.PopClip();
			const ui::TextStyle strip = Style({18, ui::Weight::SemiBold, 1.0f, 0, false, true});
			const ui::TextBlock left = m_fonts.Layout(strip, SystemName(m_side), top.w * 0.6f, 1), right = m_fonts.Layout(strip, clock);
			canvas.Text(left, top.x + 20, top.y + 20 - left.height / 2, Secondary());
			canvas.Text(right, top.Right() - 20 - right.width, top.y + 20 - right.height / 2, Secondary());
		}
		if (grid)
		{
			// the 3DS's: a banner, standing on a floor lit in the side's colour, its name under it
			const float floorY = top.y + 270;
			canvas.PushClip(top, kRadiusCard);
			canvas.RadialGradient({top.x, floorY - 90, top.w, 180}, 0, ui::SetAlpha(accent, 0.3f), ui::SetAlpha(accent, 0), top.CentreX(), floorY, 300, 84);
			canvas.PushAlpha(focused >= 0 ? 0.4f + 0.6f * focusedMix : 1.0f);
			const Box art{top.CentreX() - 98, floorY - 206, 196, 196};
			// what the floor gives back of it: a little of its foot, fading
			for (int i = 0; i < 4; i++)
			{
				canvas.PushAlpha(0.2f - 0.05f * i);
				canvas.PushClip({art.x, floorY - 8 + 6.0f * i, art.w, 6});
				picture({art.x, floorY + 32 - art.h, art.w, art.h}, kRadiusCard);
				canvas.PopClip();
				canvas.PopAlpha();
			}
			canvas.Shadow(art, kRadiusCard, 10, 26, 0x40000000);
			picture(art, kRadiusCard);
			const ui::TextBlock words = m_fonts.Layout(Style({28, ui::Weight::Bold, 1.1f}), title, top.w - 64, 1);
			canvas.Text(words, top.CentreX() - words.width / 2, floorY + 28, kText);
			if (!by.empty())
			{
				const ui::TextBlock maker = m_fonts.Layout(Style({20, ui::Weight::Regular, 1.0f}), by, top.w - 64, 1);
				canvas.Text(maker, top.CentreX() - maker.width / 2, floorY + 28 + words.height + 6, Secondary());
			}
			canvas.PopAlpha();
			canvas.PopClip();
			// Play, across the bottom screen's foot
			const Box foot{bottom.x, bottom.Bottom() - 40, bottom.w, 40};
			const float mix = FocusMix(FocusKey("console-play", 1), focused >= 0);
			canvas.PushClip(bottom, kRadiusCard);
			canvas.Rect(foot, 0, ui::Mix(Wash(0.07f), ui::SetAlpha(accent, 0.95f), mix));
			const uint32_t ink = ui::Mix(kText3, On(accent), mix);
			const ui::TextBlock play = m_fonts.Layout(Style({22, ui::Weight::SemiBold, 1.0f}), Tr("Play"), foot.w - 80, 1);
			const float x = foot.CentreX() - (22 + 8 + play.width) / 2;
			canvas.Draw(Icon::Cross, {x, foot.CentreY() - 11, 22, 22}, ink);
			canvas.Text(play, x + 30, foot.CentreY() - play.height / 2, ink);
			canvas.PopClip();
		}
		else
		{
			// the DS's: a clock with hands, square marks round it, and the month beside it
			const float cx = top.x + 138, cy = top.y + 214, r = 100;
			canvas.Rect(Box{cx, cy, 0, 0}.Inset(-r - 14), 20, Wash(0.05f));
			canvas.Ring(Box{cx, cy, 0, 0}.Inset(-r - 14), 20, 1, Wash(0.1f));
			constexpr float kTau = 6.2831853f;
			for (int hour = 0; hour < 12; hour++)
			{
				const float a = hour * kTau / 12, size = hour % 3 ? 7.0f : 12.0f;
				const float x = std::round(cx + std::sin(a) * (r - 4)), y = std::round(cy - std::cos(a) * (r - 4));
				canvas.Rect({x - size / 2, y - size / 2, size, size}, 0, hour % 3 ? Wash(0.3f) : Secondary());
			}
			const float minute = (float)local.tm_min / 60, hour = ((float)(local.tm_hour % 12) + minute) / 12;
			auto hand = [&](float turn, float length, float width, uint32_t colour) {
				canvas.Line(cx, cy, cx + std::sin(turn * kTau) * length, cy - std::cos(turn * kTau) * length, width, colour);
			};
			hand(hour, r * 0.5f, 9, kText);
			hand(minute, r * 0.78f, 6, kText);
			hand((float)local.tm_sec / 60, r * 0.8f, 2.5f, Accent());
			canvas.Rect(Box{cx, cy, 0, 0}.Inset(-7), 7, Accent());

			// the month: its days, a week a row from Sunday, today's filled
			const Box month{top.x + 276, top.y + 62, top.w - 276 - 24, 304};
			const ui::TextBlock head = m_fonts.Layout(Style({22, ui::Weight::SemiBold, 1.0f, 0, false, true}), fmt::format("{} / {}", local.tm_mon + 1, local.tm_year + 1900));
			canvas.Text(head, month.CentreX() - head.width / 2, month.y, kText);
			static constexpr int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
			const int year = local.tm_year + 1900;
			const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
			const int days = kDays[std::clamp(local.tm_mon, 0, 11)] + (local.tm_mon == 1 && leap ? 1 : 0);
			const int before = ((local.tm_wday - (local.tm_mday - 1)) % 7 + 7) % 7; // the blank days ahead of the 1st
			const float cell = month.w / 7, line = 42;
			for (int day = 1; day <= days; day++)
			{
				const int at = before + day - 1;
				const Box box{month.x + (at % 7) * cell, month.y + 40 + (at / 7) * line, cell, line};
				const bool today = day == local.tm_mday;
				if (today)
					canvas.Rect(box.Inset(1), kRadiusChip * 0.6f, accent);
				if (ps5festive::s_on && local.tm_mon == 11 && day == 25)
					canvas.Ring(box.Inset(1), kRadiusChip * 0.6f, 2.5f, kFestiveRed);
				const ui::TextBlock number = m_fonts.Layout(Style({18, today ? ui::Weight::Bold : ui::Weight::Medium, 1.0f, 0, false, true}), std::to_string(day));
				canvas.Text(number, box.CentreX() - number.width / 2, box.CentreY() - number.height / 2, today ? On(accent) : at % 7 == 0 ? kBad : kText2);
			}

			// the game in focus as a card in the bottom screen's top: its icon, its name, who made it
			const Box card{bottom.x + 24, bottom.y + 20, bottom.w - 48, 112};
			canvas.Shadow(card, kRadiusChip, 4, 14, 0x28000000);
			canvas.Rect(card, kRadiusChip, Surface2());
			canvas.Ring(card, kRadiusChip, 2, ui::SetAlpha(Accent(), focused >= 0 ? 0.35f + 0.65f * focusedMix : 0.35f));
			picture({card.x + 16, card.y + 16, 80, 80}, kRadiusChip);
			const float textX = card.x + 116, textW = card.Right() - 20 - textX;
			const ui::TextBlock words = m_fonts.Layout(Style({26, ui::Weight::Bold, 1.1f}), title, textW, by.empty() ? 2 : 1);
			const ui::TextBlock maker = m_fonts.Layout(Style({20, ui::Weight::Regular, 1.1f}), by, textW, 1);
			const float y = card.CentreY() - (words.height + (by.empty() ? 0 : 6 + maker.height)) / 2;
			canvas.Text(words, textX, y, kText);
			if (!by.empty())
				canvas.Text(maker, textX, y + words.height + 6, Secondary());
		}
		canvas.PopAlpha();

		canvas.PushAlpha(Enter(2));
		ConsoleToolsDraw(canvas, false);
		canvas.PopAlpha();
	}

	void Shell::ConsoleChannelsDraw(Canvas& canvas, float scroll)
	{
		const int offset = ArticTiles();
		const int total = (int)m_shelf.size() + offset;
		const int pages = std::max(1, (total + kChannelPage - 1) / kChannelPage);
		const int page = m_libraryIndex / kChannelPage;
		const bool tilesFocused = m_consoleDock < 0 && !m_onBar;

		// an arrow at each side with a page beyond it, at the screen's edges as the Wii's were
		canvas.PushAlpha(Enter(1));
		for (int way = -1; way <= 1; way += 2)
		{
			const bool more = way < 0 ? page > 0 : page < pages - 1;
			const float mix = FocusMix(FocusKey("console-arrow", (uint64_t)way + 2), more);
			if (mix <= 0.01f)
				continue;
			const float cx = way < 0 ? kChannelsLeft - 84 : kChannelsLeft + kChannelsW + 84;
			const Box arrow{cx - 36, kChannelsTop + kChannelsH / 2 - 36, 72, 72};
			canvas.PushAlpha(mix);
			Glass(canvas, arrow, 36, Surface2());
			canvas.Draw(way < 0 ? Icon::ChevronLeft : Icon::ChevronRight, arrow.Inset(20), Accent());
			canvas.PopAlpha();
		}

		// every slot of the pages near the one shown: a channel, or empty, as the Wii kept its slots
		auto drawChannel = [&](int i, float mix) {
			const Box box = ChannelSlot(i, scroll).Scaled(1 + (m_settings.ui.reduceMotion ? 0.0f : 0.04f * mix));
			canvas.Shadow(box, kRadiusCard, 6 + 10 * mix, 18 + 20 * mix, ui::SetAlpha(0xff000000, 0.16f + 0.16f * mix));
			Glass(canvas, box, kRadiusCard, Surface2());
			ConsoleArt(canvas, i, box.Inset(8), kRadiusCard - 8);
			return box;
		};
		canvas.PushClip({0, kChannelsTop - 40, 1920, kChannelsH + 80});
		std::vector<std::tuple<float, float, int>> lifted;
		const int first = std::max(0, (int)std::floor(scroll) - 1), last = std::min(pages - 1, (int)std::ceil(scroll) + 1);
		for (int i = first * kChannelPage; i < (last + 1) * kChannelPage; i++)
		{
			const Box slot = ChannelSlot(i, scroll);
			if (slot.Right() < -40 || slot.x > 1960)
				continue;
			if (i >= total)
			{
				// a set with nothing on: its lines
				EmptyPlace(canvas, slot, kRadiusCard);
				for (float y = 14; y < slot.h - 10; y += 9)
					canvas.Rect({slot.x + 10, slot.y + y, slot.w - 20, 2}, 0, Wash(0.045f));
				continue;
			}
			const bool on = i == m_libraryIndex && tilesFocused;
			const float mix = FocusMix(ConsoleTileKey(i), on);
			if (mix > 0.002f || on)
				lifted.push_back({mix + (on ? 1 : 0), mix, i});
			else
				GameTarget(drawChannel(i, 0), kRadiusCard, i, false);
		}
		std::sort(lifted.begin(), lifted.end());
		for (const auto& [order, mix, i] : lifted)
		{
			const Box box = drawChannel(i, mix);
			GameTarget(box, kRadiusCard, i, i == m_libraryIndex && tilesFocused);
			if (i == m_libraryIndex && tilesFocused)
				Focus(box, kRadiusCard);
		}
		canvas.PopClip();
		canvas.PopAlpha();

		// the bar under them, across the screen: its edge dips in the middle, the clock in the dip, what is in focus
		// named under it, the tools at its ends
		canvas.PushAlpha(Enter(2));
		{
			constexpr float kPi = 3.14159265f, kLength = 960 / kPi; // one dip across the screen
			auto curve = [&](float up, uint32_t colour) {
				const float top = kCurve - kDip - up;
				canvas.Wave({0, top - 2, 1920, 1080 - top + 2}, kCurve - up, kDip, kLength, -kPi / 2, colour);
			};
			for (int i = 4; i >= 1; i--)
				curve(5 + i * 5.0f, 0x08000000); // its shadow
			curve(5, Accent());
			curve(0, ui::SetAlpha(LightGround() ? kInk1 : ui::Mix(kInk2, kText, 0.05f), 1.0f));
			curve(-26, Wash(0.03f));
		}
		std::tm local{};
		const ui::TextBlock time = m_fonts.Layout(Style({56, ui::Weight::SemiBold, 1.0f, 0, false, true}), ClockWords(local));
		canvas.Text(time, 960 - time.width / 2, kCurve + kDip - 14 - time.height, Secondary());
		const ui::TextBlock name = m_fonts.Layout(Style({26, ui::Weight::SemiBold, 1.0f}), ConsoleFocusName(), 760, 1);
		canvas.Text(name, 960 - name.width / 2, kCurve + kDip + 20, kText);
		ConsoleToolsDraw(canvas, false);
		canvas.PopAlpha();
	}

	void Shell::ConsoleDiscsDraw(Canvas& canvas, float scroll)
	{
		const int offset = ArticTiles();
		const int total = (int)m_shelf.size() + offset;
		const bool tilesFocused = m_consoleDock < 0 && !m_onBar;
		constexpr float kCx = 960, kCy = 450, kBig = 400, kSmall = 240;

		// the discs along a curve, the one in the middle large, the ones furthest drawn first
		canvas.PushAlpha(Enter(1));
		std::vector<std::pair<float, int>> order;
		for (int i = 0; i < total; i++)
			if (std::fabs(i - scroll) < 4.5f)
				order.push_back({-std::fabs(i - scroll), i});
		std::sort(order.begin(), order.end());
		int focused = -1;
		float focusedMix = 0;
		for (const auto& [far, i] : order)
		{
			const float d = i - scroll, a = std::fabs(d);
			const float x = kCx + (d < 0 ? -1 : 1) * (a <= 1 ? a * 330 : 330 + (a - 1) * 240);
			const float y = kCy + 14 * std::min(a * a, 9.0f);
			const float size = kBig - (kBig - kSmall) * std::min(a, 1.0f);
			const Box box{x - size / 2, y - size / 2, size, size};
			const bool on = i == m_libraryIndex && tilesFocused;
			const float mix = FocusMix(ConsoleTileKey(i), on);
			canvas.PushAlpha(std::clamp(4.2f - a, 0.0f, 1.0f));
			canvas.Shadow(box, size / 2, 10, 30, 0x40000000);
			const std::string& real = i < offset ? std::string() : RealMedia(m_side, m_games[m_shelf[i - offset]]);
			const ui::Picture* scan = real.empty() ? nullptr : &m_images->Get(real);
			if (scan && scan->texture)
			{
				// the real disc, GameTDB's picture of it, its rim drawn over the picture's
				canvas.Image(scan->texture, box, size / 2);
				canvas.Ring(box, size / 2, 2, Wash(0.2f));
			}
			else
			{
				canvas.Rect(box, size / 2, Surface2()); // its rim
				ConsoleArt(canvas, i, box.Inset(size * 0.03f), size * 0.47f, true);
				// its hub with the hole in it
				const Box hub = Box{x, y, 0, 0}.Inset(-size * 0.17f);
				canvas.Rect(hub, size * 0.17f, Solid(0.3f));
				canvas.Ring(hub, size * 0.17f, 1.5f, Wash(0.16f));
				canvas.Rect(Box{x, y, 0, 0}.Inset(-size * 0.05f), size * 0.05f, kInk0);
			}
			// its shine
			canvas.RadialGradient(box, size / 2, 0x30ffffff, 0x00ffffff, x - size * 0.18f, y - size * 0.22f, size * 0.5f, size * 0.5f);
			canvas.PopAlpha();
			GameTarget(box, size / 2, i, on);
			if (on)
			{
				focused = i;
				focusedMix = mix;
				Focus(box.Inset(-kRingGap), size / 2 + kRingGap);
			}
		}
		// the one in focus named under it, and who made it
		if (focused >= 0)
		{
			canvas.PushAlpha(focusedMix);
			const ui::TextBlock title = m_fonts.Layout(Style({32, ui::Weight::SemiBold, 1.0f}), ConsoleFocusName(), 1200, 1);
			canvas.Text(title, kCx - title.width / 2, kCy + kBig / 2 + 34, kText);
			if (focused >= offset)
			{
				const ui::TextBlock by = m_fonts.Layout(Style({24, ui::Weight::Regular, 1.0f}), Byline(m_games[m_shelf[focused - offset]]), 1200, 1);
				canvas.Text(by, kCx - by.width / 2, kCy + kBig / 2 + 34 + title.height + 10, Secondary());
			}
			canvas.PopAlpha();
		}
		canvas.PopAlpha();

		canvas.PushAlpha(Enter(2));
		ConsoleToolsDraw(canvas, true);
		canvas.PopAlpha();
	}

	void Shell::ConsoleShelfDraw(Canvas& canvas, float scroll)
	{
		const Menu menu = MenuOf(m_side);
		const Lane lane = LaneOf(menu, m_side);
		const Look look = LookOf(m_side);
		const int offset = ArticTiles();
		const int total = (int)m_shelf.size() + offset;
		const bool tilesFocused = m_consoleDock < 0 && !m_onBar;

		// the shelf: a plank across the screen, what is on it standing on it, the one in focus lifted off it
		canvas.PushAlpha(Enter(1));
		const float shelfY = ShelfY(look);
		const Box plank{48, shelfY, 1920 - 96, 22};
		canvas.Shadow(plank, 8, 10, 26, 0x38000000);
		Glass(canvas, plank, 8, Surface2());
		canvas.Rect({plank.x, plank.Bottom() - 4, plank.w, 4}, 2, Wash(0.12f));
		auto drawItem = [&](int i, float mix) {
			const float scale = 1 + (m_settings.ui.reduceMotion ? 0.0f : 0.04f * mix);
			const float lift = m_settings.ui.reduceMotion ? 0.0f : kShelfLift * mix;
			const float x = LaneX(lane, i, scroll) + look.w / 2;
			const float w = look.w * scale;
			if (look.body == Body::Media && i >= offset)
			{
				// the real thing's picture, else its body under its box art
				Game& game = m_games[m_shelf[i - offset]];
				const float h = w * MediaShapeOf(m_side).slot;
				const std::string& real = RealMedia(m_side, game);
				float radius = 0;
				const Box box = DrawMedia(canvas, m_side, game, {x - w / 2, shelfY - h - lift, w, h}, real, true, Surface(), radius);
				if (real.empty())
					canvas.Ring(box, radius, 1, Wash(0.12f)); // its edge, where the theme's ground is as dark as it
				StatusBadge(canvas, game, box, 0);
				return box;
			}
			const Box box{x - w / 2, shelfY - look.h * scale - lift, w, look.h * scale};
			ConsoleBody(canvas, look.body == Body::Cabinet, i, box);
			// (the focus goes round a building's eaves, which are out past its walls)
			return look.body == Body::Building ? Box{box.x - box.w * 0.06f, box.y, box.w * 1.12f, box.h} : box;
		};
		int focused = -1;
		float focusedMix = 0;
		Box focusedRing{};
		std::vector<std::tuple<float, float, int>> lifted;
		for (int i = 0; i < total; i++)
		{
			const float x = LaneX(lane, i, scroll);
			if (x + lane.item < -40 || x > 1960)
				continue;
			const bool on = i == m_libraryIndex && tilesFocused;
			const float mix = FocusMix(ConsoleTileKey(i), on);
			if (mix > 0.002f || on)
				lifted.push_back({mix + (on ? 1 : 0), mix, i});
			else
				GameTarget(drawItem(i, 0), kRadiusCard, i, false);
		}
		std::sort(lifted.begin(), lifted.end());
		for (const auto& [order, mix, i] : lifted)
		{
			const Box box = drawItem(i, mix);
			GameTarget(box, kRadiusCard, i, i == m_libraryIndex && tilesFocused);
			if (i == m_libraryIndex && tilesFocused)
			{
				focused = i;
				focusedMix = mix;
				focusedRing = box.Inset(-kRingGap);
				Focus(focusedRing, kRadiusCard);
			}
		}
		if (focused >= 0)
			ConsoleNameOver(canvas, ConsoleFocusName(), focusedRing, focusedMix);
		canvas.PopAlpha();

		canvas.PushAlpha(Enter(2));
		ConsoleToolsDraw(canvas, true);
		canvas.PopAlpha();
	}

	void Shell::ConsoleBody(Canvas& canvas, bool cabinet, int i, const Box& box)
	{
		// the VS. System's cabinet or the Satellaview's building, drawn plainly in the theme's greys and the side's
		// colour, its game's picture on its screen or in its window
		const float x = box.x, y = box.y, w = box.w, h = box.h, cx = box.CentreX();
		const uint32_t solid = Solid(0.12f);
		const uint32_t grey = ui::Mix(solid, kText, 0.1f);
		const uint32_t charcoal = ui::Mix(solid, 0xff000000, 0.5f);
		const uint32_t accent = ui::SetAlpha(Accent(), 1.0f);
		auto label = [&](const Box& art, float radius) {
			canvas.Rect(art.Inset(-3), radius + 3, Wash(0.12f));
			canvas.Rect(art, radius, Surface());
			ConsoleArt(canvas, i, art, radius);
		};
		if (cabinet)
		{
			// an arcade cabinet: its marquee, its screen, its controls and its coin door
			canvas.Shadow(box, 14, 8, 24, 0x38000000);
			canvas.Rect(box, 14, ui::Mix(accent, 0xff000000, 0.45f));
			canvas.Rect({x + w * 0.06f, y + h * 0.04f, w * 0.88f, h * 0.12f}, 8, accent);
			const Box screen{x + w * 0.1f, y + h * 0.2f, w * 0.8f, h * 0.42f};
			canvas.Rect(screen, 8, ui::Mix(solid, 0xff000000, 0.8f));
			label(screen.Inset(6), 4);
			const Box panel{x + w * 0.04f, y + h * 0.66f, w * 0.92f, h * 0.1f};
			canvas.Rect(panel, 6, solid);
			const float stickX = x + w * 0.25f, stickY = panel.CentreY();
			canvas.Line(stickX, stickY, stickX, stickY - h * 0.05f, 4, charcoal);
			canvas.Rect({stickX - w * 0.045f, stickY - h * 0.05f - w * 0.045f, w * 0.09f, w * 0.09f}, w * 0.045f, accent);
			for (int k = 0; k < 2; k++)
			{
				const float bx = x + w * (0.6f + k * 0.16f), r = w * 0.04f;
				canvas.Rect({bx - r, stickY - r, 2 * r, 2 * r}, r, ui::Mix(accent, 0xffffffff, 0.4f));
			}
			const Box door{cx - w * 0.13f, y + h * 0.83f, w * 0.26f, h * 0.11f};
			canvas.Rect(door, 4, Wash(0.14f));
			canvas.Rect({door.CentreX() - w * 0.015f, door.y + h * 0.02f, w * 0.03f, h * 0.05f}, 2, Wash(0.3f));
			canvas.Ring(box, 14, 1, Wash(0.12f));
			return;
		}
		// a house of the town: its roof in the side's colour, its window the game, its door
		const Box walls{x, y + h * 0.22f, w, h * 0.78f};
		canvas.Shadow(walls, 10, 8, 24, 0x38000000);
		canvas.Triangle(x - w * 0.05f, y + h * 0.25f, x + w * 1.05f, y + h * 0.25f, cx, y, accent, 0, 8);
		canvas.Rect(walls, 10, grey);
		const Box window{x + w * 0.12f, y + h * 0.31f, w * 0.76f, h * 0.42f};
		canvas.Rect(window.Inset(-6), 8, ui::Mix(accent, 0xff000000, 0.3f));
		label(window, 4);
		canvas.Rect({cx - w * 0.12f, y + h * 0.8f, w * 0.24f, h * 0.2f}, 10, ui::Mix(solid, 0xff000000, 0.45f));
		canvas.Ring(walls, 10, 1, Wash(0.12f));
	}
}
