// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PS5-ECAM: the new launcher's insides (shell.h). One Shell holds the state of every screen; each
// screen's file (library.cpp, hub.cpp, settings.cpp, pages.cpp, setup.cpp) has its
// Update, which takes the frame's buttons, and its Draw, which records the frame; shell.cpp has the
// loop, the bar, the hints, the backdrop and the overlays (the dropdown, a setting's help, the Game
// menu, the keyboard, the update sheet, toasts and the launch). widgets.cpp draws the parts they
// share, as the design's tokens say.

#pragma once

#include "../shell.h"
#include "../actions.h"
#include "../../app/boxart.h"
#include "../../app/catalog.h"
#include "../../app/cheats.h"
#include "../../app/compatibility.h"
#include "../../app/discovery.h"
#include "../../app/game_archives.h"
#include "../../app/gameinfo.h"
#include "../../app/lang.h"
#include "../../app/netfs.h"
#include "../../app/saves.h"
#include "../../retro/library.h"
#include "../../retro/launch.h"
#include "../../retro/porpoise_game.h"
#include "../../retro/porpoise_saves.h"
#include "../../retro/porpoise_settings.h"
#include "../../libretro/game.h"
#include "../../libretro/plays.h"
#include "../../eden/extras.h"
#include "../../platform/platform.h"
#include "../../ui/canvas.h"
#include "../../ui/feedback.h"
#include "../../ui/images.h"
#include "../../ui/input.h"
#include "../../ui/motion.h"
#include "../../ui/qr.h"
#include "../../ui/theme.h"
#include "../../ui/tokens.h"

#include <fmt/format.h>

#include <array>
#include <atomic>
#include <ctime>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

namespace ps5shell
{
	using System = ps5launcher::System;
	using ui::Box;
	using ui::Button;
	using ui::Canvas;
	using ui::Icon;
	using ps5lang::kOnPs5;
	using ps5lang::Tr;
	using ps5lang::TrC;
	using ps5lang::TrF;
	using ps5lang::TrFC;
	using ps5lang::TrMark;
	using ps5lang::TrMarkC;
	using ps5lang::TrP;

	enum class ScreenId
	{
		WhatsNew, // what a version brings, once, after an update (whatsnew.cpp)
		Welcome, // a new version's new options, once (welcome.cpp)
		Setup,
		Library,
		Hub,
		Settings,
		Packs,
		Player,
		Mapping,
		Files,
		Artic,
		Updates, // Updates and DLC (6.12)
		Shares,	 // Network shares (6.14)
		Timeline, // every console's games on one shelf, oldest to newest (timeline.cpp)
		Start,	  // the first start's setup, one question a screen (firststart.cpp)
	};

	struct ShareJob; // shares.cpp: a test or a look around the network, on a thread of its own

	// A game as the shell shows it: the catalogue's entry, and what was looked up for it
	struct Game
	{
		ps5catalog::Entry entry;
		std::string boxArt;		  // GameTDB's cover, when fetched
		std::string box, boxPath; // 3D box art: its box's picture at the LaunchBox Games Database, and its file once here
		bool boxLooked = false;
		uint32_t boxArrivals = 0; // ps5boxart::BoxArrivals when its file was last looked for
		std::string icon;		  // the game's own icon, once looked for
		bool iconLooked = false;
		std::string bootScreen;	  // Wii U: its boot screen (bootTvTex), the backdrop, once looked for
		bool bootScreenLooked = false;
		std::string shot;		  // Orbit: the picture of its latest save state, once looked for
		bool shotLooked = false;
		const ps5compat::Report* report = nullptr;
		ps5gameinfo::Info info;
		bool known = false;		  // GameTDB knows it
		int year = 0;
		std::string sortName;	  // lower case, "the" moved out of the way
		float shape = 0;		  // its cover's width beside its height, once it has been drawn in Orbit's row
		std::string shown, tags;  // its name as shown, and what its file's name adds in brackets (shown_name.h)
		int packsOn = -1;		  // Wii U: graphic packs on, once asked
	};

	struct Hint
	{
		Icon icon; // R1 and R2 stand for their pairs, L1 R1 and L2 R2
		std::string text;
		const char* key = nullptr; // a key with no glyph of its own (R3): its name on a chip, in place of the icon
	};

	// A row of Settings, or of a page's list
	struct Row
	{
		enum class Kind
		{
			Toggle,	   // on or off
			Choice,	   // one of options: Left and Right step, Cross opens the dropdown
			Slider,	   // 0 to 100 in steps
			Stepper,   // one of options, shown as pips
			Segmented, // two or three options side by side
			Swatches,  // the borders
			Action,	   // Cross does it; the value says what came of it
			Hold,	   // Cross held does it (hold to confirm)
			Link,	   // Cross opens a page
		} kind = Kind::Action;
		std::string id;
		std::string label, value;
		std::string description; // one line, under it while focused
		std::string help;		 // Triangle's
		bool on = false;		 // Toggle
		int index = 0;			 // Choice, Stepper, Segmented, Swatches: the one in use
		std::vector<std::string> options;
		float fraction = 0;		 // Slider
		bool dimmed = false;
		bool needsCore = false;	 // a Wii U row Cemu's core must be up for
		std::string setting;	 // a game can have its own of it: its name in ps5cemu.json (game settings)
		bool fromSide = false;	 // game settings: the side's value, the game has none of its own
		std::string group;		 // Settings: the › page it is on, behind its row (empty: the page itself)
		std::string opens;		 // Settings: a › row's page, whose rows it stands for
		ui::TextureId icon = 0;	  // a save's: before its label
		ui::TextureId banner = 0; // and before its value
		float bannerAspect = 3;
	};

	// A console's controller (or the handheld that is its controller), centred on cx, cy and about s wide:
	// its icon (RetroArch's, port/ui/consoles) in body, its colour, once it is on the GPU; else drawn in a
	// few rounded shapes, cut its screens and buttons, second the Switch's other Joy-Con and the Game Boy's
	// screen (consoles.cpp)
	// what a side's games came on: how tall its slot is, and the thing drawn in it, for a width of 1 (timeline.cpp)
	struct MediaShape
	{
		float slot, body;
	};
	MediaShape MediaShapeOf(System side);

	// the Timeline's mark in the console lists (consoles.cpp): its ruler's line, and a console's dot on each of three stems
	void DrawTimelineMark(Canvas& canvas, float cx, float cy, float s, uint32_t body, const uint32_t dots[3]);
	void DrawConsole(Canvas& canvas, System side, float cx, float cy, float s, uint32_t body, uint32_t cut, uint32_t second,
		const ui::Picture* icon = nullptr);

	struct SettingsPage
	{
		std::string id, title, subtitle;
		Icon icon;
		bool app = false; // Playtendeux's own, the same on every side: under the side's, past a line
	};

	class Shell
	{
	public:
		Shell(ps5settings::Launcher& settings, ps5launcher::Status& status, const std::function<void(System)>& prepare);
		~Shell();
		Outcome Run(std::optional<ps5launcher::Choice>& choice);

		// -- the frame ------------------------------------------------------------------------
		void Frame();
		void Update(const ui::Actions& actions);
		void Draw(Canvas& canvas);
		void DrawScreen(Canvas& canvas, bool overlay); // the screen open, on its backdrop
		void DrawBackdrop(Canvas& canvas);
		const ui::Picture& BackdropPicture(const std::string& path); // a game's picture as the layout shows it behind the page
		void DrawBackdropPictures(Canvas& canvas, float mix, float alpha); // the one before's, fading into the open one's
		bool BackdropReady(const std::string& path); // and whether it can be faded to (loaded, or there is none)
		void DrawBubbles(Canvas& canvas, float alpha); // the Wii U side's motif, rising
		void DrawWaves(Canvas& canvas, float alpha);   // the 3DS side's, rolling
		void DrawPixels(Canvas& canvas, float alpha);  // the DS side's, rounded pixels rising
		void DrawJoyCons(Canvas& canvas, float alpha); // the Switch side's, rounded bars drifting in pairs
		void DrawConsoleMotif(Canvas& canvas, float alpha); // a later console's own (consoles.cpp)
		void DrawSideMotif(Canvas& canvas, float alpha); // the side's own
		void DrawBar(Canvas& canvas, bool tabs);
		void DrawMark(Canvas& canvas, float cx, float cy, float radius); // the top left's: every console's controller in a ring
		float DrawWordmark(Canvas& canvas, float x, float centreY, float height, uint32_t colour); // the logo's name; its width
		void DrawBareConsole(Canvas& canvas, System side, const Box& box, float open); // a side's in the bar's carousel: its controller (consoles.cpp)
		const ui::Picture* ConsoleIcon(System side, float size); // its icon at about size wide, once on the GPU (consoles.cpp)
		void DrawFestive(Canvas& canvas); // Christmas mode's snow and lights, behind the screen (festive.cpp)
		void DrawSnowBank(Canvas& canvas); // and what has settled, over it
		void DrawHat(Canvas& canvas, float x, float y, float size, float tilt); // and a hat, its brim's middle at x, y
		const std::string* m_prompts = nullptr; // the buttons of the controller in hand (platform::ButtonPrompts)
		float m_hintsLeft = 1920; // where the last frame's hints began, for what is said beside them
		void DrawHints(Canvas& canvas, const std::vector<Hint>& hints, uint32_t ink = 0); // ink: a ground of the screen's own's
		void DrawOverlays(Canvas& canvas);
		std::vector<Hint> Hints() const;

		// -- sides and games ----------------------------------------------------------------------
		bool IsWiiU() const { return m_side == System::WiiU; }
		bool Is3ds() const { return m_side == System::N3ds; }
		bool IsDs() const { return m_side == System::Nds; }
		bool IsRetro() const { return ps5retro::IsRetro((int)m_side); }
		bool IsSwitch() const { return m_side == System::Switch || m_side == System::Switch2; }
		bool IsSwitch2() const { return m_side == System::Switch2; }
		static constexpr int kSides = ps5launcher::kSideCount;
		static int SideIndex(System side) { return (int)side; } // 0 Wii U, 1 3DS, 2 DS, 3 Switch: its bit in ui.sides, its catalogue
		int SideIndex() const { return SideIndex(m_side); }
		// the bar's order (the owner's, 2026-10-22): Wii U, Switch, DS, 3DS; m_barFocus counts in it
		// (a later side beside its family's: Switch 2 after the Switch, the 64DD and the iQue Player after the N64,
		// Satellaview after the SNES, the Famicom Disk System and VS. System after the NES, the Super Game Boy after
		// the Game Boy, Game & Watch last)
		static constexpr System kBarOrder[kSides] = {System::WiiU, System::Switch, System::Switch2, System::Nds, System::N3ds, System::GameCube,
			System::Wii, System::N64, System::N64dd, System::Ique, System::Snes, System::Satellaview, System::Nes, System::Fds, System::VsSystem, System::Gba,
			System::Gbc, System::Gb, System::Sgb, System::VirtualBoy, System::PokemonMini, System::GameWatch};
		static int BarIndex(System side)
		{
			for (int i = 0; i < kSides; i++)
				if (kBarOrder[i] == side)
					return i;
			return 0;
		}
		static System BarSide(int position) { return kBarOrder[position < 0 ? 0 : position % kSides]; }
		// the sides the bar offers (Settings > Launcher, ui.sides): at least one
		bool SideShown(System side) const { return m_settings.ui.sides & (1 << SideIndex(side)); }
		int SidesShown() const
		{
			int shown = 0;
			for (int i = 0; i < kSides; i++)
				shown += m_settings.ui.sides >> i & 1;
			return shown;
		}
		System NextShownSide(System side) const;
		System FirstShownSide() const;
		void SidesChanged(); // a side hidden while open: the first one shown instead
		static const char* SideTitle(System side) { return ps5launcher::SideTitle(side); }
		static const char* SystemName(System side)
		{
			return ps5retro::IsRetro((int)side) ? ps5retro::Of((int)side).name : side == System::Switch2 ? "Nintendo Switch 2" : side == System::N3ds ? "Nintendo 3DS" : side == System::Nds ? "Nintendo DS" : side == System::Switch ? "Nintendo Switch" : "Wii U";
		}
		ps5catalog::System CatalogSide() const { return (ps5catalog::System)SideIndex(); }
		static ps5boxart::System BoxSide(System side)
		{
			return side == System::N3ds ? ps5boxart::System::N3ds : side == System::Nds ? ps5boxart::System::Nds :
				side == System::Switch || side == System::Switch2 ? ps5boxart::System::Switch :
										  ps5boxart::System::WiiU;
		}
		ps5boxart::System BoxOf(const ps5emu::Game&) const { return IsPorpoise() ? ps5boxart::System::GameCubeWii : BoxSide(m_side); }
		bool CoreReady() const { return !IsWiiU() || m_status.coreReady; }
		// what a game's ID shows as: its title ID, a DS game's game code (the ID it is given stays out of
		// sight), a Switch game's title ID when its file's name has one (not the one made from its path,
		// ps5eden::kIdTag), else nothing
		std::string ShownId(const ps5emu::Game& game) const
		{
			if (IsDs())
				return game.gameId;
			if (IsSwitch() && (game.titleId >> 56) == 0x5A)
				return {};
			return ps5actions::Hex(game.titleId);
		}
		const std::string& Notice() const
		{
			return IsRetro() ? m_status.noticeRetro[ps5retro::Slot(SideIndex())] : Is3ds() ? m_status.notice3ds : IsDs() ? m_status.noticeDs : IsSwitch2() ? m_status.noticeSwitch2 : IsSwitch() ? m_status.noticeSwitch : m_status.notice;
		}
		bool SystemScanning() const;
		// the side's folder looked through again, its list replaced with what is found (also one a network
		// share's that this session kept the last look of, #75)
		void LookForGames();
		// the open side's colour, gliding from the one before's as the console changes (OpenSide); another side's
		// (AsSide) as it is
		uint32_t Accent() const
		{
			const uint32_t own = AccentOf(m_side);
			return m_side == m_openSide && !m_sideMix.Done(m_now) ? ui::Mix(m_accentFrom, own, m_sideMix.Value(m_now)) : own;
		}
		static uint32_t AccentOf(System side)
		{
			// a later side's own colour (ps5retro::kSystems), darker on a light theme's ground, as the first
			// four's are there (ui/theme.cpp)
			if (ps5retro::IsRetro((int)side))
			{
				const uint32_t rgb = ps5retro::Of((int)side).colour;
				const uint32_t colour = 0xff000000 | (rgb & 0xff) << 16 | (rgb & 0xff00) | (rgb >> 16 & 0xff);
				return ui::LightTheme() ? ui::Mix(colour, 0xff000000, 0.3f) : colour;
			}
			return side == System::N3ds ? ui::tokens::kN3ds : side == System::Nds ? ui::tokens::kNds : (side == System::Switch || side == System::Switch2) ? ui::tokens::kNx : ui::tokens::kWiiu;
		}
		std::string& GamesFolder(System side) { return side == System::WiiU ? m_settings.gamesFolder : Handheld(side).gamesFolder; }
		const std::string& GamesFolder(System side) const { return side == System::WiiU ? m_settings.gamesFolder : Handheld(side).gamesFolder; }
		// a handheld side's settings (the 3DS's, the DS's or the Switch's: the same shape)
		ps5settings::N3ds& Handheld(System side) { return ps5retro::IsRetro((int)side) ? m_settings.retro[ps5retro::Slot((int)side)] : side == System::Nds ? m_settings.nds : side == System::Switch2 ? m_settings.nx2 : side == System::Switch ? m_settings.nx : m_settings.n3ds; }
		const ps5settings::N3ds& Handheld(System side) const
		{
			return ps5retro::IsRetro((int)side) ? m_settings.retro[ps5retro::Slot((int)side)] : side == System::Nds ? m_settings.nds : side == System::Switch2 ? m_settings.nx2 : side == System::Switch ? m_settings.nx : m_settings.n3ds;
		}
		uint64_t& LastGame(System side) { return side == System::WiiU ? m_settings.lastGame : Handheld(side).lastGame; }
		std::vector<uint64_t>& RecentOf(System side) { return side == System::WiiU ? m_settings.recent : Handheld(side).recent; }
		void OpenSide(System side, bool first, ScreenId tab = ScreenId::Library);
		// The console lists (the bar's carousel, Orbit's dial) turned to another stop, a side by its place in the
		// bar or the Timeline (kTimelineBar): what is shown leaves, the change is made once it is out of sight
		// (ChangeTo), and the new stop's arrives, while the bar and the dial go on turning
		void TurnTo(int stop, int step, ui::Cue cue = ui::Cue::Select);
		void SwitchSide(System side); // turned to a side, the way it lies from here
		void ChangeTo(int stop);
		void ChangeSide(System side); // a side opened now, its content arriving
		void PollTurn();
		void Arrive(int step); // the content comes in, from where that step leads
		bool CoversRead();	   // the covers a console opens on are there (or have none): it comes with them
		// the stop the bar and the dial show: the one being turned to, already
		int StopShown() const { return m_turnTo ? *m_turnTo : m_timelineStop ? kTimelineBar : BarIndex(m_side); }
		// How much of the console's own content shows as the console changes (1: all of it), and how far it has
		// slid; a part of a screen drawn inside a Turning goes and comes with it
		float Shown() const { return m_shown.Value(m_now); }
		struct Turning
		{
			Canvas& canvas;
			Turning(const Shell& shell, Canvas& on) : canvas(on)
			{
				canvas.PushAlpha(shell.Shown());
				canvas.PushOffset(shell.m_shownFrom * (1 - shell.Shown()), 0);
			}
			~Turning()
			{
				canvas.PopOffset();
				canvas.PopAlpha();
			}
			Turning(const Turning&) = delete;
			Turning& operator=(const Turning&) = delete;
		};
		// the open side's emulator asked for its games; a side of the same program as one still looking waits for it
		void PrepareSide();
		void TakeList(); // what the side's scan found, into the catalogue
		void LoadGames();
		void PollGames();
		void PollCore(); // Cemu's library, loading beside the launcher (ps5emu::StartCore): ready, or why not
		void MakeGame(Game& game, const ps5catalog::Entry& entry);
		// how a game of a side runs (app/compatibility.h), or null: none known, or the badges off (Settings > Launcher)
		const ps5compat::Report* ReportOf(System side, const Game& game) const;
		// every game's again: a newer feed came, or the badges were turned on or off
		void FindReports();
		// a Switch game's cover: a picture beside it, else GameTDB's box art or its own icon (Settings > Online)
		std::string SwitchCover(const ps5emu::Game& game) const;
		std::string IconOf(Game& game);
		// The backdrop's picture (7.4): a Wii U game's boot screen (looked for at most one a frame,
		// sharing the icons' budget: each mounts the game), else the box art
		std::string BackdropOf(Game& game);
		const ui::Picture& Cover(Game& game, bool blurred = false);
		int FindGame(uint64_t titleId) const;
		std::string Byline(const Game& game) const;
		std::string About(const Game& game) const; // a classic's region and revision, then the byline
		std::string Played(const Game& game) const;
		std::string LastPlayedWords(int64_t when) const;
		void SaveSettings();
		// the language Settings names (or the PS5's) read again, and everything that keeps words said again
		void ApplyLanguage();
		// the PS5's own language first, then every language in its own words; index: the one in use
		std::vector<std::string> LanguageOptions(int& index) const;
		void OpenLanguagePicker(const std::string& kicker);
		void SetLanguage(int index); // LanguageOptions' index: the menus in that language, at once
		void FetchBoxArt();
		void RememberCount();
		// a game of the side's chosen: a 3DS or Wii U game in an archive unpacked first (StartUnpacking),
		// unless its copy is kept from before, and a Switch game on a network share copied (StartCopying)
		// resume: Resume where you left off (Choice::resume); safe: whether it starts safely, once the player has
		// said (Choice::safe), who is asked when the game keeps crashing
		void Launch(int index, bool resume = false, std::optional<bool> safe = {});
		bool SafeStarts() const; // this side's emulator can start a game with nothing extra
		void LaunchChosen(int index, const std::string& launchPath); // launchPath: its unpacked copy, or empty
		bool m_resumeNext = false; // the launch on its way resumes (an archive unpacking first keeps it)
		bool m_safeNext = false;   // and it is a safe start
		void LaunchGame(const ps5emu::Game& game, const std::string& caption, const std::string& cover = {});
		// the launch's picture (launch.cpp): the loading screen every side starts its games behind, its cover come
		// from the shelf
		void LaunchShow(const ps5emu::Game& game, const std::string& cover, const std::string& caption);
		void LaunchBack(); // the game did not start after all: the launcher again
		float LaunchShown() const; // 0: the launcher; 1: the picture, over all of it
		void DrawLaunch(Canvas& canvas);
		void DrawLaunchDark(Canvas& canvas);
		std::string LaunchCover(Game& game);
		static uint64_t CoverKey(System side, uint64_t titleId);
		bool LaunchHides(uint64_t key, const Box& box) const; // the shelf's own of the cover on its way
		// a game in an archive unpacked on a thread of its own (app/game_archives.h), its sheet over the
		// launcher, Circle stopping it; started once it is done
		void StartUnpacking(int index);
		// a Switch game's files on a network share copied to the PS5 the same way (#101). Every time, as only
		// that thread asks the share: with nothing new to copy the game starts before its sheet is seen
		void StartCopying(int index, std::vector<ps5archive::Shared> files);
		void PollUnpacking();
		bool UnpackShown() const { return m_unpack.open || m_now - m_unpack.goneAt < ui::tokens::kSheetOutSeconds; } // its sheet, going too
		void StopUnpacking(); // and joins its thread
		void Toast(const std::string& text);

		// -- shared drawing (widgets.cpp) ----------------------------------------------------------
		ui::TextStyle Style(ui::TextStyle style) const; // larger text, when asked for
		uint32_t Secondary() const;	 // text at 70 %, or full in high contrast
		uint32_t Tertiary() const;
		uint32_t Kicker() const;	 // a small heading over a page or a card: the side's colour, or as text in high contrast
		uint32_t Surface() const;	 // glass, or opaque in high contrast
		uint32_t Surface2() const;
		// the theme's text colour, faint: white over a dark theme, ink over a light one (for a track, a
		// hairline, a chip's ground); what is drawn on a picture stays white instead
		uint32_t Wash(float alpha) const;
		// own: the lens is the box's, opening with it where it stands, rather than one gliding over to it
		void Focus(const Box& box, float radius, uint32_t glow = 0, bool own = false);
		void DrawLens(Canvas& canvas, const Box& box, float radius); // its look, where it is; a menu over the screen draws its own
		void DrawFocusRing(Canvas& canvas);
		// how far a part is into its focused look, 0 to 1, gliding as the focus comes and goes, so what grows
		// or lifts with the focus does not jump (widgets.cpp); key: what the part is, the same every frame
		float FocusMix(uint64_t key, bool focused);
		// 0 to 1 as the words about what has the focus arrive: from the start when the key changes, from more
		// than half while a direction is held, so they are never gone while the focus runs along a row
		float Arrival(uint64_t key);
		// a row of tiles of their own widths, slid under the focus: the one in focus at the row's left, what comes
		// after it at its right; near the row's end, where there is no more to bring in, the focus walks to the
		// right instead
		struct Rail
		{
			ui::Spring left;   // where the tile in focus is
			uint64_t list = 0; // the list it was last drawn for, and which of it had the focus
			int index = 0;
			bool more = false; // there is more of it than is seen
		};
		// rest and now: a tile and the gap after it, the row at rest, and as it is this frame
		void Slide(Rail& rail, uint64_t list, int index, int total, float left, float right, float gap, const std::function<float(int)>& rest,
			const std::function<float(int)>& now);
		static uint64_t FocusKey(std::string_view what, uint64_t salt = 0);

		// -- a computer's mouse (pc/src/pointer.cpp) -------------------------------------------------
		// What can be clicked says so as it is drawn, whether it has the focus or not: where it is, and how the
		// focus is put on it. A click does that, then presses Cross, so the mouse does what the pad does and the
		// screens know of no mouse. Nothing of it is in the consoles' apps
#ifdef PLAYTENDEUX_DESKTOP
		static constexpr bool kPointer = true;
#else
		static constexpr bool kPointer = false;
#endif
		struct PointerTarget
		{
			Box box;
			float radius = 0;
			bool focused = false;
			std::function<void()> focus;
			Button press = Button::Cross; // Count: nothing, the focus there is all
			int times = 1;
			bool selects = false;		  // a game: a click puts the focus on it, and one more opens it
			float fraction = -1;		  // a slider's track: where its knob is, which follows the mouse held
		};
		void AddTarget(PointerTarget target);
		template<typename Focus>
		void Target(const Box& box, float radius, bool focused, Focus&& focus, Button press = Button::Cross, int times = 1)
		{
			if constexpr (kPointer)
				AddTarget({box, radius, focused, std::forward<Focus>(focus), press, times});
		}
		// a button of the controller drawn on the screen, in the hints and on a card
		void KeyTarget(const Box& box, Button press)
		{
			if constexpr (kPointer)
				AddTarget({box, box.h / 2, false, {}, press});
		}
		// a game in the open side's list, by its place there
		void GameTarget(const Box& box, float radius, int index, bool focused)
		{
			if constexpr (kPointer)
			{
				PointerTarget target{box, radius, focused, [this, index] {
										 m_onBar = false;
										 m_consoleDock = -1;
										 m_libraryZone = 2;
										 m_libraryIndex = index;
										 if (LibraryGame() >= 0)
											 m_libraryFocusTitle = m_games[LibraryGame()].entry.game.titleId;
									 }};
				target.selects = true;
				AddTarget(std::move(target));
			}
		}
		// the wheel goes along a row of games, where one has the focus, rather than up and down
		void WheelAcross()
		{
#ifdef PLAYTENDEUX_DESKTOP
			m_wheelAcross = true;
#endif
		}
#ifdef PLAYTENDEUX_DESKTOP
		void PointerUpdate(ui::Actions& actions);
		void PointerDraw(Canvas& canvas); // what is under it, lit
		const PointerTarget* PointerOn() const;
		std::vector<PointerTarget> m_targets; // this frame's, the ones drawn last on top
		float m_pointerX = 0, m_pointerY = 0;
		bool m_pointerHere = false, m_wheelAcross = false;
		double m_pointerHeld = -1; // since when the button is down on what Cross is held on
		bool m_pointerSlides = false;
		float m_slideX = 0, m_slideY = 0;
		int m_slideWay = 0;
#endif
		void Panel(Canvas& canvas, const Box& box, float radius);
		// 6.0's liquid glass (widgets.cpp): fill, then light caught across its top, a bright edge above and a
		// shade below, as a lens of glass over what is behind; high contrast: the fill and a plain edge
		void Glass(Canvas& canvas, const Box& box, float radius, uint32_t fill, float shine = 1.0f);
		// what the glass drawn from here shows, blurred: everything drawn so far (layer 0 a screen's, layer 1
		// an overlay's, over the screen and its glass)
		void GlassBackdrop(Canvas& canvas, int layer);
		std::vector<Box> m_panes; // the glass drawn since the last backdrop: glass on it is not glass again
		bool LightGround() const; // dark text on a light ground (the Light theme and its like)
		// maxWidth: the button's widest, its label smaller (then cut) in a language that needs more (0: as wide as the label)
		Box PillButton(Canvas& canvas, float x, float y, const std::string& label, bool primary, bool focused, Icon icon = Icon::Play, bool withIcon = false,
			float height = 72, float maxWidth = 0);
		Box IconButton(Canvas& canvas, float x, float y, Icon icon, bool focused, float size = 72);
		float Chip(Canvas& canvas, float x, float y, const std::string& text, const char* kind = "", float height = 38);
		float ChipWidth(const std::string& text, const char* kind = "");
		float Badge(Canvas& canvas, float x, float y, System side, float height = 34);
		// status: its badge on it, how it runs (a shelf's and a row's covers; not the list's small ones)
		void DrawCover(Canvas& canvas, Game& game, const Box& box, bool focused, float lift, bool status = false);
		void StatusBadge(Canvas& canvas, const Game& game, const Box& drawn, float top);
		void DrawGameName(Canvas& canvas, Game& game, const Box& box);
		// labelScale: the list's one size for its labels (LabelScale); 0: the row fits its own label,
		// a little smaller when it is long
		// bare: no surface or focus ring of its own (Settings' rows, on one sheet with a highlight that glides)
		void DrawRow(Canvas& canvas, const Row& row, const Box& box, bool focused, float labelScale = 0, bool bare = false);
		// The room a row's label has beside its control, and how the control takes the rest (DrawRow)
		struct RowControl
		{
			float fixed = 0;	   // the control's part that is not its value's text
			float valueMost = 0;   // how wide that text may be
			float labelWidth = 0;  // what is left for the label
			float segmentShare = 0; // a segmented control's each segment's widest, when even smaller text does not fit
			ui::TextStyle segment;
		};
		RowControl RowControlOf(const Row& row, float boxWidth, bool focused);
		// One size for every label of a list's rows (#76): the size the label tightest for its room
		// needs, at most the step text takes before an ellipsis, so a longer language's rows are not
		// each a size of their own
		float LabelScale(const std::vector<Row>& rows, float boxWidth);
		// 3D box art: the game's own box, scanned (ps5gameinfo::FindBox), once it is here; null: off, none or not yet
		const ui::Picture* Box3d(Game& game);
		const ui::Picture& Front(Game& game); // what its cover is drawn as: its 3D box, else its box art
		void DrawToggle(Canvas& canvas, float x, float y, bool on, bool focused);
		void HoldRing(Canvas& canvas, const Box& box, float progress);
		float Enter(int part) const; // a screen's part, arriving: 0 to 1, 40 ms apart
		void DrawSheet(Canvas& canvas, const Box& box, float appear);
		void Scrim(Canvas& canvas, float alpha);

		// -- screens ---------------------------------------------------------------------------
		void Show(ScreenId screen);
		void ShowTab(ScreenId tab);
		bool BarUpdate(const ui::Press& press);
		void FocusBar();

		// The Library's layout (Settings > Launcher > Layout): Classic's, Orbit's dial (orbit.cpp), or Console's
		// (console_menus.cpp), each side as its console's own menu, or (one that had none) a shelf of what its games came on
		bool Orbit() const { return m_settings.ui.layout == 1; }
		// the layout question's cards (the first start's): the layouts by their values, then EmulationStation,
		// the other launcher
		static constexpr int kLayoutConsole = 2, kLayoutEsde = 3;
		bool ConsoleMenu() const; // the Console layout, on a side drawn in its console's style (every side has one)
		void ConsoleMenuDraw(Canvas& canvas);
		bool ConsoleMenuUpdate(const ui::Press& press);		 // true: it took the press
		void ConsolePagesDraw(Canvas& canvas, float scroll);	 // the Wii U's pages of tiles and its dock
		void ConsoleChannelsDraw(Canvas& canvas, float scroll); // the Wii's pages of channels and its clock bar
		void ConsoleRowDraw(Canvas& canvas, float scroll);		 // the Switches' and the iQue's row of tiles
		void ConsoleScreensDraw(Canvas& canvas, float scroll);	 // the 3DS's and the DS's two screens
		void ConsoleDiscsDraw(Canvas& canvas, float scroll);	 // the GameCube's discs
		void ConsoleShelfDraw(Canvas& canvas, float scroll);	 // the others': what their games came on, on a shelf
		void ConsoleBody(Canvas& canvas, bool cabinet, int tile, const Box& box); // the VS. System's cabinet, or the Satellaview's building
		void ConsoleArt(Canvas& canvas, int tile, const Box& art, float radius, bool round = false); // a game's picture, in any of them
		uint64_t ConsoleTileKey(int tile) const;	// and its focus's key
		bool ConsoleTilesRead(); // the pictures the tiles a side opens on show are there, or have none (CoversRead)
		std::string ConsoleFocusName() const;	// what has the focus, named: a game, a tool
		void ConsoleNameOver(Canvas& canvas, const std::string& words, const Box& over, float alpha, float size = 32); // in the side's colour
		void ConsoleToolsDraw(Canvas& canvas, bool named); // the dock's buttons, where the menu has them
		void OpenSort(); // the Library's orders, then Surprise me (and its collections, where it has no filter row)
		// the layouts' pictures, on the layout question's cards (orbit.cpp)
		void LayoutClassicPreview(Canvas& canvas, const Box& box);
		void LayoutOrbitPreview(Canvas& canvas, const Box& box);
		void LayoutConsolePreview(Canvas& canvas, const Box& box);
		void LayoutEsdePreview(Canvas& canvas, const Box& box);
		void ReportBegin(const ps5emu::Game& game); // a game starts: noted for its report (app/reports.h)
		void OrbitDraw(Canvas& canvas);
		bool OrbitUpdate(const ui::Press& press); // true: it took the press
		void OrbitHomeOpen(bool home);
		void OrbitRailDraw(Canvas& canvas); // its row of games
		std::vector<Hint> OrbitHints(bool state) const; // with the keys its dial has
		void DrawOrbitBackdrop(Canvas& canvas, float pictureMix);
		void DrawDial(Canvas& canvas); // consoles.cpp: the mark as the menu, turned by L1 and R1
		// a game of any side, as the catalogue has it: made and drawn as its own side's
		struct SideGame
		{
			System side;
			Game game;
		};
		template <typename F>
		void AsSide(System side, F&& what)
		{
			const System open = m_side;
			m_side = side;
			what();
			m_side = open;
		}
		void StartFromAnySide(System side, const Game& game);
		std::string StateShot(const Game& game) const; // the newest picture beside its save states
		void GameMenuFromAnySide(System side, const Game& game);
		// The Timeline (timeline.cpp): a stop of its own in the console lists, after the last console (the
		// Classic carousel's, Orbit's dial), whose card opens it
		void TimelineOpen();
		void TimelineUpdate(const ui::Press& press);
		void TimelineDraw(Canvas& canvas);
		void TimelineStop(bool on);
		void TimelineStopUpdate(const ui::Press& press);
		void TimelineStopDraw(Canvas& canvas);
		void TimelineStopColours(uint32_t dots[3]) const; // its mark's three dots: the consoles' colours it shows
		void TimelineMedia(); // the real discs' and cards' pictures, looked for again as they arrive
		// What a game came on, on the Timeline's shelves and the Console layout's: the real thing's picture (GameTDB's
		// disc or card, LaunchBox's cartridge; empty until it has come), the box it takes of a slot as wide and tall as
		// MediaShapeOf says, and it drawn there (its body under its box art, without a picture); radius: its corner's
		const std::string& RealMedia(System side, const Game& game);
		Box MediaBox(System side, const Box& slot, const std::string& real, const ui::Picture** picture = nullptr);
		Box DrawMedia(Canvas& canvas, System side, Game& game, const Box& slot, const std::string& real, bool words, uint32_t ground, float& radius);
		// A game's manual as Nintendo keeps it online (ps5gameinfo::FindManual), the Timeline's label's and the
		// Game hub's QR code; empty when it has none. And that code drawn on its white card
		std::string ManualOf(System side, const Game& game);
		void DrawManualQr(Canvas& canvas, const std::string& address, const Box& box);
		void TimelineBuild(); // its shelves, from every side's catalogue
		// its ruler in area: the eras, the years, a mark for each console (focusShelf's larger), the player's games
		// by year, and a pointer under pointerYear (-1: none); ground behind the marks (0: none)
		void TimelineRuler(Canvas& canvas, const Box& area, uint32_t ink, uint32_t quiet, uint32_t ground, int focusShelf, float pointerYear, bool active = false);

		// Make it yours: first, a first start's look and feel, else what this
		// version brings that the last did not have
		// The first start's setup (firststart.cpp): a question a screen, then a summary
		enum class StartStep
		{
			Language,
			Easier,	 // larger text, high contrast, less motion
			Layout,
			Buttons,
			Reports,
			Finding, // while the look for games goes on (discover.cpp), once the questions are answered
			Files,	 // copy the keys and BIOS found into place?
			Ready,
		};
		void StartOpen(bool fromSettings);
		// the first start's questions a console that started before them never answered (which layout,
		// whether to send reports to the project), asked once, on its screens; then goes on (at once when
		// there are none)
		bool StartUnasked() const;
		void StartAsk(std::function<void()> then, bool layout = true); // layout: which layout, too; else the reports only
		bool ReportsUnasked() const; // whether to send reports (app/reports.h): never answered, by a build with an intake
		void StartShow();
		void StartReturn(); // the first start opened again, left or done: back where it was opened from
		void StartUpdate(const ui::Press& press);
		void StartDraw(Canvas& canvas);
		std::vector<Hint> StartHints() const;
		std::vector<StartStep> StartSteps() const;
		std::vector<std::string> StartLanguages() const;
		void StartGo(int by);
		void StartChoose();
		void StartFinish();
		Box StartCard(Canvas& canvas, const Box& box, bool focused, bool chosen, std::string_view key);
		void StartHeader(Canvas& canvas, const std::string& question, const std::string& line);
		void StartFooter(Canvas& canvas, const std::string& note);
		void StartLookDone(); // the look ended: on from Finding, to what it found
		void StartToggleEasier(int which); // 0 larger text, 1 high contrast, 2 reduce motion
		void StartEasierDraw(Canvas& canvas);
		void StartFindingDraw(Canvas& canvas);
		void StartFilesDraw(Canvas& canvas);
		void StartReadyDraw(Canvas& canvas);
		int m_startStep = 0;
		int m_startFocus[8] = {};		 // each step's focus, kept going back and forth
		// the look for games, as the questions end: waited for (Finding) while it goes on, then the files it
		// found to copy, asked about once (Files); kept as they were when asked, while the look goes on
		bool m_startWaiting = false;
		std::vector<ps5discover::File> m_startFiles;
		bool m_startForward = true;		 // the step came from the left (back) or the right
		bool m_startFromSettings = false; // opened again, from Settings > Diagnostics or the Setup check: back there when done
		std::function<void()> m_startThen; // StartAsk: its questions only, then this
		bool m_startAskLayout = false, m_startAskReports = false;
		bool m_startFromCheck = false;	  // from the Setup check (Square), which goes back where it was opened from
		// the Settings row a page of its own was opened from (Game files' folder, updates and mods, network shares,
		// Artic Base, the Setup check): back on it, not on the page's first row (Show, SettingsOpen)
		std::string m_settingsLeftPage;
		int m_settingsLeftRow = 0;
		// each Settings page's focused row, by side and page (a game's apart): back on it from the page list
		std::map<std::string, int> m_pageRows;
		// the press being handled is a held button's repeat: it moves within a list, never out of it (FocusBar, the
		// Library's rows of games, filters and Recently played)
		bool m_handlingRepeat = false;
		int m_focusedKind = -1;		 // the focused Settings row's Row::Kind (-1: none), for its hints
		bool m_focusedOpens = false; // and whether it opens a › page
		bool m_focusedChoices = false; // or is held with choices (which account, which backup), Left and Right choosing
		std::vector<Hint> SettingsRowHints(bool game) const;
		ScreenId m_startCheckFrom = ScreenId::Settings;
		float m_startShown = 0;			 // the layout cards, turning to the focused one
		void WelcomeOpen(); // an update's new options, once
		void WelcomeUpdate(const ui::Press& press, const ui::Actions& actions);
		void WelcomeDraw(Canvas& canvas);
		std::vector<Row> WelcomeRows();
		void WelcomeDone();
		// What's new (whatsnew.cpp): once a version, before anything else; then what was next
		enum class NewsThen
		{
			Side,
			Welcome,	 // a first start's setup (firststart.cpp)
			Setup,
			NewOptions, // an update's Make it yours: its new options
		};
		void WhatsNewOpen(NewsThen then);
		void WhatsNewUpdate(const ui::Press& press);
		void WhatsNewDraw(Canvas& canvas);
		void WhatsNewDone();
		// the theme Settings names (ui.theme), made the kit's; the themes the list offers
		void ApplyTheme();
		std::vector<ui::Theme> m_themes;
		void DrawEden(Canvas& canvas, float alpha);	   // the Eden theme's motif (ProsperoEden 1.001's light), under the scrims
		void DrawMotes(Canvas& canvas, float alpha);   // and its motes of light rising, over them
		bool m_splashHidden = false; // the PS5's splash let go of, once the launcher has drawn

		void SetupOpen(bool first);
		void SetupUpdate(const ui::Press& press);
		void SetupDraw(Canvas& canvas);
		bool SetupNeeded() const; // a check that fails at start: the Setup check comes first
		void FinishStart();		  // the first Setup check done: the side's Library
		void DrawBrandBackdrop(Canvas& canvas, float seam); // both sides' colours meeting at the seam

		void LibraryUpdate(const ui::Press& press);
		void LibraryDraw(Canvas& canvas);
		void DrawFoot(Canvas& canvas, bool list);
		void LibraryRecent(Canvas& canvas);
		void LibraryCard(Canvas& canvas, Game& game, const Box& card); // the game in focus, beside its cover in Recently played
		void LibraryRefresh(); // the filter, the sort and Recently played again
		void SurpriseMe();	   // Sort's last choice: the focus on a game of the list, by chance
		int LibraryGame() const;
		Box CoverBox(Game& game, float x, float bottom, float height, float maxWidth); // the whole box art at its own shape
		int LibraryFilters() const; // All, Recently added, Favourites, and Graphic packs on (Wii U), then Hidden
		int HiddenFilter() const;	// Hidden's place among them, -1 while the side hides no game
		int LibraryFilter() const;	// the one in use: All while Settings > Launcher has the filters off
		int LibraryTop() const;		// the first zone: Recently played, else the filters, else the list
		int ArticTiles() const { return Is3ds() ? 1 : 0; } // the 3DS side's shelf starts with Artic Base
		// what the Library shows in place of its shelf: a notice, Cemu starting, the scan, no games
		// (6.1, 6.2), its buttons in m_stateButtons; false when the shelf shows
		bool LibraryState(std::string& kicker, std::string& title, std::string& text, std::vector<std::string>& buttons) const;
		void LibraryStateUpdate(const ui::Press& press);
		void LibraryStateDraw(Canvas& canvas);

		void HubOpen(int game, ScreenId from);
		void HubUpdate(const ui::Press& press);
		void HubDraw(Canvas& canvas);

		void SettingsOpen(const std::string& page, bool onRows = false, int row = 0);
		void SettingsUpdate(const ui::Press& press, const ui::Actions& actions);
		void SettingsDraw(Canvas& canvas);
		// Settings across (settings_across.cpp), unless Settings > Launcher > Classic Settings is on: the pages
		// side by side, the open page's rows in a column crossing them, a row's values in a list beside it
		void AcrossUpdate(const ui::Press& press, const ui::Actions& actions);
		void AcrossDraw(Canvas& canvas);
		std::vector<Hint> AcrossHints(const std::string& tabs, const std::string& other) const;
		void AcrossStep(const Row& row, int step, bool repeat); // a step in a row's list of values
		void AcrossList(Canvas& canvas, const Row& row, const Box& panel);
		Box SettingsDialog() const { return {200, 136, 1520, 820}; } // over the Library, on every side and theme (6.5)
		std::vector<SettingsPage> SettingsPages() const; // the side's then Playtendeux's (or the game's, in game settings)
		std::vector<SettingsPage> SidePages() const;	 // the side's own: its emulator's, its files, its accounts, its box art
		std::vector<SettingsPage> GamePages() const;	 // a game's: what it can have its own of
		// a libretro side whose games its core in the app plays (not its second emulator, a program of its own)
		bool OnCore() const { return IsRetro() && !IsPorpoise() && ps5libretro::Plays(SideIndex()) && m_settings.retro[ps5retro::Slot(SideIndex())].retroBackend == 0; }
		std::vector<Row> SettingRows(const std::string& page);
		std::vector<Row> SideRows(const std::string& page, const ps5settings::Launcher& settings);
		void ChangeOwn(const Row& row, int step, bool cross); // a row of the system's own (platform::OwnSettings)
		// a page's rows as shown: a › page's behind its row, or that › page's own while it is open
		std::vector<Row> SubPageRows(const std::vector<Row>& rows) const;
		// Settings > Emulator, a core's options about the console itself; pictureAndSound: its picture and sound
		// options instead, a › row each, for the side's Picture and sound page (settings.cpp)
		std::vector<Row> CoreOptionRows(const ps5settings::Launcher& settings, bool pictureAndSound = false);
		// what Settings > Emulator's options are set to: a core's, or the side's emulator's (emulator_options.h)
		const std::map<std::string, std::string>& OptionValues(const ps5settings::Launcher& settings) const;
		std::map<std::string, std::string>& OptionValues(ps5settings::Launcher& settings) const;
		// the options on Settings > Emulator here: a core's, its emulator's, or those a game can have of its own
		std::vector<ps5libretro::CoreOption> OptionsHere() const;
		void TypeOption(const std::string& key); // one typed in (ps5libretro::CoreOption::typed)
		std::string OptionsTitle() const; // the core's name, or the emulator's
		void OpenSubPage(const Row& row);
		void CloseSubPage();
		std::string PanelText(const std::string& page);
		std::string PlayTimeText(); // Settings > Play time
		void ChangeSetting(const Row& row, int step, bool cross);
		// a row's value changed: in the settings given (the side's, or a game's view of them)
		bool ApplyRow(ps5settings::Launcher& settings, const Row& row, int step, bool cross);
		void SetRowIndex(ps5settings::Launcher& settings, const std::string& id, int index);
		void ChooseIndex(const Row& row, int index); // a dropdown's choice
		void ChangeCemu(const Row& row, int step, bool cross); // a Wii U row of Cemu's own ("cemu:", ps5emu::CemuSettings)
		void SetCemu(const std::string& id, int value);
		void DrawRemoteScreen(Canvas& canvas, const Box& card); // the remote touch screen's card
		void DrawSupport(Canvas& canvas, const Box& card);		 // About's: the developer's PayPal.me, as a QR code
		void SettingsChanged(const std::string& id); // the side's settings changed: saved, and what they change at once
		void KeepGameSetting(const std::string& setting, const ps5settings::Launcher& view);
		// game settings (6.5): the same pages, scoped to one game
		void GameSettingsOpen(int game);
		ps5eden::extras::Context SwitchExtrasContext() const;
		std::vector<Row> SwitchExtrasRows(const std::string& page);
		bool ChangeSwitchExtra(const Row& row, int step, bool cross);
		ps5eden::extras::View m_switchExtras;
		std::string m_switchExtrasKey;
		// the GameCube and Wii sides' settings, Porpoise's own, in its files (porpoise_rows.cpp)
		bool IsPorpoise() const { return IsRetro() && ps5porpoise::Plays(SideIndex(), m_settings.retro[ps5retro::Slot(SideIndex())].retroBackend); }
		std::vector<Row> PorpoiseRows(const std::string& page);
		bool ChangePorpoise(const Row& row, int step, bool cross);
		bool SetPorpoise(const std::string& id, int value); // where the row's value lives: every game's, or the game's
		void ResetAllPorpoise();			// every game's settings back to Porpoise's own
		bool ResetPorpoise(const Row& row);					// the game's own value gone: every game's again
		void ForgetPorpoiseGame();							// every value of the game's own gone
		void ReadPorpoise();
		struct PorpoiseFiles
		{
			bool read = false;
			std::string game, gameFile; // the game's settings are open for, and its own file
			std::map<std::string, std::string> side, own;
		};
		PorpoiseFiles m_porpoise;
		// the GameCube's cards or the Wii's saves, a game at a time (Memory cards and saves)
		std::vector<Row> PorpoiseSavesRows();
		// a game's own: saved setups, cheats and patches, Auto Boost
		std::vector<Row> PorpoiseSetupRows();
		std::vector<Row> PorpoiseCheatRows();
		std::vector<Row> PorpoiseBoostRows();
		void ChangePorpoiseGame(const Row& row, bool cross);
		void ReadPorpoiseGame();
		struct PorpoiseGame
		{
			std::string file, id;
			std::vector<ps5porpoise::Cheat> cheats;
			std::vector<ps5porpoise::Fix> fixes;
			ps5porpoise::Pick pick;
			bool hasPick = false, ownDolphinFile = false;
		};
		PorpoiseGame m_porpoiseGame;
		std::vector<Row> PorpoiseOnlineRows(const ps5settings::Launcher& settings);
		// cheats (cheat_rows.cpp, app/cheats.h): Settings > Online's Fetch cheats automatically, every game's
		// looked for; a game's Cheats page (libretro sides, 3DS, DS), and its Get cheats on the Switch's and Porpoise's
		Row CheatsAutoRow(const ps5settings::Launcher& settings);
		void FetchCheats();
		Row CheatsGetRow();
		std::vector<Row> CheatRows();
		void ChangeCheats(const Row& row, int step, bool cross);
		void CheatsRefresh(); // what a download changed read again
		uint32_t m_cheatArrivals = 0;
		std::string PorpoiseCover(const ps5emu::Game& game) const;
		void CoverFirst(const ps5emu::Game& game); // the chosen game's cover asked for before any other (ps5boxart::FetchFirst)
		void ChoosePorpoiseSave(const Row& row);
		void ImportPorpoiseSaves();
		std::vector<ps5titlesaves::Container> m_porpoiseSaves;
		bool m_porpoiseSavesRead = false, m_porpoiseSavesWii = false;
		std::vector<ui::TextureId> m_porpoiseSaveTextures; // freed with the reading they came from
		void CopyPorpoiseCard(const Row& row);
		void PorpoiseCardAction(const std::string& id);
		// a button set of Porpoise's on the Buttons page (MappingDraw): its key, empty for the app's own
		std::string m_porpoiseButtons;
		std::vector<ps5emu::ButtonMapping> PorpoiseMappings();
		int PorpoiseLayout();
		std::vector<std::string> PorpoiseLayoutNames() const;
		bool PorpoiseLayoutIsOwn();
		void SetPorpoiseLayout(int layout);
		std::vector<Row> PorpoisePlayerRows();
		void PorpoisePlayerUpdate(const ui::Press& press, const ui::Actions& actions);
		void PorpoisePadTestDraw(Canvas& canvas);
		bool m_porpoisePadTest = false; // the Player screen shows the controller's live test
		void PorpoisePlayerDraw(Canvas& canvas);
		const std::map<std::string, std::string>& PorpoiseButtonValues(const std::string& key);
		std::string PorpoiseButtonFile() const;
		bool PorpoiseRowIsControl(int index);
		int PorpoiseExtraRow(int index);
		void ClearPorpoiseButtons();
		void ChoosePorpoiseButton(int index);
		bool SetPorpoiseButton(int control, int input);
		struct SwitchImport { std::string folder, label; uint64_t accountSaveId = 0; };
		std::vector<SwitchImport> m_switchImports;
		void GameSettingsClose();
		bool InGameSettings() const { return m_gameTitle != 0; }
		void ResetGameSetting(const Row& row);
		void HoldDone(const std::string& id);
		std::string PacksStatus() const;
		static std::string AppUpdateStatus();
		void PollPacks();
		// Wii U mods from the USB drives (app/mods.h): titleId and name, the game they were added from
		void AddMods(uint64_t titleId, const std::string& name);
		std::string ModsStatus() const;
		void PollMods();
		// a game's home screen tile (app/forwarders.h)
		void AddTile(Game& game);
		void RemoveTile(Game& game);
		void PollTiles();
		// a home screen tile's game, started once its side has it (Status::autoLaunch)
		void PollAutoLaunch();
		Game* AutoLaunchGame(); // the tile's game in this side's list

		void PacksOpen(int game, ScreenId from);
		void PacksUpdate(const ui::Press& press);
		void PacksDraw(Canvas& canvas);
		void RefreshPacks();
		void SettlePackItem(int direction);
		const ps5emu::GraphicPackInfo* SelectedPack() const;
		void PlayerOpen(int player);
		void PlayerUpdate(const ui::Press& press, const ui::Actions& actions);
		void PlayerDraw(Canvas& canvas);
		void MappingOpen();
		void MappingUpdate(const ui::Press& press);
		void MappingDraw(Canvas& canvas);
		void DrawController(Canvas& canvas, const platform::ControllerPicture& controller, const Box& box);
		void PollCapture();
		std::vector<ps5emu::ButtonMapping> Mappings() const;
		void SetHandheldMapping(int index, ps5emu::PadInput input);
		void FilesOpen(int mode);
		bool BrowseTo(const std::string& folder);
		// the folder browser's tabs (6.6): the PS5's own storage ("/data"), then each drive plugged in
		std::vector<std::string> BrowseTabs() const;
		int BrowseTab() const; // the one the folder shown is on
		std::map<std::string, std::string> m_tabFolders; // each tab's folder, kept as L1 and R1 go between them
		void FilesUpdate(const ui::Press& press);
		void FilesDraw(Canvas& canvas);
		void PollInstall();
		bool IsFileEntry(int index) const;
		const ps5emu::InstallCandidate& Inspect(const std::string& folder);
		// Updates and DLC (installs.cpp, 6.12): what the drives have to install, by game; game: a base
		// title ID for that game's alone, 0 for every game's
		void UpdatesOpen(uint64_t game, ScreenId from);
		void UpdatesUpdate(const ui::Press& press);
		void UpdatesDraw(Canvas& canvas);
		void PollUpdates();
		void UpdatesSort();
		void UpdatesInstallNext();
		std::vector<Hint> UpdatesHints() const;
		// Network shares (shares.cpp, 6.14): the list, and the sheet that adds or changes one
		void SharesOpen(ScreenId from);
		void SharesEdit(int index); // -1: a new one
		void SharesScan();			// the computers on the network that share files
		void SharesFind();			// the computer's shared folders
		void SharesPoll();
		void SharesSave();
		void SharesRemove();
		std::vector<Row> ShareRows();
		void SharesUpdate(const ui::Press& press, const ui::Actions& actions);
		void SharesDraw(Canvas& canvas);
		std::vector<Hint> SharesHints() const;
		struct Shares
		{
			std::vector<ps5netfs::Share> list;
			std::vector<std::string> status; // each share's last test, in words
			int selected = 0;				 // in list, and Add a share after it
			float scroll = 0;				 // the list's, when it is longer than the page
			ScreenId from = ScreenId::Settings;
			bool editing = false;			 // the sheet is open
			int index = -1;					 // the share it changes; -1 a new one
			ps5netfs::Share share;			 // as the sheet has it
			int row = 0;
			std::vector<ps5netfs::Found> found; // the computers that share files
			int foundIndex = 0;
			std::vector<std::string> names; // the computer's shared folders
			int nameIndex = 0;
			std::shared_ptr<ShareJob> scan, find, test;
			bool saving = false; // Save: the test first, then kept
			std::string message;
			bool messageGood = false;
		} m_shares;
		void ArticOpen();
		void ArticUpdate(const ui::Press& press, const ui::Actions& actions);
		void ArticDraw(Canvas& canvas);
		std::string ArticAddress() const;
		void DrawPageHeader(Canvas& canvas, const std::string& kicker, const std::string& title, const std::string& copy);
		void DrawList(Canvas& canvas, const Box& box, int count, int selected, float& scroll, float rowHeight,
			const std::function<void(int, const Box&, bool)>& row);

		// -- overlays ---------------------------------------------------------------------------
		void OpenPicker(const std::string& kicker, const std::string& title, std::vector<std::string> options, int active,
			std::function<void(int)> choose);
		void OpenHelp(const std::string& title, const std::string& text);
		void OpenGameMenu(int game);
		// a game's collections from its menu (game >= 0), or one to browse (Orbit's Square)
		void OpenCollections(int game = -1);
		std::vector<std::string> LibraryCollections() const;
		void ShowCollection(const std::string& name); // empty: every game again
		std::array<std::string, kSides> m_libraryCollection{}; // browsed, per side, for this session
		void OpenKeyboard();
		void OpenNameKeyboard(const std::string& title, const std::string& text, size_t limit, std::function<void(const std::string&)> done);
		// text as it is typed: no capitals put in, with capitals and symbols on R1 and L1; secret shows dots
		void OpenTextKeyboard(const std::string& title, const std::string& text, size_t limit, bool secret,
			std::function<void(const std::string&)> done);
		bool OverlayUpdate(const ui::Press& press);

		// -- state ----------------------------------------------------------------------------
		ps5settings::Launcher& m_settings;
		ps5launcher::Status& m_status;
		std::function<void(System)> m_prepare;
		std::optional<System> m_prepared;
		System m_side = System::WiiU;
		std::vector<System> m_scansLeft; // the sides left while they were looked through: each list taken as its look ends
		bool m_prepareWaits = false;	 // the open side's look waits for the other Switch's, its program's (PollGames)

		ui::Gfx m_gfx;
		ui::Fonts m_fonts;
		uint32_t m_atlasHeight = 0; // as Gfx has it
		std::unique_ptr<ui::Images> m_images;
		ui::Input m_input;
		ui::Feedback m_feedback;
		ui::DrawList m_list;
		double m_start = 0, m_now = 0, m_lastFrame = 0;
		double m_lastInput = -1; // the last press or held button, for the screensaver's dimming (-1: none yet)
		float m_dt = 0;
		uint64_t m_frames = 0;
		bool m_failed = false;	 // the device was lost
		bool m_videoOut = false; // VideoOut was taken (a failure from here needs a fresh process)

		std::vector<Game> m_games;
		int m_compatGeneration = -1; // the compatibility feed the games' reports are from (ps5compat::Generation)
		bool m_compatShown = true;	 // and whether they were found at all (Settings > Launcher > How games run)
		bool m_scanning = false;
		bool m_namesLook = false; // the menus' language changed: the games' names in it, once nothing is looked through (PollGames)
		bool m_listed = false; // the side's scan has finished: m_games is all it found
		uint32_t m_boxArrivals = 0;
		uint32_t m_switchCoverArrivals = 0; // ps5eden::CoverArrivals, last looked at
		bool m_iconLookedThisFrame = false;

		ScreenId m_screen = ScreenId::Library;
		ScreenId m_tab = ScreenId::Library;
		bool m_onBar = false;
		int m_barFocus = kSides; // the sides (0 to kSides - 1), then the Library and Settings tabs, and the Timeline's stop
		static constexpr int kTimelineBar = kSides + 2; // m_barFocus on the carousel's Timeline, after the last side
		bool m_timelineStop = false; // the console lists' Timeline is in focus, not a side (the side stays loaded under it)
		float m_barSlide = -1;	 // the side switch: how many of its sides have gone by (-1: not drawn yet)
		double m_screenAt = -10;  // when the screen was entered (its parts arrive)
		bool m_done = false;	  // a game is chosen and the launch shown
		std::optional<ps5launcher::Choice> m_choice;

		// the focus ring, gliding (x, y, w, h, radius) and what it was asked to be this frame
		ui::Spring m_ring[5];
		bool m_ringShown = false, m_ringAsked = false, m_ringOwn = false;
		Box m_ringBox;
		float m_ringRadius = 0;
		uint32_t m_ringGlow = 0;
		uint32_t m_ringAccent = 0;	// the lens's colour: the side's that what has the focus is of
		float m_ringAlpha = 0;
		float m_ringShows = 1; // as much as what has the focus does, while that fades
		ui::Tween m_foot;	   // the Library list's fade at the page's foot (DrawFoot), and the frame it was drawn last
		uint64_t m_footFrame = 0;
		float m_ringPulse = 0; // the focus lens's settle as it lands somewhere new (widgets.cpp)
		// frames since a direction or a button was pressed: the focus moving then is a step the lens glides
		// to; moving any other time it is the page under it moving (a scroll, a screen arriving), carried
		int m_sincePress = 1000;
		bool m_pressRepeat = false; // and that press a held button's repeat
		ui::Spring m_ringPress;		// the lens pressed in by Cross, springing back (widgets.cpp)
		struct FocusLook
		{
			ui::Spring mix;
			uint64_t frame = 0;
		};
		std::unordered_map<uint64_t, FocusLook> m_focusLooks; // FocusMix's
		uint64_t m_arrivalKey = 0;	// Arrival's: what the words are about, since when, and how much of them was there
		double m_arrivalAt = 0;
		float m_arrivalFrom = 0;

		// the backdrop: the focused game's colours and picture, changed once the focus rests
		uint32_t m_ambient[2] = {};
		uint32_t m_ambientFrom[2] = {}, m_ambientTo[2] = {};
		ui::Tween m_ambientMix;
		std::string m_backdrop, m_backdropOld;
		ui::Tween m_backdropMix;
		std::string m_backdropWanted;
		uint32_t m_wantedAmbient[2] = {};
		double m_wantedAt = 0;
		struct Bubble
		{
			float x, y, radius, speed, drift, alpha;
		};
		std::vector<Bubble> m_bubbles;
		float m_wavePhase[3] = {}; // the 3DS's three waves
		// switching sides: the backdrop, its motif and the side's colour glide from the side being left's
		ui::Tween m_sideMix;
		std::optional<System> m_sideLeft; // none at the first side opened: the backdrop comes up from the dark
		System m_openSide = System::WiiU; // the side m_sideMix is for (m_side is another's for a moment in AsSide)
		uint32_t m_accentFrom = 0;
		// and the content leaves and arrives (TurnTo)
		ui::Tween m_shown{1, 1};
		float m_shownFrom = 0; // where it slides to and from, in layout units
		double m_arriveBy = -1; // it waits for the console's first look to end, until then at the latest (-1: it does not)
		std::optional<int> m_turnTo;
		int m_turnStep = 1;

		// what the backdrop is asked to show (the focused game's picture and colours)
		void WantBackdrop(Game* game);

		// a screen drawn behind another (the Library under Settings' dialog): it asks for no focus and
		// does not arrive again
		bool m_behind = false;
		// the canvas being drawn (Draw), so the focus ring goes where the focused box is drawn, offsets
		// (a page scrolled, a screen sliding in) included
		Canvas* m_drawing = nullptr;

		// the Library's state card (no games, a notice): its buttons, and the one in focus
		std::vector<Box> m_stateButtons;
		int m_stateButton = 0;

		// Library
		std::vector<int> m_shelf; // indices in m_games, filtered and sorted
		int m_libraryIndex = 0;	  // in m_shelf (and the Artic tile first on the 3DS side)
		int m_libraryZone = 0;	  // 0 Recently played, 1 the filters, 2 the list
		std::vector<int> m_recent; // Recently played: indices in m_games, the last played first
		int m_recentIndex = 0;
		ui::Spring m_libraryScroll;
		Rail m_recentRail; // Recently played's row
		std::string m_search;
		uint64_t m_libraryFocusTitle = 0;

		// each side keeps its focus across a switch (5.3): its Library game, by title
		uint64_t m_sideFocus[kSides] = {};

		// the hub
		int m_hubGame = -1;
		std::string m_wordmark; // the logo's name: Play, a white shape to tint (port/ui/wordmark.png)
		std::string m_wordmarkColour; // and tendeux in its own colours, drawn beside it (wordmark-colour.png)
		std::string m_consoleIcons; // the consoles' icons' folder (port/ui/consoles)
		int m_esdeState = 0; // ES-DE's download's state last frame (app/esde_get.h), to say how it ended
		// Orbit
		bool m_orbitHome = false;	   // on the dial's middle: the games played last, on every side
		float m_dialTurn = -1;		   // the dial's turn, in sides (-1: not drawn yet)
		uint32_t m_dialLight = 0;	   // the colour of the light on it, gliding to the open side's
		Rail m_orbitRail;			   // the row of games
		ui::Spring m_orbitPlace;	   // and how far along the whole of it the focus is, 0 to 1
		std::vector<SideGame> m_homeGames;
		int m_homeIndex = 0;
		// the Console layout's menu: the dock's button in focus (-1: a game's tile has it), how far it is
		// scrolled (the Wii U's page, the Switch's first tile in view), gliding to the focused tile, and the side
		// it was drawn for last (a side opened is shown where it was at once)
		int m_consoleDock = -1;
		ui::Spring m_consoleScroll;
		int m_consoleSide = -1;
		uint64_t m_consoleFrame = 0; // the frame it was drawn last
		// the Timeline: a shelf for each side shown, by the year its console came out
		struct TimelineShelf
		{
			System side = System::WiiU;
			int year = 0;
			const char* brief = "";
			int media = 0;
			std::vector<Game> games;
			std::vector<std::string> mediaArt; // each game's real disc, card (GameTDB's) or cartridge (LaunchBox's), when it has come
			std::vector<std::string> carts;	   // a libretro side's: each game's cartridge's picture at LaunchBox (empty: none)
			float x = 0, w = 0;
			float mediaW = 0, mediaH = 0; // its media's size on the shelf: its true shape, the sizes kept apart a little less
		};
		std::vector<TimelineShelf> m_shelves;
		int m_shelfAt = 0, m_shelfGame = 0;
		ui::Spring m_shelfScroll;
		ui::Spring m_rulerAt;		   // the ruler's pointer, gliding to the year of the game in focus
		ui::Spring m_lampAt;		   // the lamp over the shelf, gliding to the piece in focus
		uint32_t m_mediaArrivals = 0; // ps5boxart::MediaArrivals, last looked at
		// a game's real thing (RealMedia), by its file: its name where its picture is, the picture once here, the arrivals
		// it was looked for at (0: not yet), and whether it has been asked for
		struct GameMedia
		{
			std::string name, path;
			uint32_t looked = 0;
			bool asked = false;
		};
		std::unordered_map<std::string, GameMedia> m_gameMedia;
		uint64_t m_timelineKey = 0;   // what the shelves were made from (TimelineBuild): made again when it changes
		double m_insertAt = 0;		   // when Cross put the game in the slot (0: not yet)
		int m_timelineZone = 1;		   // where its focus is: the ruler (0), the shelf (1), what is under it (2)
		int m_timelineItem = 0;		   // under the shelf: the game's label (0), its manual's code (1), its console's placard (2)
		int m_timelineCard = -1;	   // which of those is open large (-1: none), and since when
		double m_timelineCardAt = 0;
		ScreenId m_hubFrom = ScreenId::Library;
		int m_hubAction = 0;
		bool m_hubAbout = false;
		ui::Spring m_hubScroll;
		float m_hubAboutHeight = 0;

		// Settings
		std::string m_page = "graphics";
		bool m_onRows = false;
		int m_settingRow = 0;
		// a › page open over the page's rows (empty: none): its row on the page, where Circle goes back
		// to, and that row's label and line, its title
		std::string m_subPage;
		struct SubParent { std::string page, title, line; int from; };
		std::vector<SubParent> m_subParents; // the › pages a › page was opened from
		int m_subFrom = 0;
		std::string m_subTitle, m_subLine;
		ui::Spring m_railScroll;
		static const char* RetroThumbnails(int side); // a libretro side's folder in libretro's thumbnails (shell.cpp)
		std::string RetroCover(const ps5emu::Game& game);
		// the rows' sheet: as tall as it was last drawn, and as it was under the console before (0: no change),
		// which its height glides from as the console changes
		float m_sheetDrawn = 0, m_sheetLeft = 0;
		ui::Spring m_railBlob, m_rowBlob; // Settings' liquid highlights: the page open, the row focused
		ui::Spring m_rowsScroll; // Settings' rows, gliding to keep the focus in sight
		std::string m_rowsScrollPage; // the page they were on: a new one starts at its top
		// Settings across: the pages gliding along, the column gliding to its focus and sliding in with a new
		// page, a list of values gliding to its own; whether a row's values are open beside it; the side, page
		// (and › page) the column shows, how deep, and from which page
		ui::Spring m_acrossPage, m_acrossRow, m_acrossDepth, m_acrossList;
		bool m_acrossOpen = false;
		std::string m_acrossShown;
		int m_acrossLevel = 0, m_acrossPageWas = 0;
		std::string m_acrossCross; // the focused row's Cross, in a word, for the hints
		bool m_acrossHold = false; // and whether it is held
		std::string m_diagnosticsDone[3]; // Diagnostics' rows: the logs, Cemu's caches, Azahar's
		std::string m_unpackedDone;	 // Diagnostics: what clearing the unpacked games did
		uint64_t m_unpackedBytes = 0; // their size, looked at now and then
		double m_unpackedAt = -100;
		bool m_packsReloaded = false;
		uint32_t m_modsFinished = 0;  // the mods' runs answered (ps5mods::Status::finished)
		double m_modsToastAt = 0;	  // when a copy's progress was last said
		uint32_t m_tilesFinished = 0; // the tiles' requests answered (ps5forwarders::Status::finished)
		bool m_holdFired = false;
		std::string m_message; // a row's outcome
		std::map<std::string, int> m_holdChoice; // a held row with choices (Left and Right): the one chosen
		std::vector<ps5saves::Backup> m_backups;  // Accounts and saves: those on the drives, looked for now and then
		double m_backupsAt = -100;
		std::string m_savesMessage;			   // what the last backup or restore came to
		int m_savesFinished = 0;			   // the saves' runs seen ending (ps5saves::Status::finished)
		void UseOwnAccount();				   // One account for each PS5 user: the user who started the app's
		float m_holdProgress = 0; // a Hold row's, 0 to 1
		bool m_rescan[kSides] = {}; // a side's folder changed while another side was open
		// game settings: the game's title ID (0: the side's settings), its name, what the side's
		// settings look like with its own over them, and where Circle goes back to
		uint64_t m_gameTitle = 0;
		std::string m_gameName;
		std::map<std::string, std::string> m_playedNames; // Settings > Play time: a game's name as shown, by the language and its file
		ps5settings::Launcher m_gameView;
		ScreenId m_gameFrom = ScreenId::Library;
		std::string m_sidePage = "graphics"; // the side's page, kept while game settings are open
		// a game's saves (6.15), its game settings' Saves page: the game, its saves and the backups that
		// hold some of them, looked for now and then
		ps5saves::GameRef m_gameRef;
		std::vector<ps5saves::GameSave> m_gameSaves;
		std::vector<ps5saves::Backup> m_gameBackups;
		double m_gameSavesAt = -100;
		std::vector<Row> GameSaveRows();
		std::string SaveLabel(const ps5saves::GameSave& save) const;

		// pages
		ScreenId m_pageFrom = ScreenId::Settings; // where Files and Artic Base go back to
		ScreenId m_packsFrom = ScreenId::Library;
		System m_mappingSide = System::N3ds; // a handheld side's buttons
		void ClosePage(ScreenId to);
		void ApplyCemuOptions();
		int m_packsGame = 0;
		std::vector<ps5emu::GraphicPackInfo> m_packs;
		struct PackItem
		{
			int pack = -1;
			std::string heading;
		};
		std::vector<PackItem> m_packItems;
		int m_packItem = 0;
		bool m_presetsFocus = false;
		int m_presetSelected = 0;
		ui::Spring m_listScroll, m_listScroll2;
		int m_player = 0, m_playerRow = 0;
		int m_mapSelected = 0;
		struct Capture
		{
			bool active = false, released = false;
			double until = 0;
		} m_capture;
		std::string m_mapMessage;
		int m_filesMode = 0; // 0 a games folder, 1 Cemu's install, 2 a CIA
		System m_filesSide = System::WiiU;
		std::string m_browseFolder;
		std::vector<std::string> m_browseEntries;
		int m_browseFiles = 0, m_browseSelected = 0;
		std::string m_filesMessage, m_installFolder, m_installProgress;
		float m_installFraction = -1;
		std::map<std::string, ps5emu::InstallCandidate> m_inspected;
		// the CIA file chosen to install, as the 3DS side's library reads it: once, not at each frame (a
		// compressed one is decompressed for it)
		struct ChosenCia
		{
			std::string path, name;
			uint64_t titleId = 0;
			uint16_t version = 0;
		} m_chosenCia;
		bool m_installing = false;
		struct Updates
		{
			uint64_t only = 0; // a game's base title ID: its own alone
			ScreenId from = ScreenId::Settings;
			std::vector<ps5emu::Installable> found;
			std::vector<int> rows; // found's, by game
			int selected = 0;
			float scroll = 0;
			bool looking = false;
			std::string where;			   // the folder being looked in
			std::vector<std::string> queue; // folders to install, the first installing
			int queued = 0, finished = 0;  // the run: how many asked for, how many done
			uint64_t runBytes = 0, runDone = 0; // the run's bytes, and those of the installs done
			bool installing = false, stopping = false;
			uint64_t lastCopied = 0;
			double lastAt = 0;
			float speed = 0; // bytes a second, over the last few seconds
			std::string message;
		} m_updates;
		int m_articRow = 0, m_articOctet = 3;
		bool m_articEditing = false;
		std::array<int, 4> m_articOctets{192, 168, 1, 2};

		// Make it yours
		int m_welcomeRow = 0;
		float m_welcomeScroll = 0;
		NewsThen m_newsThen = NewsThen::Side; // what follows What's new

		// Finding games and files (discover.cpp, app/discovery.h)
		static std::string DropFolder(); // /data/playtendeux: a player's games, BIOS and keys put anywhere in it are found
		std::vector<ps5discover::Root> DiscoverRoots() const;
		ps5discover::Targets DiscoverTargets() const;
		void DiscoverStart(); // a look, in the background (none while one goes on)
		void DiscoverPoll();  // each frame: a look or a copy finished, a drive plugged in
		void DiscoverApply(const ps5discover::Found& found);
		void DiscoverCopy(); // what was found to copy, into place
		std::string DiscoverStatus() const; // "Looking in USB drive 1…"
		std::string FileWords(const ps5discover::File& file) const; // "Switch keys", "GBA BIOS (gba_bios.bin)"
		std::string FilesSummary(const std::vector<ps5discover::File>& files) const;
		std::string FoundWhere(System side) const; // where most of the side's games were found
		int FoundGames(System side) const;		   // and how many, everywhere
		void FoundFolderRow(Row& row) const;	   // Settings > Game files' folder row, with where its games were found
		bool AnyGames() const;					   // a console shown has games (Orbit's Home: else where they can go)
		void ForgetPlace(const std::string& side, const std::string& folder); // Settings > Finding games: stop using a found place
		// Settings > Finding games > Where games were found: its rows as a grid of cards, all of them in sight
		static int FoundGridColumns(int count) { return count > 21 ? 4 : 3; }
		void FoundPlacesDraw(Canvas& canvas, const std::vector<Row>& rows, const Box& area);
		struct Discovery
		{
			bool ran = false;	   // a look finished this session
			bool wanted = false;   // a later start's look, once the side's games are listed
			bool announce = false; // what it finds said in toasts (a later start's, a drive plugged in)
			bool copying = false;
			ps5discover::Found found; // the last look's
			std::vector<std::string> drives; // the drives at the last look at them
			double drivesAt = 0;
		} m_discovery;

		// Setup check
		bool m_setupFirst = false; // as the app starts, before a side opens
		int m_setupRow = 0;
		ui::Spring m_setupScroll; // the Setup check's list, gliding with the focus
		ScreenId m_setupFrom = ScreenId::Settings; // where Circle goes back to, when not at the start
		struct Check
		{
			std::string id, title, detail, action; // action: what Cross does (empty: nothing)
			int state; // 0 ready, 1 needs a look, 2 optional
			std::string about, aboutTitle;		  // the panel beside the list: what it means, what to do
			std::vector<std::string> chips;		  // what goes there (a games folder's formats)
			std::string guide, guideTitle;		  // the guide's page for it, as the QR code, and what it is
			int games = -1;						  // a console's games check: how many were found
		};
		std::vector<Check> m_checks;
		// the Setup check's list as it shows (6.0): what needs you, then Optional and Ready, each folded into one
		// row until opened; check: m_checks' index, -1 for a group's own row
		struct SetupItem
		{
			int check;
			int group; // 0 needs you, 1 optional, 2 ready
		};
		static int CheckGroup(const Check& check) { return check.state == 1 ? 0 : check.state == 2 ? 1 : 2; }
		std::vector<SetupItem> SetupItems() const;
		const Check* SetupFocused() const; // null on a group's own row
		bool m_setupOpen[3] = {true, false, false};
		std::vector<const Check*> StartNeeds() const; // the setup's summary: what stands in the way of playing
		void RunChecks();
		std::unordered_map<std::string, ui::QrCode> m_qrCodes; // made once each

		// overlays
		struct Picker
		{
			bool open = false;
			std::string kicker, title;
			std::vector<std::string> options;
			int active = -1, selected = 0;
			std::function<void(int)> choose;
			ui::Spring scroll;
			double at = 0;
		} m_picker;
		struct HelpSheet
		{
			bool open = false;
			std::string title, text;
			double at = 0;
		} m_help;
		struct GameMenu
		{
			bool open = false;
			int game = -1;
			int selected = 0;
			std::vector<std::pair<std::string, std::string>> items; // id, label
			double at = 0;
		} m_menu;
		struct Keyboard
		{
			bool open = false;
			int row = 1, column = 0;
			double at = 0;
			// naming something (an account) instead of the Library's search: its text, what the sheet
			// calls it, how long it may be, and what Done does with it (Circle leaves it as it was)
			bool naming = false;
			std::string text, title;
			size_t limit = 0;
			std::function<void(const std::string&)> done;
			// text typed as it is (a user name, a password, a computer's name): its spaces at the ends
			// kept; secret: shown as dots
			bool raw = false, secret = false, secretShown = false;
			// the keys shown: capitals (Shift, its key or Triangle), and which of the language's pages (L1,
			// R1: app/keyboard.h), as on the in-game keyboards
			bool shift = false;
			int page = 0;
		} m_keyboard;
		struct UpdateSheet
		{
			bool open = false;
			int choice = 0;
			double at = 0;
			double restartAt = -1; // Restart now was chosen then: the app starts again a few frames after
		} m_update;
		// a folder for each system (app/reorganize.h): what can be done, looked at as the launcher starts
		// (Settings > Game files' row), and the sheet that offers it to an install from before, once a start
		ps5reorganize::Layout m_layout;
		// the one folder (app/folders.h): what a move would do, looked at as the launcher starts, for the sheet that
		// asks an install from before (m_reorganize's) and Settings > Game files > One folder
		ps5folders::Plan m_folders;
		struct ReorganizeSheet
		{
			bool offer = false; // to open once a side's library is up and nothing else asks
			bool open = false;
			int choice = 0;
			double at = 0;
			double restartAt = -1; // Move them chosen: the app starts again a few frames after
			std::string message;   // why it did not: the request not written, or the PS5 not starting the app again
		} m_reorganize;
		// the systems whose files a one-folder move takes (its plan's, but the folders other apps use): "Wii U, Nintendo
		// 3DS, Super Nintendo"
		static std::string FolderSystems(const ps5folders::Plan& plan, bool shared = false);
		static int Today(); // days since 1970
		struct Unpacking
		{
			bool open = false;
			double at = 0;
			uint64_t titleId = 0; // the game's (the list may be read again meanwhile)
			std::string name;
			std::thread thread;
			ps5archive::Progress progress;
			std::atomic<bool> finished{false};
			bool ok = false; // the thread's, read once finished
			std::string path, error;
			bool share = false; // StartCopying's: path is empty for a game that is not on the share itself
			bool seen = false; // its sheet has come in
			double goneAt = -1e9; // when it began to go
			std::vector<std::string> addOns; // the copies of its update and DLC
		} m_unpack;
		struct ToastItem
		{
			std::string text;
			double at;
		};
		std::vector<ToastItem> m_toasts;
		struct LaunchState
		{
			bool up = false;	 // the picture shows, or is coming or going
			bool active = false; // the game is chosen: the launcher ends behind it (Run)
			double at = 0, chosenAt = 0;
			double backAt = -1;				 // when it began to go back (-1: it has not)
			double riseAt = -1, darkAt = -1; // out of the dark, and into it (DrawLaunchDark)
			System side = System::WiiU;
			uint64_t key = 0; // the game's (CoverKey)
			Box from;		  // where its cover was on the shelf; none: it was not
			std::string cover, title, caption;
			bool pictures = false; // its pictures are on the GPU, or there are none
			int game = -1;		   // in m_games; -1: a launch of its own (the Home Menu, Artic Base)
		} m_launch;
		// where each cover was drawn, this frame (in Update, the last)
		struct CoverDrawn
		{
			uint64_t key;
			Box box;
		};
		std::vector<CoverDrawn> m_coversDrawn;

		// facts and pictures looked up once
		std::unordered_map<std::string, std::string> m_folderCounts;
	};
}
