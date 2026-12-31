// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PS5-ECAM: the new launcher (shell.h): its loop, the sides and their games, the bar along the top,
// the hints, the backdrop, the overlays and the launch. The screens are in their own files
// (shell_internal.h).

#include "shell_internal.h"
#include "../collections.h"
#include "../shown_name.h"
#include "../../app/achievements.h"
#include "../../app/shots.h"
#include "../actions.h"
#include "../look.h"
#include "../sound.h"
#include "../../app/boxart.h"
#include "../../retro/porpoise_banner.h"
#include "../../app/forwarders.h"
#include "../../app/keyboard.h"
#include "../../app/festive.h"
#include "../../app/menu_theme.h"
#include "../../app/mods.h"
#include "../../app/pack_updates.h"
#include "../../app/reports.h"
#include "../../app/prerelease.h"
#include "../../app/paths.h"
#include "../../app/quotes.h"
#include "../../app/safe_start.h"
#include "../../app/updates.h"
#include "../../azahar/azahar.h"
#include "../../azahar/library.h"
#include "../../eden/eden.h"
#include "../../eden/library.h"
#include "../../eden/switch_file.h"
#include "../../eglantine/launch.h"
#include "../../app/esde_get.h"
#include "../../esde/esde.h"
#include "../../melonds/library.h"
#include "../../platform/platform.h"
#include "../../ps5/log.h"
#include "../../ps5/notify.h"
#include "../../ps5/pad.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <utility>

namespace ps5shell
{
	using namespace ui::tokens;
	using namespace ps5actions;

	namespace
	{
		Host s_host;
		bool s_hostSet = false;
		std::string s_failure; // why the launcher could not start or go on (LastFailure)

		const Host& TheHost()
		{
			if (!s_hostSet)
			{
				s_host = DefaultHost();
				s_hostSet = true;
			}
			return s_host;
		}

		// the keyboard's pages, as the in-game keyboards have them (app/keyboard.h), so the app has one
		// keyboard: the Latin letters, the menus' language's own, the symbols, which L1 and R1 go
		// through; capitals with Shift (its key or Triangle). Under a page's rows, Shift, Space, Delete
		// and Done.
		const std::vector<ps5keyboard::Page>& KeyboardPages()
		{
			return ps5keyboard::Pages(ps5lang::Current());
		}
	}

	const std::string& LastFailure()
	{
		return s_failure;
	}

	void SetHost(Host host)
	{
		s_host = std::move(host);
		s_hostSet = true;
	}

	Outcome Run(ps5settings::Launcher& settings, ps5launcher::Status& status, const std::function<void(System)>& prepare,
		std::optional<ps5launcher::Choice>& choice)
	{
		Shell shell(settings, status, prepare);
		return shell.Run(choice);
	}

	Shell::Shell(ps5settings::Launcher& settings, ps5launcher::Status& status, const std::function<void(System)>& prepare)
		: m_settings(settings), m_status(status), m_prepare(prepare)
	{
	}

	Shell::~Shell()
	{
		StopUnpacking();
		if (m_images)
			m_images->Stop();
		m_gfx.Stop();
	}

	// -- the loop -----------------------------------------------------------------------------------

	Outcome Shell::Run(std::optional<ps5launcher::Choice>& choice)
	{
		const Host& host = TheHost();
		ui::SetLog([](const std::string& line) { ps5log::Write(line); });
		std::string error;
		const double started = host.clock();
		m_fonts.SetLanguage(ps5lang::Current()); // before the atlas: a CJK language's has more room
		if (!m_fonts.Load(host.assets + "/fonts/lexend.sdf", error))
		{
			ps5log::Line("[ui] {}", error);
			s_failure = error;
			return Outcome::Classic;
		}
		m_fonts.SetFallbackFolders(host.fontFolders);
		ApplyTheme();
		ui::Target target = host.target();
#ifdef PLAYTENDEUX_DEBUG
		// a debug build answers PS5_DevLoop's grab from the app's own folder (devloop/grab.h)
		target.grabFolder = ps5paths::AppDir();
#endif
		const auto createSurface = target.createSurface;
		if (createSurface)
			target.createSurface = [this, createSurface](VkInstance instance, std::string& why) {
				m_videoOut = true;
				return createSurface(instance, why);
			};
		if (!m_gfx.Start(host.getInstanceProcAddr, target, error))
		{
			ps5log::Line("[ui] the new launcher cannot draw: {}", error);
			s_failure = "it cannot draw: " + error;
			return m_videoOut ? Outcome::Restart : Outcome::Classic;
		}
		m_gfx.SetAtlas(m_fonts.AtlasWidth(), m_fonts.AtlasHeight(), m_fonts.Atlas());
		m_atlasHeight = m_fonts.AtlasHeight();
		uint32_t first, rows;
		m_fonts.TakeChanged(first, rows);
		m_images = std::make_unique<ui::Images>(m_gfx);
		m_wordmark = host.assets + "/wordmark.png";
		m_wordmarkColour = host.assets + "/wordmark-colour.png";
		m_consoleIcons = host.assets + "/consoles";
		ps5sound::Start(m_settings.music, m_settings.musicVolume, m_settings.menuSounds);
		ps5boxart::SetEnabled(m_settings.boxArt);
		// reports to the project: kept in the data folder's reports/, and only with the player's yes
		ps5reports::SetFolder(ps5paths::Launcher() + "/reports");
		ps5reports::SetEnabled(ps5reports::Wanted(m_settings.ui.reports, m_settings.ui.reportsAsked, m_settings.ui.reportsAskedPrerelease));
		ps5catalog::Load();
		m_start = m_now = m_lastFrame = host.clock();
		m_sideMix.Snap(1); // the backdrop shows from the first frame; switching sides fades it in again

		// the bubbles, everywhere at first
		uint32_t seed = 0x5735;
		auto random = [&seed] {
			seed ^= seed << 13;
			seed ^= seed >> 17;
			seed ^= seed << 5;
			return (seed >> 8) / 16777216.0f;
		};
		for (int i = 0; i < 90; i++)
		{
			const float radius = 3 + random() * 34;
			m_bubbles.push_back({random() * 1920, random() * 1080, radius, 14 + 38 * (0.5f * random() + 0.5f * radius / 37), (random() * 2 - 1) * 7,
				0.04f + random() * 0.12f});
		}

		// the side: the one a game came back from, else the one last used, else (a first start) the first
		// with games (Wii U, 3DS, DS, Switch), else the Wii U's. Nothing asks which side (5.3), unless Start on:
		// Ask each time is on.
		const bool returning = !m_settings.side.empty();
		std::string side = returning ? m_settings.side : m_settings.ui.lastSide;
		if (returning)
		{
			m_settings.side.clear(); // a fresh start next time
			SaveSettings();
		}
		if (side.empty())
		{
			const int wiiuGames = std::max<int>(m_settings.gameCount, (int)ps5catalog::Games(ps5catalog::System::WiiU).size());
			const int n3dsGames = std::max<int>(m_settings.n3ds.gameCount, (int)ps5catalog::Games(ps5catalog::System::N3ds).size());
			const int ndsGames = std::max<int>(m_settings.nds.gameCount, (int)ps5catalog::Games(ps5catalog::System::Nds).size());
			const int nx2Games = (int)ps5catalog::Games(ps5catalog::System::Switch2).size();
			const int nxGames = std::max<int>(m_settings.nx.gameCount, (int)ps5catalog::Games(ps5catalog::System::Switch).size());
			side = wiiuGames > 0 ? "wiiu" : n3dsGames > 0 ? "3ds" : ndsGames > 0 ? "ds" : nx2Games > 0 ? "switch2" : nxGames > 0 ? "switch" : "wiiu";
		}
		// why the last game did not start (main_ps5.cpp's): said once here, not a state that keeps every
		// game from starting
		std::string launchError;
		for (std::string* error : {&m_status.launchError, &m_status.launchError3ds, &m_status.launchErrorDs, &m_status.launchErrorSwitch, &m_status.launchErrorSwitch2})
			if (!error->empty())
			{
				launchError = *error;
				error->clear();
			}
		// a home screen tile's game (--rom): its side, whichever was used last
		if (!m_status.autoLaunch.empty())
		{
			side = SideName(m_status.autoLaunchSide);
			ps5log::Line("[launcher] a home screen tile's game, on the {} side: {}", SideTitle(m_status.autoLaunchSide), m_status.autoLaunch);
		}
		m_side = ps5launcher::SideNamed(side);
		if (!SideShown(m_side) && m_status.autoLaunch.empty())
			m_side = FirstShownSide();
		// a version this console has not run before: What's new, once, before anything else (a home screen
		// tile's game starts at once instead, and What's new waits for the next start), then an update's new
		// options. A first start has nothing new to it: its setup instead (firststart.cpp)
		const bool firstStart = !m_settings.ui.setupDone;
		const bool newVersion = m_settings.ui.lastVersion != PS5CEMU_VERSION;
		const bool updated = !firstStart && !returning && newVersion;
		const bool news = newVersion && !returning && m_status.autoLaunch.empty() && !firstStart;
		if (newVersion && m_status.autoLaunch.empty())
		{
			ps5log::Line("[ui] version {} (last run: {})", PS5CEMU_VERSION, m_settings.ui.lastVersion.empty() ? "3.5.0 or earlier" : m_settings.ui.lastVersion);
			m_settings.ui.lastVersion = PS5CEMU_VERSION;
			SaveSettings();
		}
		const NewsThen then = firstStart ? NewsThen::Welcome : SetupNeeded() ? NewsThen::Setup : updated ? NewsThen::NewOptions : NewsThen::Side;
		// the games and files the player put anywhere, looked for again at each fresh start (the first start's
		// look begins with its questions), once the side's own games are listed (discover.cpp)
		ps5settings::ApplyFound(m_settings);
		m_discovery.wanted = !firstStart && !returning && m_status.autoLaunch.empty() && m_settings.ui.discover;
		m_discovery.drives = ConnectedDrives();
		m_discovery.drivesAt = m_now;
		if (news)
			WhatsNewOpen(then);
		else if (then == NewsThen::Welcome)
			StartOpen(false); // then the side
		else if (then == NewsThen::Setup)
		{
			// the reports question first, never asked yet: the Setup check goes on to the side (FinishStart)
			if (!returning && m_status.autoLaunch.empty())
				StartAsk([this] { SetupOpen(true); }, false);
			else
				SetupOpen(true); // then the side (FinishStart)
		}
		else if (then == NewsThen::NewOptions)
			WelcomeOpen(); // then the side
		else
		{
			// the first start's questions never asked yet (a start that went to the Setup check instead): asked
			// before the side, on a fresh start only
			if (StartUnasked() && !returning && m_status.autoLaunch.empty())
				StartAsk([this] { OpenSide(m_side, true); });
			else
			{
				// the side's Library, on the game played last: after a game, that game (6.8)
				OpenSide(m_side, true);
				// a tile's game the list has: its picture from the first frame, while its console gets ready
				if (Game* game = AutoLaunchGame())
				{
					LaunchShow(game->entry.game, LaunchCover(*game), Tr("Getting ready"));
					m_launch.riseAt = m_now;
				}
				if (returning)
					Toast(Tr("Saved your place in the library"));
			}
		}
		if (!launchError.empty())
			OpenHelp(Tr("The game could not start"), launchError);
		// a ps5cemu.json that could not be read, kept aside (ps5settings::TakeBrokenFile): said once
		else if (const std::string broken = ps5settings::TakeBrokenFile(); !broken.empty())
		{
			ps5log::Line("[settings] ps5cemu.json could not be read: kept as {}, the defaults used", broken);
			OpenHelp(Tr("Your settings could not be read"),
				// tr: {0} is where the unreadable settings file is kept: /data/playtendeux/ps5cemu.json.broken
				TrF("The settings file ps5cemu.json is damaged, so settings were reset. The old file is kept as {0}; fix it on a computer and put it back as ps5cemu.json if you like.",
					broken));
		}
		// the session before this one ended in a crash (main_ps5.cpp): said once, with where its log is
		else if (!m_status.lastCrash.empty())
		{
			OpenHelp(Tr("Playtendeux closed after a crash"),
				// tr: {0} is the crash report's first line in the log, as it is: "signal 11 at 0x7f3a..."
				TrF("Last time, Playtendeux crashed: {0}. To report it on GitHub, use Settings > Diagnostics > Copy logs to USB.",
					m_status.lastCrash));
			m_status.lastCrash.clear();
		}
		// a folder for each system that this start could not give every system (main_ps5.cpp): said once
		else if (const auto& failed = m_status.reorganized.failed; !failed.empty())
		{
			std::string names;
			for (const std::string& name : failed)
			{
				const System side = name == "azahar" ? System::N3ds : name == "melonds" ? System::Nds : name == "eden" ? System::Switch : System::WiiU;
				names += (names.empty() ? "" : ", ") + std::string(SystemName(side));
			}
			OpenHelp(Tr("Some files could not move"),
				// tr: {0} names the systems whose files did not move into folders of their own: "Wii U, Nintendo 3DS"
				TrF("{0}: their files were left in place and nothing was lost. See the logs with Settings > Diagnostics > Copy logs to USB.",
					names));
		}
		// a folder for each system: what this start did, said once, or else offered to an install from
		// before at a fresh start, unless Later was chosen less than a week ago (Settings > Game files has it)
		m_layout = ps5reorganize::Look(ps5paths::Root(), ps5paths::kDefaultRoot);
		if (!m_status.reorganized.moved.empty())
			Toast(Tr("The folders have moved"));
		// the one folder (app/folders.h): what this start did, said once; or, to an install from before with
		// something to move, the sheet that asks, once a side's library is up, unless Not now was chosen less than
		// a week ago (Settings > Game files > One folder has it meanwhile)
		m_folders = ps5folders::Look(ps5paths::Root(), ps5paths::kDefaultRoot);
		const ps5folders::Outcome& folders = m_status.folders;
		if (folders.request == ps5folders::Request::PutBack && folders.blocked.empty() && !folders.moved.empty())
			Toast(Tr("The folders are back as they were"));
		else if (folders.request == ps5folders::Request::PutBack && !folders.blocked.empty())
			// tr: {0} is a file or folder already where one would be put back
			OpenHelp(Tr("The folders could not go back"), TrF("Nothing moved: {0} is in the way.", folders.blocked));
		else if (!folders.kept.empty() && !folders.moved.empty())
			OpenHelp(Tr("Everything else is in one folder"),
				// tr: {0} is the data folder, /data/playtendeux
				TrF("Some files stayed where they were, and nothing was lost: Settings > Game files > One folder says which, and why. The rest is in {0}.",
					ps5paths::Root()));
		else if (!folders.moved.empty() && folders.request != ps5folders::Request::None)
			Toast(Tr("Everything is in one folder now"));
		else if (!ps5paths::OneFolder() && m_folders.Moves(false) && ps5folders::Asked(ps5paths::Root()) == ps5folders::Request::None &&
				 Today() - m_settings.ui.reorganizeAsked >= 7)
			m_reorganize.offer = true;
		ps5log::Line("[ui] the new launcher is up in {:.0f} ms", (host.clock() - started) * 1000);

		while (!m_done && !m_failed)
			Frame();
		if (m_failed)
		{
			m_images->Stop();
			ps5sound::Stop();
			m_gfx.Stop();
			s_failure = "the GPU stopped drawing it";
			return Outcome::Restart;
		}
		// the background work stops behind the launch (4.2, rule 4), the screen kept drawn
		ps5discover::Stop(); // a look for games or a copy: never while a game runs
		ps5boxart::Stop();
		ps5cheats::Stop();
		ps5packs::Stop();
		ps5mods::Stop();
		ps5forwarders::Stop();
		ps5emu::StopFindingInstallables();
		ps5saves::Finish(); // a backup or restore running finishes first
		const double waitFrom = host.clock();
		bool waited = false;
		while ((SystemScanning() || !m_scansLeft.empty()) && !m_failed)
		{
			if (!waited)
				ps5log::Line("[launcher] waiting for the library's scan to finish");
			waited = true;
			Frame();
		}
		if (waited)
			ps5log::Line("[launcher] the scan finished {:.0f} ms after the game was chosen", (host.clock() - waitFrom) * 1000);
		ps5retro::FinishScans();
		ps5catalog::Save();
		Frame();
		// the in-game menus' font for what Lexend lacks: the console's, for this language's words, its
		// keyboard's keys and this game's name; none for a Latin language and title
		if (m_choice)
		{
			const ui::Fonts::FontFile font = m_fonts.FileFor(
				ps5lang::MenuCharacters() + ps5keyboard::Characters(ps5lang::Current()) + ui::Decode(m_choice->game.ShownName()));
			ps5lang::SetMenuFont({font.path, font.face});
			if (!font.path.empty())
				ps5log::Line("[ui] the in-game menu's second font: {} (face {})", font.path, font.face);
			// A Switch or Switch 2 game's loading screen and shared in-game menu are drawn by its runtime:
			// what they show
			// of the game, as the other sides' menus have it (its name, GameTDB's publisher and year, its
			// cover), left for it
			// a GameCube or Wii game's: Porpoise's program draws its loading screen from the same words
			if (IsPorpoise())
			{
				std::string details, cover, disc;
				for (const Game& game : m_games)
					if (game.entry.game.path == m_choice->game.path)
					{
						cover = game.boxArt;
						disc = RealMedia(m_side, game);
						for (const std::string& part : {game.info.publisher, ps5gameinfo::Year(game.info.released)})
							if (!part.empty())
								details += (details.empty() ? "" : "  /  ") + part;
						if (details.empty())
							details = game.entry.game.publisher; // (no GameTDB entry on a retro side: the library's)
					}
				// the cover as it is now: one that came as the game was chosen (CoverFirst), where the list had none yet
				if (cover.empty())
					cover = PorpoiseCover(m_choice->game);
				details += (details.empty() ? "" : "  /  ") + std::string("Porpoise X"); // every side's menu names its emulator here, last
				// its in-game menu's cover: Porpoise's own covers folder's, given the launcher's when it has none
				ps5porpoise::ShareCover(ps5porpoise::Data() + "/covers", m_choice->game.gameId, std::filesystem::path(m_choice->game.path).stem().string(), cover);
				// and the quotes every side's loading screen shows, in the menus' language, from a different one each start
				std::vector<std::pair<std::string, std::string>> quotes;
				for (size_t i = 0, first = ps5quotes::First(); i < ps5quotes::kCount; i++)
				{
					const ps5quotes::Quote& quote = ps5quotes::kQuotes[(first + i) % ps5quotes::kCount];
					quotes.emplace_back(ps5quotes::Words(quote), ps5quotes::Credit(quote));
				}
				// its in-game menu's design, and the theme it is drawn in
				std::vector<std::pair<std::string, std::string>> look = {{"menu", std::to_string((int)ps5menu::s_design)},
					{"corners", fmt::format("{:.2f}", ps5menu::Corners())}, {"media", disc}, {"festive", std::to_string(ps5festive::Session())}};
				for (std::string_view name : ps5menu::ThemeColourNames())
					look.emplace_back("colour." + std::string(name), fmt::format("{:08x}", *ps5menu::ThemeColour(name)));
				ps5porpoise::WriteSession(SystemName(m_side), m_choice->game.ShownName(), details, cover,
					ps5boxart::TitleArtPath(std::filesystem::path(m_choice->game.path).stem().string()), quotes, look, ps5prerelease::Words());
				{
					// every game's Auto Boost: this one's, the first time
					ps5porpoise::Pick pick;
					const std::string data = ps5porpoise::Data();
					if (ps5porpoise::PickFor(data + "/recommended.ini", ps5porpoise::Files() + "/assets/recommended.ini", ps5porpoise::GameKey(m_choice->game.path), pick))
						ps5porpoise::ApplyAutoBoost(ps5porpoise::SettingsFile(), ps5porpoise::GameFile(m_choice->game.path), pick);
				}
				if (const ps5cheevos::Account account = ps5cheevos::Get(); account.signedIn)
					ps5porpoise::WriteAchievementsAccount(account.user, ps5cheevos::Token(), (int)account.points);
			}
			if (m_choice->system == ps5launcher::System::Switch || m_choice->system == ps5launcher::System::Switch2)
			{
				ps5eden::Session session{m_choice->game.ShownName()};
				session.titleId = m_choice->game.titleId;
				// the game in the side's list: by its file, else its title ID (a Switch 2 game's may be none)
				const Game* listed = nullptr;
				for (const Game& game : m_games)
					if (game.entry.game.path == m_choice->game.path)
						listed = &game;
				if (const int index = listed || !m_choice->game.titleId ? -1 : FindGame(m_choice->game.titleId); index >= 0)
					listed = &m_games[index];
				ps5gameinfo::Info info;
				if (listed && listed->known)
					info = listed->info;
				else if (!m_choice->game.gameId.empty())
					ps5gameinfo::Find(ps5boxart::System::Switch, m_choice->game.gameId, info);
				for (const std::string& part : {info.publisher, ps5gameinfo::Year(info.released)})
					if (!part.empty())
						session.details += (session.details.empty() ? "" : "  /  ") + part;
				// the Library's cover, else as it is found now (one that came as the game was chosen: CoverFirst)
				session.cover = listed && !listed->boxArt.empty() ? listed->boxArt : SwitchCover(m_choice->game);
				if (session.cover.empty())
					session.cover = ps5eden::CoverPath(m_choice->game);
				// every side's menu names its emulator here, last
				session.details += (session.details.empty() ? "" : "  /  ") + std::string(m_choice->system == ps5launcher::System::Switch2 ? "Lichii" : "Eden");
				ps5eden::WriteSession(session);
			}
		}
		// a game another program plays, or this one from a fresh start (main_ps5.cpp), which starts on a black screen:
		// this one goes to it. A game in this process draws its loading screen over the launch's picture
		if (m_choice && m_status.leaves && m_status.leaves(*m_choice))
		{
			m_launch.darkAt = host.clock();
			do
				Frame();
			while (m_now - m_launch.darkAt < kSheetOutSeconds && !m_failed);
		}
		ps5sound::Stop();
		m_feedback.Stop();
		m_images->Stop();
		const uint64_t memory = m_gfx.MemoryBytes();
		m_gfx.Stop();
		ps5log::Line("[ui] the new launcher is gone ({} frames, {} MiB of GPU memory freed)", m_frames, memory >> 20);
		choice = m_choice;
		return Outcome::Chosen;
	}

	void Shell::Frame()
	{
		const Host& host = TheHost();
		m_now = host.clock();
		const double interval = m_now - m_lastFrame;
		// VideoOut flips at 59.94 Hz and the launcher keeps up (its frame log), so a frame is shown a whole
		// number of refreshes after the last: motion advances by exactly that, not by the clock read a
		// little early or late as the CPU's work varied, which made a glide shimmer by a fraction of a pixel
		constexpr double kRefresh = 1001.0 / 60000.0;
		const double refreshes = std::round(interval / kRefresh);
		m_dt = (float)std::clamp(refreshes >= 1 && refreshes <= 3 && std::fabs(interval - refreshes * kRefresh) < kRefresh * 0.25 ? refreshes * kRefresh : interval,
			0.0, 0.05);
		m_lastFrame = m_now;
		m_iconLookedThisFrame = false;
		if (++m_frames % 120 == 0)
			ps5pad::Rescan(); // controllers joining or leaving, about every two seconds

		ui::Actions actions = m_input.Poll(m_now);
#ifdef PLAYTENDEUX_DESKTOP
		if (!m_capture.active)
			PointerUpdate(actions);
#endif
		// the screensaver, for OLED screens: the launcher dims after kIdleSeconds with no button pressed,
		// and the press that wakes it does nothing else
		constexpr double kIdleSeconds = 300;
		if (m_lastInput < 0)
			m_lastInput = m_now;
		if (!actions.presses.empty() || actions.held)
		{
			const bool asleep = m_now - m_lastInput > kIdleSeconds;
			m_lastInput = m_now;
			if (asleep)
			{
				actions = {};
				m_input.Reset();
			}
		}
		platform::ChoosingButton(m_capture.active);
		if (m_capture.active)
		{
			PollCapture();
			actions = {};
			if (!m_capture.active)
				m_input.Reset(); // what was pressed for the mapping is not the menu's
		}
		m_feedback.Update(m_now);
		// for the focus lens: a step glides, the page moving under it carries it (DrawFocusRing)
		m_sincePress = actions.presses.empty() ? std::min(m_sincePress + 1, 1000) : 0;
		if (!m_settings.ui.reduceMotion && std::any_of(actions.presses.begin(), actions.presses.end(), [](const ui::Press& press) {
				return press.button == Button::Cross && !press.repeat;
			}))
			m_ringPress.velocity = 260; // layout units a second, inward
		if (!actions.presses.empty())
			m_pressRepeat = std::all_of(actions.presses.begin(), actions.presses.end(), [](const ui::Press& press) { return press.repeat; });
		// what FocusMix was not asked about for a while is forgotten
		if (m_frames % 60 == 0)
			std::erase_if(m_focusLooks, [this](const auto& look) { return m_frames - look.second.frame > 30; });
		Update(actions);
		PollTurn();
		if (m_status.coreStarting)
			PollCore();
		PollGames();
		DiscoverPoll();
		// how games run: the site's newer feed, fetched as the app started, or the badges turned on or off
		if (ps5compat::Generation() != m_compatGeneration || m_compatShown != m_settings.ui.compatBadges)
			FindReports();
		PollPacks();
		PollMods();
		PollTiles();
		PollAutoLaunch();
		// a game whose picture came up and that did not start (why is said): the launcher again
		if (m_launch.up && m_status.autoLaunch.empty() && !m_unpack.open)
			LaunchBack();
		if (m_installing)
			PollInstall();
		if (m_unpack.open)
			PollUnpacking();
		if (m_screen == ScreenId::Updates || m_updates.installing)
			PollUpdates();
		// a release skipped (Skip this version, or gone back from) is not offered at start
		const auto update = ps5update::GetStatus();
		const bool prompting = ps5update::Prompting() && !(update.state == ps5update::Status::State::Available && !update.installing &&
														  ps5update::Readable(update.latest) == m_settings.ui.skipVersion);
		if (prompting != m_update.open)
		{
			m_update.open = prompting;
			m_update.at = m_now;
			m_update.choice = 0;
		}
		// a folder for each system, offered once a side's library is up and nothing else is asking
		if (m_reorganize.offer && m_screen == ScreenId::Library && !m_update.open && !m_help.open && !m_picker.open && !m_menu.open &&
			!m_keyboard.open && !m_unpack.open && !m_launch.up)
		{
			m_reorganize = {};
			ps5log::Line("[folders] asked: one folder, or the folders as they are");
			m_reorganize.open = true;
			m_reorganize.at = m_now;
		}

		m_images->SetUploads(!m_launch.up || !m_launch.pictures); // none while it moves but its own
		m_images->Update(m_now);
		m_list.Clear();
		Canvas canvas(m_list, m_fonts);
		m_prompts = platform::ButtonPrompts(); // the controller in hand's own buttons, on a PC
		canvas.SetPrompts(m_prompts);
		Draw(canvas);
		// the screensaver's dimming, over everything: in over three seconds, gone at a press
		if (const double idle = m_now - m_lastInput - kIdleSeconds; idle > 0 && !m_launch.active)
			canvas.Rect({0, 0, 1920, 1080}, 0, ui::SetAlpha(0xff000000, 0.85f * (float)std::min(idle / 3.0, 1.0)));
		// the glyphs this frame rendered, uploaded with it; the atlas made again when they made it grow
		if (m_fonts.AtlasHeight() != m_atlasHeight)
		{
			m_atlasHeight = m_fonts.AtlasHeight();
			m_gfx.SetAtlas(m_fonts.AtlasWidth(), m_fonts.AtlasHeight(), m_fonts.Atlas());
		}
		uint32_t first, rows;
		if (m_fonts.TakeChanged(first, rows))
			m_gfx.AtlasChanged(first, rows);
		if (!m_gfx.Frame(m_list, (float)(m_now - m_start)))
		{
			ps5log::Line("[ui] the GPU stopped drawing the launcher");
			m_failed = true;
		}
		// the update's restart, once the sheet has said it is starting again: LoadExec holds this thread
		// while it tries each place the app starts from, and comes back only when none took
		if (m_update.restartAt >= 0 && m_now - m_update.restartAt > 0.15)
		{
			m_update.restartAt = -1;
			ps5update::Restart();
		}
		// and the one folder's, made as the app starts (app/folders.h)
		if (m_reorganize.restartAt >= 0 && m_now - m_reorganize.restartAt > 0.15)
		{
			m_reorganize.restartAt = -1;
			ps5update::Restart();
			// back here only when the PS5 did not start the app again
			m_reorganize.message = Tr("Close Playtendeux and start it again from the home screen to move the folders.");
			m_reorganize.open = true; // said in its sheet, whichever screen asked
			m_reorganize.at = m_now;
		}
		if (m_frames == 1)
			ps5log::Line("[ui] first frame: {} instances, {} draws", m_list.instances.size(), m_list.runs.size());
		// the PS5's splash goes once the launcher is drawn
		if (!m_splashHidden)
		{
			platform::HideSplash();
			m_splashHidden = true;
		}
		// the tour log's line, every 600 frames
		static double s_worst = 0, s_sum = 0;
		static int s_count = 0;
		if (m_frames > 1)
		{
			s_worst = std::max(s_worst, interval);
			s_sum += interval;
			s_count++;
		}
		if (s_count == 600)
		{
			ps5log::Line("[ui] frames={} avg={:.2f} ms max={:.2f} ms draws={} instances={} gpu={} MiB", m_frames, s_sum / s_count * 1000,
				s_worst * 1000, m_list.runs.size(), m_list.instances.size(), m_gfx.MemoryBytes() >> 20);
			s_worst = s_sum = 0;
			s_count = 0;
		}
		if (host.afterFrame)
			host.afterFrame();
	}

	void Shell::Update(const ui::Actions& actions)
	{
		if (m_launch.active)
		{
			if (m_now - m_launch.at > kLaunchSeconds + 0.25 && m_now - m_launch.chosenAt > kSheetOutSeconds)
				m_done = true;
			return;
		}
		// ES-DE's download, from Settings or the setup: how it ended, said once, on whatever screen is up
		if (const ps5esdeget::Status esde = ps5esdeget::GetStatus(); (int)esde.state != m_esdeState)
		{
			using State = ps5esdeget::Status::State;
			m_esdeState = (int)esde.state;
			if (esde.state == State::Done)
				Toast(m_settings.ui.emulationStation ? Tr("EmulationStation is in. It opens next time Playtendeux starts.")
													 : Tr("EmulationStation is in. Choose it in Settings > Launcher > Layout."));
			else if (esde.state == State::Failed)
				Toast(esde.message);
		}
		for (const ui::Press& press : actions.presses)
		{
			if (m_launch.active || m_capture.active)
				break;
			m_handlingRepeat = press.repeat;
			// anything but the next console: the one being turned to opens first
			if (m_turnTo && press.button != Button::L1 && press.button != Button::R1 && press.button != Button::Touchpad)
				ChangeTo(*m_turnTo);
			if (OverlayUpdate(press))
				continue;
			if (m_launch.up)
			{
				// its picture is up while its console opens: Circle stops it
				if (press.button == Button::Circle && !press.repeat && m_launch.backAt < 0)
				{
					m_feedback.Play(ui::Cue::Back);
					LaunchBack();
				}
				continue;
			}
			const bool tabbed = m_screen == ScreenId::Library || m_screen == ScreenId::Settings;
			if (tabbed && BarUpdate(press))
				continue;
			switch (m_screen)
			{
			case ScreenId::WhatsNew: WhatsNewUpdate(press); break;
			case ScreenId::Welcome: WelcomeUpdate(press, actions); break;
			case ScreenId::Setup: SetupUpdate(press); break;
			case ScreenId::Library: LibraryUpdate(press); break;
			case ScreenId::Hub: HubUpdate(press); break;
			case ScreenId::Settings: SettingsUpdate(press, actions); break;
			case ScreenId::Packs: PacksUpdate(press); break;
			case ScreenId::Player: PlayerUpdate(press, actions); break;
			case ScreenId::Mapping: MappingUpdate(press); break;
			case ScreenId::Files: FilesUpdate(press); break;
			case ScreenId::Artic: ArticUpdate(press, actions); break;
			case ScreenId::Updates: UpdatesUpdate(press); break;
			case ScreenId::Shares: SharesUpdate(press, actions); break;
			case ScreenId::Timeline: TimelineUpdate(press); break;
			case ScreenId::Start: StartUpdate(press); break;
			}
		}
		// what is held to confirm goes on without presses
		if (actions.presses.empty() && !m_picker.open && !m_help.open && !m_menu.open && !m_keyboard.open && !m_update.open && !m_unpack.open &&
			!m_reorganize.open && !m_launch.up)
		{
			const ui::Press none{Button::Count, false};
			if (m_screen == ScreenId::Settings)
				SettingsUpdate(none, actions);
			else if (m_screen == ScreenId::Player)
				PlayerUpdate(none, actions);
			else if (m_screen == ScreenId::Artic)
				ArticUpdate(none, actions);
			else if (m_screen == ScreenId::Shares)
				SharesUpdate(none, actions);
		}
	}

	void Shell::DrawScreen(Canvas& canvas, bool overlay)
	{
		DrawBackdrop(canvas);
		DrawFestive(canvas);
		// the glass on every screen shows the side's backdrop under it, blurred
		GlassBackdrop(canvas, 0);
		switch (m_screen)
		{
		case ScreenId::WhatsNew: WhatsNewDraw(canvas); break;
		case ScreenId::Welcome: WelcomeDraw(canvas); break;
		case ScreenId::Setup: SetupDraw(canvas); break;
		case ScreenId::Library: LibraryDraw(canvas); break;
		case ScreenId::Hub: HubDraw(canvas); break;
		case ScreenId::Settings: SettingsDraw(canvas); break;
		case ScreenId::Packs: PacksDraw(canvas); break;
		case ScreenId::Player: PlayerDraw(canvas); break;
		case ScreenId::Mapping: MappingDraw(canvas); break;
		case ScreenId::Files: FilesDraw(canvas); break;
		case ScreenId::Artic: ArticDraw(canvas); break;
		case ScreenId::Updates: UpdatesDraw(canvas); break;
		case ScreenId::Shares: SharesDraw(canvas); break;
		case ScreenId::Timeline: TimelineDraw(canvas); break;
		case ScreenId::Start: StartDraw(canvas); break;
		}
		DrawSnowBank(canvas);
		if (overlay)
			m_ringAsked = false; // the overlay's own focus is drawn with it
		DrawFocusRing(canvas);
		DrawHints(canvas, Hints());
	}

	void Shell::Draw(Canvas& canvas)
	{
		m_drawing = &canvas;
		m_coversDrawn.clear();
#ifdef PLAYTENDEUX_DESKTOP
		m_targets.clear();
		m_wheelAcross = false;
#endif
		const bool overlay = m_picker.open || m_help.open || m_menu.open || m_keyboard.open || m_update.open || UnpackShown() || m_reorganize.open;
		if (LaunchShown() < 1) // (nothing of it shows under the launch's picture)
			DrawScreen(canvas, overlay);
		if (m_launch.up)
			DrawLaunch(canvas);
		// and a sheet, a picker or the keyboard over it shows the screen under it, blurred
		if (overlay)
			GlassBackdrop(canvas, 1);
#ifdef PLAYTENDEUX_DESKTOP
		if (overlay)
			m_targets.clear(); // the screen under it is not to be clicked
#endif
		DrawOverlays(canvas);
#ifdef PLAYTENDEUX_DESKTOP
		PointerDraw(canvas);
#endif
		// a pre-release says so at all times (app/prerelease.h): its words on the scrim in the corner, over
		// everything, as the in-game layers draw them (ps5menu::DrawWatermark); a release never
		if (static const std::string words = ps5prerelease::Words(); !words.empty())
		{
			using namespace ps5prerelease;
			const ui::TextBlock block = m_fonts.Layout(kOverlineStyle, words);
			const Box box{kMargin, 1080 - kMargin - block.height - 2 * kPadY, block.width + 2 * kPadX, block.height + 2 * kPadY};
			canvas.Rect(box, kRadiusChip, kScrimDefault);
			canvas.Text(block, box.x + kPadX, box.y + kPadY, kText2Default);
		}
		DrawLaunchDark(canvas);
		m_drawing = nullptr;
	}

	// -- sides and games ------------------------------------------------------------------------

	bool Shell::SystemScanning() const
	{
		return IsRetro() ? ps5retro::Scanning(SideIndex()) : Is3ds()	  ? ps5azahar::Scanning() :
			IsDs()		  ? ps5melonds::Scanning() :
			IsSwitch()	  ? ps5eden::Scanning() :
							m_status.coreReady && ps5emu::Scanning();
	}

	void Shell::WantBackdrop(Game* game)
	{
		// the game's own picture: a Wii U game's boot screen once read, else its box art
		const std::string path = game ? BackdropOf(*game) : std::string();
		if (path == m_backdropWanted && (!game || game->entry.ambient[0] == m_wantedAmbient[0]))
			return;
		if (path != m_backdropWanted)
			m_wantedAt = m_now;
		m_backdropWanted = path;
		m_wantedAmbient[0] = game ? game->entry.ambient[0] : 0;
		m_wantedAmbient[1] = game ? game->entry.ambient[1] : 0;
		if (game && path == m_backdrop)
		{
			// the picture's colours arrived after it: they glide in now
			for (int i = 0; i < 2; i++)
			{
				m_ambientFrom[i] = m_ambient[i];
				m_ambientTo[i] = m_wantedAmbient[i];
			}
			m_ambientMix.Snap(0);
			m_ambientMix.Go(1, m_now, kAmbientSeconds, ui::ease::InOut);
		}
	}

	void Shell::PrepareSide()
	{
		m_prepareWaits = false;
		m_prepare(m_side);
		m_prepared = m_side;
		// A and B chosen for every side before Cemu was up (Make it yours): the Wii U players' now
		if (IsWiiU() && m_status.coreReady && m_settings.wiiuFaceLayout)
		{
			for (int player = 0; player < ps5pad::kMaxPlayers; player++)
				ps5emu::SetFaceLayout(player, m_settings.wiiuFaceLayout == 1 ? ps5emu::FaceLayout::Nintendo : ps5emu::FaceLayout::PlayStation);
			m_settings.wiiuFaceLayout = 0;
			SaveSettings();
		}
	}

	void Shell::OpenSide(System side, bool first, ScreenId tab)
	{
		m_turnTo.reset();
		const System left = m_side;
		const uint32_t from = Accent();
		if (m_prepared != side)
		{
			// the side being left goes on looking for its games: they are taken as its look ends (PollGames)
			if (m_prepared && !m_prepareWaits && SystemScanning() && std::find(m_scansLeft.begin(), m_scansLeft.end(), left) == m_scansLeft.end())
				m_scansLeft.push_back(left);
			m_side = side;
			m_games.clear();
			m_listed = false;
			// (the two Switches' games are looked for by one program, one side at a time)
			m_prepareWaits = IsSwitch() && m_prepared && ps5eden::Scanning();
			if (!m_prepareWaits)
				PrepareSide();
		}
		else
			m_prepareWaits = false; // back before its look was asked for
		m_side = side;
		std::erase(m_scansLeft, side);
		m_settings.ui.lastSide = SideName(side);
		SaveSettings();
		LoadGames();
		// what that took is no part of the motion: it goes on from here
		m_now = m_lastFrame = TheHost().clock();
		m_feedback.SetLight(AccentOf(side));
		if (left != side || first)
		{
			// the colours glide from the side left's; at the first, the backdrop comes up from the dark
			m_sideLeft = first ? std::nullopt : std::optional<System>(left);
			m_accentFrom = first ? AccentOf(side) : from;
			m_sideMix.Snap(0);
			m_sideMix.Go(1, m_now, m_settings.ui.reduceMotion ? kReducedSeconds : kAmbientSeconds, ui::ease::InOut);
		}
		m_openSide = side;
		// the Library, on the game this side had in focus, else the one played last (6.1): in Recently
		// played, where that game is first (the list, when nothing was played yet)
		m_libraryZone = 0;
		m_libraryIndex = -1; // no game in focus, so the refresh finds the one asked for
		m_libraryFocusTitle = m_sideFocus[SideIndex()] ? m_sideFocus[SideIndex()] : LastGame(side);
		m_search.clear();
		m_stateButton = 0;
		LibraryRefresh();
		m_tab = tab;
		Show(m_tab);
	}

	System Shell::NextShownSide(System side) const
	{
		for (int i = 1; i <= kSides; i++)
		{
			const System next = BarSide(BarIndex(side) + i);
			if (SideShown(next))
				return next;
		}
		return side;
	}

	System Shell::FirstShownSide() const
	{
		for (System side : kBarOrder)
			if (SideShown(side))
				return side;
		return System::WiiU;
	}

	void Shell::SidesChanged()
	{
		if (SideShown(m_side))
			return;
		// the side open was hidden: the first one shown, opened where a side is (Settings stays Settings)
		if (m_prepared && m_screen != ScreenId::Welcome && m_screen != ScreenId::Setup && m_screen != ScreenId::WhatsNew)
		{
			m_feedback.Play(ui::Cue::Select);
			ChangeSide(FirstShownSide());
		}
		else
			m_side = FirstShownSide();
	}

	void Shell::ApplyTheme()
	{
		const std::string folder = ps5paths::Launcher() + "/themes";
		std::error_code ec;
		std::filesystem::create_directories(folder, ec); // where your own go, there to be found over FTP
		m_themes = ui::AllThemes(folder);
		const ui::Theme theme = ps5launcher::ApplyLook(m_settings.ui); // and the in-game menus' design (look.h)
		ps5log::Line("[ui] theme: {}", theme.id.empty() ? std::string("Light (the default)") : theme.id);
	}

	// how far the console's content slides as it leaves and arrives
	constexpr float kTurnSlide = 48;

	void Shell::SwitchSide(System side)
	{
		const int stop = BarIndex(side), from = m_timelineStop ? kSides : BarIndex(m_side);
		TurnTo(stop, stop < from ? -1 : 1);
	}

	void Shell::TurnTo(int stop, int step, ui::Cue cue)
	{
		if (stop == StopShown())
			return;
		m_feedback.Play(cue);
		const bool still = m_settings.ui.reduceMotion;
		m_turnStep = step;
		m_barFocus = stop;
		if (stop == (m_timelineStop ? kTimelineBar : BarIndex(m_side)))
		{
			// turned back before it had gone
			m_turnTo.reset();
			m_sheetLeft = 0;
			m_shown.Go(1, m_now, still ? kReducedSeconds : kTextInSeconds);
			return;
		}
		m_arriveBy = -1;
		if (!m_turnTo)
		{
			m_shownFrom = still ? 0 : -step * kTurnSlide;
			m_shown.Go(0, m_now, kTextOutSeconds, ui::ease::CubicOut);
		}
		m_turnTo = stop;
	}

	void Shell::PollTurn()
	{
		// what was shown has gone: the change is made now, its work out of sight
		if (m_turnTo && m_shown.Done(m_now))
			ChangeTo(*m_turnTo);
		// a console not seen before: its games as its look finds them, not a word about looking for them for a
		// moment first; a longer look says so. And its covers there as it comes, not plain cards for a frame
		if (m_arriveBy >= 0 && (m_now >= m_arriveBy || ((!m_games.empty() || !m_scanning) && CoversRead())))
			Arrive(m_turnStep);
	}

	bool Shell::CoversRead()
	{
		// what a console opens on: Recently played's first covers and its list's (Orbit's row is the list), each
		// read or with none to read (as its card would draw it: its 3D box, when on, else its box art); the Console
		// layout's tiles, its own pictures
		if (ConsoleMenu())
			return ConsoleTilesRead();
		constexpr size_t kOpensOn = 8;
		auto read = [&](const std::vector<int>& games) {
			for (size_t i = 0; i < std::min(games.size(), kOpensOn); i++)
				if (games[i] >= 0 && games[i] < (int)m_games.size())
				{
					Game& game = m_games[games[i]];
					const ui::Picture& picture = m_settings.ui.boxArt3d && !game.boxPath.empty() ? m_images->Get(game.boxPath) : Cover(game);
					if (!picture.texture && !picture.failed)
						return false;
				}
			return true;
		};
		return read(m_recent) && read(m_shelf);
	}

	void Shell::ChangeTo(int stop)
	{
		if (stop == kTimelineBar)
		{
			m_turnTo.reset();
			TimelineStop(true);
			Arrive(m_turnStep);
		}
		else
			ChangeSide(BarSide(stop));
	}

	void Shell::ChangeSide(System side)
	{
		m_turnTo.reset();
		m_timelineStop = false;
		if (side != m_side)
		{
			// where the side being left was, for coming back to it
			m_sideFocus[SideIndex()] = LibraryGame() >= 0 ? m_games[LibraryGame()].entry.game.titleId : 0;
			// the same tab on the other side
			const ScreenId tab = m_screen == ScreenId::Settings ? ScreenId::Settings : ScreenId::Library;
			const float sheet = m_sheetDrawn;
			OpenSide(side, false, tab);
			if (tab == ScreenId::Settings)
			{
				m_sheetLeft = sheet; // its rows' glass glides to the new page's height
				m_rowsScrollPage.clear();
				// the same page where the side has it, its list in focus
				const auto pages = SettingsPages();
				if (std::none_of(pages.begin(), pages.end(), [this](const SettingsPage& page) { return page.id == m_page; }))
					m_page = pages.front().id;
				m_onRows = false;
				m_settingRow = 0;
				m_subPage.clear();
				m_subParents.clear();
			}
			// the focus on the side's games (or pages)
			m_onBar = false;
			m_barFocus = BarIndex(m_side);
			if (tab == ScreenId::Library && ((m_games.empty() && m_scanning) || !CoversRead()))
			{
				m_shown.Snap(0);
				m_arriveBy = m_now + kScreenSeconds; // PollTurn's
				return;
			}
		}
		Arrive(m_turnStep);
	}

	void Shell::Arrive(int step)
	{
		const bool still = m_settings.ui.reduceMotion;
		m_arriveBy = -1;
		m_shownFrom = still ? 0 : step * kTurnSlide;
		if (m_shown.to > 0) // (from where the one before it is, when that is still going)
			m_shown.Snap(0);
		m_shown.Go(1, m_now, still ? kReducedSeconds : kScreenSeconds);
	}

	void Shell::MakeGame(Game& game, const ps5catalog::Entry& entry)
	{
		game.entry = entry;
		// a GameCube or Wii game's ID, from its disc: its cover's name and its GameTDB entry. A disc whose
		// header can't be read has it in its name, as USB loaders keep them: RMCE01.wbfs, or the folder
		// Mario Kart Wii [RMCE01]
		std::string folderName;
		auto trim = [](std::string text) {
			const size_t first = text.find_first_not_of(" _-.");
			return first == std::string::npos ? std::string() : text.substr(first, text.find_last_not_of(" _-.") - first + 1);
		};
		if (IsPorpoise())
		{
			auto isId = [](const std::string& key) {
				return key.size() == 6 && std::all_of(key.begin(), key.end(), [](char c) { return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); });
			};
			const std::filesystem::path& path = entry.game.path;
			folderName = path.parent_path().filename().string();
			const size_t open = folderName.rfind('['), close = folderName.rfind(']');
			const std::string tagged = open != std::string::npos && close == open + 7 ? folderName.substr(open + 1, 6) : std::string();
			for (const std::string& key : {ps5porpoise::GameKey(path.string()), path.stem().string(), tagged})
				if (isId(key))
				{
					game.entry.game.gameId = key;
					break;
				}
			// the folder's name without its tag, when it is a game's own (Mario Kart Wii)
			folderName = !tagged.empty() && tagged == game.entry.game.gameId ? trim(folderName.substr(0, open)) : std::string();
		}
		game.boxArt = IsPorpoise() ? PorpoiseCover(game.entry.game) : IsRetro() ? RetroCover(entry.game) : IsSwitch() ? SwitchCover(entry.game) : ps5boxart::Path(BoxOf(entry.game), entry.game.gameId);
		game.known = (!IsRetro() || IsPorpoise()) && ps5gameinfo::Find(BoxOf(game.entry.game), game.entry.game.gameId, game.info);
		// a disc named only by its ID (RMCE01.wbfs, RMCE01 [RMCE01].iso): GameTDB's title, else its
		// folder's; a name of the player's own (a hack keeps the game's ID) stays
		if (IsPorpoise() && !game.entry.game.gameId.empty())
		{
			std::string& name = game.entry.game.name;
			const std::string id = game.entry.game.gameId, tag = "[" + id + "]";
			std::string bare = name;
			if (const size_t at = bare.find(tag); at != std::string::npos)
				bare.erase(at, tag.size());
			bare = trim(bare);
			if (bare.empty() || bare == id)
				name = game.known && !game.info.title.empty() ? game.info.title : !folderName.empty() ? folderName : name;
		}
		// a classic's or a disc's name in the menus' language, where it has one; a name of the player's own, which
		// is no game's, stays
		if (IsPorpoise())
			game.entry.game.shown = game.known ? ps5gameinfo::LocalDiscName(game.entry.game.gameId, game.entry.game.name, game.info.title) : std::string();
		else if (IsRetro())
			game.entry.game.shown = ps5gameinfo::LocalName(ps5retro::Names(SideIndex()), entry.game.name);
		game.report = ReportOf(m_side, game);
		game.year = game.known && game.info.released.size() >= 4 ? std::atoi(game.info.released.substr(0, 4).c_str()) : 0;
		std::string name = Lower(game.entry.game.ShownName());
		if (name.rfind("the ", 0) == 0)
			name = name.substr(4);
		game.sortName = name;
		// a classic is named by its file: what that adds in brackets is shown apart from the name
		ps5shown::Name shown{game.entry.game.name, {}};
		if (IsRetro())
			shown = ps5shown::Of(game.entry.game.name);
		game.shown = game.entry.game.shown.empty() ? shown.name : game.entry.game.shown;
		game.tags = shown.tags;
	}

	const ps5compat::Report* Shell::ReportOf(System side, const Game& game) const
	{
		if (!m_settings.ui.compatBadges)
			return nullptr;
		// by its title ID, else its name; the feed names games in English: GameTDB's title finds one whose
		// own name is in the menus' language (7.7)
		const char* key = ps5launcher::SideName(side);
		const ps5compat::Report* report = ps5compat::Find(key, game.entry.game.titleId, game.entry.game.name);
		if (!report && game.known && !game.info.title.empty())
			report = ps5compat::Find(key, 0, game.info.title);
		return report;
	}

	void Shell::FindReports()
	{
		m_compatShown = m_settings.ui.compatBadges;
		for (Game& game : m_games)
			game.report = ReportOf(m_side, game);
		for (SideGame& one : m_homeGames)
			one.game.report = ReportOf(one.side, one.game);
		for (TimelineShelf& shelf : m_shelves)
			for (Game& game : shelf.games)
				game.report = ReportOf(shelf.side, game);
		m_compatGeneration = ps5compat::Generation(); // after: the first Find reads the kept feed
	}

	std::string Shell::SwitchCover(const ps5emu::Game& game) const
	{
		// a picture of the player's own beside the game first; then GameTDB's box art, or the game's own icon
		// as Settings > Online chooses; the icon too for a game GameTDB has none of (every Switch 2 game's: its
		// NUP's own). Empty until one is there: the card with the name
		if (std::string own = ps5eden::BoxArt(game); !own.empty())
			return own;
		if (Handheld(m_side).nxCovers != 1)
			if (std::string box = ps5boxart::Path(ps5boxart::System::Switch, game.gameId); !box.empty())
				return box;
		return ps5eden::CoverPath(game);
	}

	void Shell::TakeList()
	{
		ps5catalog::Replace(CatalogSide(), IsRetro() ? ps5retro::ListGames(SideIndex()) : Is3ds() ? ps5azahar::ListGames() : IsDs() ? ps5melonds::ListGames() : IsSwitch() ? ps5eden::ListGames(IsSwitch2()) : ps5emu::ListGames());
		ps5catalog::Migrate(CatalogSide(), RecentOf(m_side));
		ps5catalog::Save();
	}

	void Shell::LoadGames()
	{
		if (IsRetro()) m_status.noticeRetro[ps5retro::Slot(SideIndex())] = ps5retro::Available(SideIndex(), m_settings.retro[ps5retro::Slot(SideIndex())].retroBackend) ? ps5retro::ScanError(SideIndex()) : Tr("This system's emulator is not in this copy of Playtendeux.");
		m_scanning = CoreReady() && SystemScanning();
		// a side not looked through this session (a network share's folder, #75) keeps the list of its last look
		if (CoreReady() && !m_scanning && !m_status.lastLook[SideIndex()])
			TakeList();
		// what is on screen keeps its place
		if (LibraryGame() >= 0)
			m_libraryFocusTitle = m_games[LibraryGame()].entry.game.titleId;
		const bool first = m_games.empty(); // the side's first games: the Library opens on Recently played
		m_games.clear();
		for (const ps5catalog::Entry& entry : ps5catalog::Games(CatalogSide()))
		{
			if (entry.game.nds != IsDs())
				continue; // a DS game the 3DS side listed before the DS had a side, until its scan replaces it
			m_games.emplace_back();
			MakeGame(m_games.back(), entry);
		}
		m_boxArrivals = ps5boxart::Arrivals();
		if (!m_scanning && CoreReady())
		{
			m_listed = true;
			ps5log::Line("[launcher] {} games", m_games.size());
			FetchBoxArt();
			if (m_settings.cheats)
				FetchCheats(); // every game's, once a start (app/cheats.h)
			RememberCount();
		}
		m_libraryIndex = -1;
		if (first)
			m_libraryZone = 0;
		LibraryRefresh();
	}

	void Shell::LookForGames()
	{
		m_status.lastLook[SideIndex()] = false;
		const std::string& folder = GamesFolder(m_side);
		if (IsRetro())
			ps5retro::StartScan(SideIndex(), folder);
		else if (Is3ds())
			ps5azahar::StartScan(folder);
		else if (IsDs())
			ps5melonds::StartScan(folder);
		else if (IsSwitch())
			ps5eden::StartScan(folder, IsSwitch2());
		else if (m_status.coreReady)
			ps5emu::Rescan();
		m_scanning = CoreReady();
	}

	void Shell::PollCore()
	{
		bool ok = false;
		std::string error;
		if (!ps5emu::CoreStarted(ok, error))
			return;
		m_status.coreStarting = false;
		if (!ok)
		{
			m_status.notice = TrF("The Wii U emulator did not start: {0}", error);
			ps5log::Line("[launcher] {}", m_status.notice);
		}
		else
		{
			m_status.coreReady = true;
			// the Wii U's icons not kept from before: Cemu can read them now
			if (IsWiiU())
				for (Game& game : m_games)
					if (game.icon.empty())
						game.iconLooked = false;
			// a list kept only when Cemu had one: else it looked, and what it found is the list
			m_status.lastLook[SideIndex(System::WiiU)] = m_status.lastLook[SideIndex(System::WiiU)] && ps5emu::KeptGameList();
			ps5emu::LogMemory(); // Cemu's start, against the 3DS side's
			// A and B chosen for every side before Cemu was up (Make it yours): the Wii U players' now
			if (m_settings.wiiuFaceLayout)
			{
				for (int player = 0; player < ps5pad::kMaxPlayers; player++)
					ps5emu::SetFaceLayout(player, m_settings.wiiuFaceLayout == 1 ? ps5emu::FaceLayout::Nintendo : ps5emu::FaceLayout::PlayStation);
				m_settings.wiiuFaceLayout = 0;
				SaveSettings();
			}
			UseOwnAccount(); // One account for each PS5 user: whoever started the app plays on theirs
		}
		// the side's games, now from Cemu's own scan (the catalogue's were shown meanwhile)
		if (IsWiiU())
			LoadGames();
	}

	void Shell::PollGames()
	{
		// a side left while it was looked through: what was found, taken as its look ends
		for (size_t i = 0; i < m_scansLeft.size();)
		{
			bool ended = false;
			AsSide(m_scansLeft[i], [&] {
				ended = !SystemScanning();
				if (ended && CoreReady() && !m_status.lastLook[SideIndex()])
					TakeList();
			});
			if (ended)
				m_scansLeft.erase(m_scansLeft.begin() + i);
			else
				i++;
		}
		if (m_prepareWaits && !ps5eden::Scanning() && !m_launch.active)
		{
			PrepareSide();
			LoadGames();
		}
		if (m_scanning && !SystemScanning())
		{
			const bool none = m_games.empty();
			LoadGames();
			if (none && m_screen == ScreenId::Library && !m_timelineStop && !m_orbitHome && m_arriveBy < 0 && !m_turnTo)
				Arrive(0); // the first games in place of the words about looking for them
		}
		// the menus' language changed: the games' names in it, the classics' from their table, the others' from their
		// files, looked through again (but for a network share's, whose list is kept until Rescan: #75)
		if (m_namesLook && CoreReady() && !m_prepareWaits && !m_scanning && !SystemScanning())
		{
			m_namesLook = false;
			if (IsRetro() || m_status.lastLook[SideIndex()])
				LoadGames();
			else
				LookForGames();
		}
		// a Switch game's cover read from its file after the list was shown: its game looks again
		if (IsSwitch() && ps5eden::CoverArrivals() != m_switchCoverArrivals)
		{
			m_switchCoverArrivals = ps5eden::CoverArrivals();
			for (Game& game : m_games)
			{
				if (game.icon.empty())
					game.iconLooked = false;
				if (game.boxArt.empty())
					game.boxArt = SwitchCover(game.entry.game); // the icon, when it is the cover
			}
		}
		if (ps5boxart::Arrivals() != m_boxArrivals)
		{
			m_boxArrivals = ps5boxart::Arrivals();
			// a cover downloaded again (Settings > Online) is read again; a new one is shown
			for (const std::string& arrived : ps5boxart::TakeArrived())
			{
				const size_t slash = arrived.find('/');
				const std::string id = slash == std::string::npos ? arrived : arrived.substr(slash + 1);
				for (Game& game : m_games)
					if (game.entry.game.gameId == id)
					{
						// (a Switch game's own picture beside it stays)
						const std::string path = ps5boxart::Path(BoxOf(game.entry.game), id);
						if (game.boxArt.empty() || game.boxArt == path)
						{
							game.boxArt = path;
							m_images->Forget(game.boxArt);
						}
					}
			}
			for (Game& game : m_games)
				if (game.boxArt.empty() || (IsRetro() && !IsPorpoise() && game.boxArt != RetroCover(game.entry.game)))
					game.boxArt = IsPorpoise() ? PorpoiseCover(game.entry.game) : IsRetro() ? RetroCover(game.entry.game) : IsSwitch() ? SwitchCover(game.entry.game) : ps5boxart::Path(BoxOf(game.entry.game), game.entry.game.gameId);
		}
	}

	std::string Shell::IconOf(Game& game)
	{
		if (!game.iconLooked && !m_iconLookedThisFrame)
		{
			// reading a Wii U game's icon mounts the game: one a frame. Cemu's library, which reads it, loads beside the
			// launcher (and not at all in a session of another side's): until it is up, the one kept from before (or
			// written as its archive was read), and the rest looked for once it is (PollCore), not box art for good
			game.iconLooked = true;
			m_iconLookedThisFrame = true;
			const std::string kept = IsWiiU() && !m_status.coreReady ? ps5emu::CoverFile(game.entry.game.titleId, false) : std::string();
			game.icon = IsRetro() ? RetroCover(game.entry.game) : Is3ds()				? ps5azahar::CoverPath(game.entry.game.titleId) :
				IsDs()						? ps5melonds::CoverPath(game.entry.game.titleId) :
				IsSwitch()					? ps5eden::CoverPath(game.entry.game) :
				m_status.coreReady			? ps5emu::CoverPath(game.entry.game.titleId) :
				IsFile(kept)				? kept :
											  std::string();
		}
		return game.icon;
	}

	std::string Shell::BackdropOf(Game& game)
	{
		if (IsWiiU() && !game.bootScreenLooked && !m_iconLookedThisFrame && m_status.coreReady)
		{
			game.bootScreenLooked = true;
			m_iconLookedThisFrame = true;
			game.bootScreen = ps5emu::BootScreenPath(game.entry.game.titleId);
		}
		// Orbit's: what you were doing when you saved, else a screenshot of the game
		if (Orbit())
		{
			if (!game.shotLooked)
			{
				game.shotLooked = true;
				game.shot = StateShot(game);
			}
			if (!game.shot.empty())
				return game.shot;
			if (m_settings.boxArt)
				if (std::string snap = ps5shots::Snap(SideIndex(), game.entry.game); !snap.empty())
					return snap;
		}
		return !game.bootScreen.empty() ? game.bootScreen : game.boxArt;
	}

	const ui::Picture& Shell::Cover(Game& game, bool blurred)
	{
		const ui::Picture& picture = m_images->Get(game.boxArt, blurred);
		if (picture.ambient[0] && picture.ambient[0] != game.entry.ambient[0])
		{
			game.entry.ambient[0] = picture.ambient[0];
			game.entry.ambient[1] = picture.ambient[1];
			ps5catalog::SetAmbient(CatalogSide(), game.entry.game.titleId, picture.ambient);
		}
		return picture;
	}

	int Shell::FindGame(uint64_t titleId) const
	{
		for (int i = 0; i < (int)m_games.size(); i++)
			if (m_games[i].entry.game.titleId == titleId)
				return i;
		return -1;
	}

	std::string Shell::Byline(const Game& game) const
	{
		const auto& g = game.entry.game;
		if (game.known && (!game.info.publisher.empty() || !game.info.released.empty()))
			return Join({game.info.publisher, ps5gameinfo::Year(game.info.released)}, "  ·  ");
		if (!IsWiiU())
			return Join({g.publisher, g.format}, "  ·  ");
		return Join({g.version ? fmt::format("v{}", g.version) : std::string(), g.dlcCount ? Tr("DLC") : "", g.format}, "  ·  "); // (v0: no update)
	}

	std::string Shell::About(const Game& game) const
	{
		// what its file's name adds in brackets, and who made it and when; its file's kind where neither is known
		if (game.tags.empty())
			return Byline(game);
		return game.known ? game.tags + "  ·  " + Byline(game) : game.tags;
	}

	std::string Shell::Played(const Game& game) const
	{
		const uint32_t minutes = game.entry.minutesPlayed;
		if (minutes == 0)
			return {};
		if (minutes < 60)
			return TrP(minutes, "{0} min played", "{0} min played");
		return TrP(minutes / 60, "{0} h played", "{0} h played");
	}

	std::string Shell::LastPlayedWords(int64_t when) const
	{
		if (when <= 0)
			return {};
		const int64_t now = std::time(nullptr);
		std::tm today{}, then{};
		const std::time_t t0 = now, t1 = when;
		if (!localtime_r(&t0, &today) || !localtime_r(&t1, &then))
			return {};
		const int64_t days = (now - when) / 86400;
		// tr: how long ago a game was last played, as Home's kicker says it ("Last played {0}")
		if (today.tm_yday == then.tm_yday && today.tm_year == then.tm_year)
			return Tr("today");
		if (days <= 1)
			return Tr("yesterday");
		if (days < 7)
			return TrP(days, "{0} day ago", "{0} days ago");
		if (days < 60)
			return TrP(days / 7, "{0} week ago", "{0} weeks ago");
		return TrP(days / 30, "{0} month ago", "{0} months ago");
	}

	void Shell::ApplyLanguage()
	{
		const std::string before = ps5lang::Current();
		ps5lang::Load(m_settings.ui.language);
		if (ps5lang::Current() != before)
			m_namesLook = true; // the games' names in it (PollGames)
		m_fonts.SetLanguage(ps5lang::Current());
		if (m_screen == ScreenId::Setup || m_screen == ScreenId::Start)
			RunChecks();
	}

	void Shell::SaveSettings()
	{
		if (!ps5settings::Save(m_settings))
			ps5log::Line("[launcher] could not save {}", ps5paths::LauncherSettings());
	}

	// A libretro side's console as libretro's thumbnails name its folder (their covers, by the game file's name)
	const char* Shell::RetroThumbnails(int side) { return ps5retro::Thumbnails(side); }

	std::string Shell::RetroCover(const ps5emu::Game& game)
	{
		// the folder's own picture first (.ecam-library.json), else libretro's thumbnail
		std::string path = ps5retro::CoverPath(SideIndex(), game);
		if (path.empty())
			path = ps5boxart::RetroPath(RetroThumbnails(SideIndex()), std::filesystem::path(game.path).stem().string());
		return path;
	}

	void Shell::FetchBoxArt()
	{
		if (IsRetro() && !IsPorpoise())
		{
			// libretro's thumbnails, by each game file's name
			std::vector<std::string> names;
			for (const Game& game : m_games)
				if (game.boxArt.empty())
					names.push_back(std::filesystem::path(game.entry.game.path).stem().string());
			ps5boxart::FetchRetro(RetroThumbnails(SideIndex()), names);
			return;
		}
		// the side's covers, from GameTDB's covers of its system (none for a Switch side showing the games' icons)
		if (IsSwitch() && Handheld(m_side).nxCovers == 1)
			return;
		std::vector<std::string> ids;
		for (const Game& game : m_games)
			if (!game.entry.game.gameId.empty())
				ids.push_back(game.entry.game.gameId);
		ps5boxart::Fetch(IsPorpoise() ? ps5boxart::System::GameCubeWii : BoxSide(m_side), ids);
		if (IsPorpoise())
		{
			std::vector<std::pair<bool, std::string>> titles;
			for (const Game& game : m_games)
				titles.emplace_back(SystemName(m_side) == std::string("Wii"), std::filesystem::path(game.entry.game.path).stem().string());
			ps5boxart::FetchTitleArt(titles);
		}
	}

	void Shell::RememberCount()
	{
		int& count = IsWiiU() ? m_settings.gameCount : Handheld(m_side).gameCount;
		if (count == (int)m_games.size())
			return;
		count = (int)m_games.size();
		SaveSettings();
	}

	bool Shell::SafeStarts() const
	{
		// those that play in the app; the programs (Eden's, Lichii's, Porpoise's) read their mods and cheats themselves
		return IsWiiU() || Is3ds() || m_side == System::Nds ||
			(IsRetro() && !IsPorpoise() && m_settings.retro[ps5retro::Slot(SideIndex())].retroBackend == 0 && ps5libretro::Plays(SideIndex()));
	}

	void Shell::Launch(int index, bool resume, std::optional<bool> safe)
	{
		m_resumeNext = resume;
		m_safeNext = safe.value_or(false);
		if (index < 0 || index >= (int)m_games.size())
			return;
		if (!CoreReady() || !Notice().empty())
		{
			m_feedback.Play(ui::Cue::Denied);
			Toast(Notice().empty() ? Tr("Still starting") : Notice());
			return;
		}
		const ps5emu::Game& game = m_games[index].entry.game;
		// a game that crashed the last times it was played: once with nothing extra, when the player likes
		if (!safe && SafeStarts() && ps5safestart::Offered(ps5paths::SafeStarts(), ps5settings::GameKey(SideName(m_side), game.titleId)))
		{
			OpenPicker(game.ShownName(), Tr("This game crashed twice in a row"),
				// tr: starting a game that keeps crashing: once with none of the player's mods, cheats and settings, or as always
				{Tr("Start without mods, cheats or changed settings"), Tr("Start as usual")}, -1, [this, titleId = game.titleId, resume](int choice) {
					if (const int again = FindGame(titleId); again >= 0)
						Launch(again, resume && choice != 0, choice == 0);
				});
			return;
		}
		// a Switch game: Eden reads none without the keys of the player's own Switch (the console's own
		// games, on a Switch 2, need none)
		const bool lichii = IsSwitch2() && !ps5lang::kOnPs5; // a PC's Switch 2 side has a folder of its own for them
		if (IsSwitch() && !(lichii ? ps5eglantine::KeysFound() : ps5eden::KeysFound()) && !ps5eden::ConsolePlays(game) &&
			!ps5eden::IsHomebrewName(game.path.filename().string()))
		{
			m_feedback.Play(ui::Cue::Denied);
			OpenHelp(Tr("The game could not start"),
				TrF("Switch games need your keys: prod.keys (and title.keys) from your own Switch, in {0}/keys. The Setup check shows what else is missing.",
					lichii ? ps5eglantine::DataFolder() : ps5eden::GameFilesFolder()));
			return;
		}
		// a Switch game's files on a network share, which its program cannot read: copied to the PS5 first (#101)
		if (IsSwitch() && !ps5eden::ConsolePlays(game))
			if (std::vector<ps5archive::Shared> files = ps5eden::SharedFiles(game, GamesFolder(m_side), IsSwitch2()); !files.empty())
			{
				LaunchShow(game, LaunchCover(m_games[index]), Tr("Getting ready"));
				StartCopying(index, std::move(files));
				return;
			}
		if (!game.Archived())
		{
			LaunchChosen(index, {});
			return;
		}
		// a 3DS dump the library found encrypted, as Azahar says it (azahar/core.cpp): not unpacked for nothing
		if (game.format == "ENCRYPTED")
		{
			m_feedback.Play(ui::Cue::Denied);
			OpenHelp(Tr("The game could not start"), Tr("This game is encrypted. Decrypt it on your 3DS with GodMode9 first."));
			return;
		}
		// the copy unpacked from its archive before, else the archive unpacked now
		const std::string copy = ps5archive::Unpacked({game.path.string(), game.archiveMember, game.archiveIndex, game.archiveSize, game.archiveFolder});
		if (copy.empty())
		{
			LaunchShow(game, LaunchCover(m_games[index]), Tr("Getting ready"));
			StartUnpacking(index);
		}
		else
			LaunchChosen(index, copy);
	}

	// The game about to start, noted for its report (app/reports.h) when the player said yes: its side,
	// emulator, where that emulator keeps logs of its own, and its settings that change how it runs (not
	// its volume, language, region or controls). melonDS and the libretro cores log into the boot log.
	void Shell::ReportBegin(const ps5emu::Game& game)
	{
		if (!ps5reports::Enabled())
			return;
		ps5reports::Session session;
		session.side = SideName(m_side);
		// where the emulator keeps logs of its own: app/log_places.h's, as Copy logs to USB takes them
		auto logsOf = [&session](const std::string& emulator) {
			for (const ps5logplaces::Place& place : ps5logplaces::For(emulator, LogRoots()))
				session.logs.push_back(place.path);
		};
		if (IsWiiU())
			session.emulator = "cemu";
		else if (Is3ds())
			session.emulator = "azahar";
		else if (m_side == System::Nds)
			session.emulator = "melonds";
		else if (IsSwitch())
			// Eden's program, or Lichii's for the Switch 2, laid out alike: logs/ (stderr, and the crash, hang,
			// thread and stop reports), the core's own log in user/log/, and what they keep in the app's sandbox
			session.emulator = m_side == System::Switch2 ? "eglantine" : "eden";
		else if (IsPorpoise())
			// its trace and Dolphin's log (the sandbox's trace while /data can't be reached), and its debug
			// folder's app, crash and each game's logs when that is on
			session.emulator = "porpoise";
		else if (IsRetro())
		{
			// the side's libretro core in the app, or a program of its own (the side's, or its alternative),
			// named by its folder ("retro/mupen64plus/eboot.bin": mupen64plus), which logs in its data folder
			const int backend = m_settings.retro[ps5retro::Slot(SideIndex())].retroBackend;
			if (backend == 0 && ps5libretro::Plays(SideIndex()))
				session.emulator = ps5retro::Of(SideIndex()).core;
			else
			{
				const ps5retro::Backend program = ps5retro::BackendFor(SideIndex(), backend);
				const std::string runtime = program.runtime;
				const size_t end = runtime.rfind('/'), start = end == std::string::npos ? std::string::npos : runtime.rfind('/', end - 1);
				session.emulator = start == std::string::npos ? "program" : runtime.substr(start + 1, end - start - 1);
			}
		}
		// melonDS and the libretro cores have none: they write into the boot log, which every report has
		logsOf(session.emulator);
		session.titleId = game.titleId;
		session.name = game.name;
		session.started = std::time(nullptr);
		const ps5settings::Launcher forGame = m_safeNext ? ps5settings::Plain(m_settings, session.side, game.titleId) :
														   ps5settings::ForGame(m_settings, session.side, game.titleId);
		for (const std::string& name : ps5settings::GameSettingNames(session.side))
		{
			if (name == "volume" || name == "cornerOpacity" || name == "language" || name == "nxLanguage" || name == "region" || name == "nxController" ||
				name == "nxDeadzone" || name == "turbo" || name == "touchpadClick" ||
				name.rfind("dsTouch", 0) == 0 || name == "dsMicSource")
				continue;
			int value = 0;
			if (ps5settings::Value(forGame, session.side, name, value))
				session.settings.emplace_back(name, value);
		}
		ps5reports::Begin(session);
	}

	void Shell::LaunchChosen(int index, const std::string& launchPath)
	{
		Game& game = m_games[index];
		ps5settings::AddRecent(LastGame(m_side), RecentOf(m_side), game.entry.game.titleId);
		SaveSettings();
		ps5catalog::Played(CatalogSide(), game.entry.game.titleId, std::time(nullptr));
		game.entry.lastPlayed = std::time(nullptr);
		ReportBegin(game.entry.game);
		// its real cartridge or disc, for the in-game menu that shows it in its machine (a disc on Orbit's dial too): on
		// its way by the time it opens
		if (IsRetro() && (ps5menu::s_design == ps5menu::Design::Console || (IsPorpoise() && ps5menu::s_design == ps5menu::Design::Orbit)))
			RealMedia(m_side, game);
		ps5catalog::Save();
		LaunchGame(game.entry.game,
			IsRetro() ? Tr("Starting emulator") : IsDs()		 ? Tr("Starting the DS") :
			Is3ds()		 ? Tr("Starting the 3DS") :
			IsSwitch()	 ? Tr("Starting the Switch") :
						   Tr("Getting ready"),
			LaunchCover(game));
		m_launch.game = index;
		m_choice->launchPath = launchPath;
		m_choice->resume = std::exchange(m_resumeNext, false);
		m_choice->safe = std::exchange(m_safeNext, false);
	}

	void Shell::StartUnpacking(int index)
	{
		const ps5emu::Game& game = m_games[index].entry.game;
		StopUnpacking();
		m_unpack.open = true;
		m_unpack.at = m_now;
		m_unpack.titleId = game.titleId;
		m_unpack.name = game.ShownName();
		m_unpack.finished = false;
		m_unpack.progress.done = 0;
		m_unpack.progress.total = game.archiveSize;
		m_unpack.progress.cancel = false;
		m_unpack.share = false;
		m_unpack.addOns.clear();
		const ps5archive::Source source{game.path.string(), game.archiveMember, game.archiveIndex, game.archiveSize, game.archiveFolder};
		m_unpack.thread = std::thread([this, source] {
			m_unpack.ok = ps5archive::Unpack(source, &m_unpack.progress, m_unpack.path, m_unpack.error);
			m_unpack.finished = true;
		});
		m_feedback.Play(ui::Cue::Select);
		ps5log::Line("[launcher] {} is in an archive: unpacked first", game.name);
	}

	void Shell::StartCopying(int index, std::vector<ps5archive::Shared> files)
	{
		const ps5emu::Game& game = m_games[index].entry.game;
		StopUnpacking();
		m_unpack.open = true;
		m_unpack.at = m_now + 0.5; // when its sheet comes in: not for a game copied before
		m_unpack.titleId = game.titleId;
		m_unpack.name = game.ShownName();
		m_unpack.finished = false;
		m_unpack.progress.done = 0;
		m_unpack.progress.total = 0; // once the share has said what there is
		m_unpack.progress.cancel = false;
		m_unpack.share = true;
		m_unpack.seen = false;
		m_unpack.path.clear();
		m_unpack.addOns.clear();
		ps5log::Line("[launcher] {} has {} files on a network share: copied to the PS5 first", game.name, files.size());
		m_unpack.thread = std::thread([this, path = game.path.string(), files = std::move(files)] {
			std::vector<std::string> copies;
			m_unpack.ok = ps5archive::Copy(path, files, &m_unpack.progress, copies, m_unpack.error);
			for (size_t i = 0; i < copies.size(); i++)
				if (files[i].file == path)
					m_unpack.path = copies[i];
				else if (!copies[i].empty() && files[i].beside.empty()) // (its mods are in its copy's folder, where Eden looks)
					m_unpack.addOns.push_back(copies[i]);
			m_unpack.finished = true;
		});
	}

	void Shell::PollUnpacking()
	{
		if (!m_unpack.open)
			return;
		if (!m_unpack.finished)
		{
			if (m_unpack.share && !m_unpack.seen && m_now >= m_unpack.at)
			{
				m_unpack.seen = true;
				m_feedback.Play(ui::Cue::Sheet);
			}
			return;
		}
		m_unpack.thread.join();
		m_unpack.open = false;
		m_unpack.goneAt = m_unpack.share && !m_unpack.seen ? -1e9 : m_now; // its sheet goes, when it was up
		if (m_unpack.ok)
		{
			// the game by its title: the list may have been read again meanwhile
			if (const int index = FindGame(m_unpack.titleId); index >= 0)
			{
				LaunchChosen(index, m_unpack.path);
				m_choice->launchAddOns = m_unpack.addOns;
			}
		}
		else if (!m_unpack.error.empty())
		{
			m_feedback.Play(ui::Cue::Denied);
			OpenHelp(Tr("The game could not start"), m_unpack.error);
		}
	}

	void Shell::StopUnpacking()
	{
		if (!m_unpack.thread.joinable())
			return;
		m_unpack.progress.cancel = true;
		m_unpack.thread.join();
		m_unpack.open = false;
	}

	void Shell::LaunchGame(const ps5emu::Game& game, const std::string& caption, const std::string& cover)
	{
		if (!m_launch.up || m_launch.backAt >= 0 || m_launch.key != CoverKey(m_side, game.titleId))
			LaunchShow(game, cover, caption);
		m_launch.active = true;
		m_launch.chosenAt = m_now;
		m_launch.caption = caption;
		m_choice = ps5launcher::Choice{m_side, game};
		CoverFirst(game);
		ps5log::Line("[launcher] {} chosen on the {} side", game.name, SideTitle(m_side));
	}

	void Shell::CoverFirst(const ps5emu::Game& game)
	{
		// the chosen game's cover, when it has none yet, asked for before any other: the launch's animation gives it
		// the time, and ps5boxart::Stop waits for it, so the game's in-game menu and loading screen show it though
		// its side's list was never looked at (a game from Orbit's home, the Timeline or a found folder)
		if (!m_settings.boxArt)
			return;
		if (IsPorpoise())
			ps5boxart::FetchFirst(ps5boxart::System::GameCubeWii, game.gameId);
		else if (IsRetro())
		{
			if (RetroCover(game).empty())
				ps5boxart::FetchRetroFirst(RetroThumbnails(SideIndex()), std::filesystem::path(game.path).stem().string());
		}
		else if (IsSwitch2())
			return; // GameTDB has none: its NUP's own icon
		else if (IsSwitch())
		{
			if (Handheld(m_side).nxCovers != 1)
				ps5boxart::FetchFirst(ps5boxart::System::Switch, game.gameId);
		}
		else
			ps5boxart::FetchFirst(BoxOf(game), game.gameId);
	}

	void Shell::Toast(const std::string& text)
	{
		m_toasts.push_back({text, m_now});
		if (m_toasts.size() > 3)
			m_toasts.erase(m_toasts.begin());
		m_feedback.Play(ui::Cue::Notify);
	}

	void Shell::AddTile(Game& game)
	{
		// the box art, else the icon: made square for the tile
		std::string cover = game.boxArt;
		if (cover.empty() || !IsFile(cover))
			cover = IconOf(game);
		ps5forwarders::Start({game.entry.game.ShownName(), game.entry.game.path.string(), cover});
		m_feedback.Play(ui::Cue::Select);
		Toast(TrF("Adding {0} to the home screen…", game.entry.game.ShownName()));
	}

	void Shell::RemoveTile(Game& game)
	{
		ps5forwarders::StartRemove({game.entry.game.name, game.entry.game.path.string(), {}});
		m_feedback.Play(ui::Cue::Select);
		Toast(TrF("Removing {0} from the home screen…", game.entry.game.ShownName()));
	}

	void Shell::PollTiles()
	{
		const ps5forwarders::Status status = ps5forwarders::GetStatus();
		if (status.finished == m_tilesFinished)
			return;
		m_tilesFinished = status.finished;
		if (status.state == ps5forwarders::Status::State::Failed)
		{
			m_feedback.Play(ui::Cue::Denied);
			OpenHelp(status.removed ? Tr("The tile could not be removed") : Tr("The tile could not be added"), status.message);
			return;
		}
		if (status.removed)
		{
			m_feedback.Play(ui::Cue::Notify);
			OpenHelp(Tr("Tile removed"),
				Tr("If it's still on the home screen, delete it there (Options, then Delete)."));
			return;
		}
		// tr: {0} is the tile's folder, /data/homebrew/PPSA99xxx
		OpenHelp(status.replaced ? Tr("Tile updated") : Tr("Tile added"),
			TrF("Saved in {0}. It will appear on the home screen; if it doesn't, restart the console. The tile starts the game in Playtendeux.",
				status.folder));
	}

	void Shell::PollAutoLaunch()
	{
		if (m_status.autoLaunch.empty() || m_launch.active || m_done)
			return;
		if (m_launch.up)
		{
			// asked for from Orbit's home or the Timeline (StartFromAnySide): its console opens behind its picture,
			// once that is over the launcher
			if (LaunchShown() < 1)
				return;
			m_orbitHome = false;
			if (m_side != m_status.autoLaunchSide)
			{
				Show(ScreenId::Library);
				ChangeSide(m_status.autoLaunchSide);
			}
			else if (m_screen != ScreenId::Library)
				ShowTab(ScreenId::Library);
		}
		auto give = [&](const std::string& why) {
			m_status.autoLaunch.clear();
			ps5log::Line("[launcher] the tile's game did not start: {}", why);
			if (m_status.autoLaunchFrontend)
				ps5esde::BackToFrontend(m_settings, why); // EmulationStation's: it says why
			OpenHelp(Tr("The tile's game could not start"), why);
		};
		if (m_side != m_status.autoLaunchSide)
		{
			m_status.autoLaunch.clear(); // another side chosen meanwhile
			return;
		}
		if (!Notice().empty())
		{
			give(Notice());
			return;
		}
		if (!CoreReady())
			return; // Cemu still starting
		if (Game* game = AutoLaunchGame())
		{
			m_status.autoLaunch.clear();
			ps5log::Line("[launcher] starting the tile's game: {}", game->entry.game.name);
			Launch((int)(game - m_games.data()), std::exchange(m_status.autoLaunchResume, false), std::exchange(m_status.autoLaunchSafe, std::nullopt));
			return;
		}
		if (m_listed && !m_scanning && !SystemScanning())
			give(TrF("Not in the library: {0}", m_status.autoLaunch));
	}

	Game* Shell::AutoLaunchGame()
	{
		// by its path, or by its file's name in this side's library (the format's --rom allows either)
		const std::string& rom = m_status.autoLaunch;
		const bool named = rom.find('/') == std::string::npos;
		for (Game& game : m_games)
			if (const std::filesystem::path& path = game.entry.game.path; !rom.empty() && (named ? path.filename().string() == rom : path.string() == rom))
				return &game;
		// a copy of a game the library has already, opened from another folder on a computer: a side that lists a
		// game once has the library's
		if (!ps5lang::kOnPs5 && !named && m_listed && !m_scanning && !SystemScanning())
			for (Game& game : m_games)
				if (game.entry.game.path.filename() == std::filesystem::path(rom).filename())
					return &game;
		return nullptr;
	}

	// -- screens and the bar ------------------------------------------------------------------------

	void Shell::Show(ScreenId screen)
	{
		// Settings left from one of its rows for a page of its own: that row, to come back to
		if (m_screen == ScreenId::Settings && screen != ScreenId::Settings)
		{
			m_settingsLeftPage = m_onRows && m_subPage.empty() && !InGameSettings() ? m_page : std::string();
			m_settingsLeftRow = m_settingRow;
		}
		// Settings' dialog closing onto the screen it was over (6.5): that screen was there all along
		const bool under = m_screen == ScreenId::Settings && (screen == ScreenId::Library || screen == ScreenId::Hub);
		if (screen != m_screen)
			m_screenAt = under ? m_now - 10 : m_now;
		m_screen = screen;
	}

	void Shell::ShowTab(ScreenId tab)
	{
		m_tab = tab;
		if (tab == ScreenId::Library)
			LibraryRefresh();
		if (tab == ScreenId::Settings && m_screen != ScreenId::Settings)
		{
			m_onRows = false;
			m_settingRow = 0;
		}
		if (tab == ScreenId::Settings)
		{
			m_onBar = false; // the dialog has the focus: the bar is under its dim
			m_timelineStop = false; // Settings are a side's: the side under the Timeline's stop
		}
		Show(tab);
	}

	void Shell::FocusBar()
	{
		// a held Up stops at the top of what it scrolls through; a fresh press goes on up to the bar (the owner: the
		// focus went where it was not wanted, past a list's top into the bar)
		if (m_handlingRepeat)
		{
			m_feedback.Play(ui::Cue::Edge, true);
			return;
		}
		m_onBar = true;
		m_barFocus = m_tab == ScreenId::Library ? kSides : kSides + 1;
		m_feedback.Play(ui::Cue::Focus);
	}

	// The bar: the four sides (m_barFocus 0 to 3), then the Library and Settings tabs (4 and 5)
	bool Shell::BarUpdate(const ui::Press& press)
	{
		if (InGameSettings())
			return false; // a game's settings have no tabs, nor sides
		if (press.button == Button::L1 || press.button == Button::R1)
		{
			// the previous or next side shown, in the bar's order, round from the last to the first (6.0:
			// they turn the carousel, or Orbit's dial; the tabs are on the bar, Up and then along it). On the
			// Library the Timeline is a stop of its own, after the last side
			const int step = press.button == Button::R1 ? 1 : -1;
			if (Orbit() && m_orbitHome && m_tab == ScreenId::Library && !m_onBar)
			{
				// from Orbit's Home a bumper is the way back to the dial, on the console it was left at: the
				// next press turns it
				OrbitHomeOpen(false);
				return true;
			}
			m_orbitHome = false;
			std::vector<int> ring;
			for (int i = 0; i < kSides; i++)
				if (SideShown(BarSide(i)))
					ring.push_back(i);
			if (m_tab == ScreenId::Library)
				ring.push_back(kTimelineBar);
			const int count = (int)ring.size();
			const int now = StopShown();
			const int at = (int)(std::find(ring.begin(), ring.end(), now) - ring.begin());
			if (count < 2 || at >= count)
			{
				m_feedback.Play(ui::Cue::Denied);
				return true;
			}
			const int next = ring[((at + step) % count + count) % count];
			if (m_onBar && (m_barFocus < kSides || m_barFocus == kTimelineBar))
				m_barFocus = next;
			TurnTo(next, step, next == kTimelineBar || BarSide(next) == m_side ? ui::Cue::Focus : ui::Cue::Select);
			return true;
		}
		if (press.button == Button::L2 || press.button == Button::R2)
		{
			// the triggers: the Library and Settings tabs (6.0), from either layout
			const ScreenId tab = press.button == Button::L2 ? ScreenId::Library : ScreenId::Settings;
			if (m_tab == tab)
			{
				m_feedback.Play(ui::Cue::Edge, press.repeat);
				return true;
			}
			ShowTab(tab);
			if (m_onBar)
				m_barFocus = tab == ScreenId::Library ? kSides : kSides + 1;
			m_feedback.Play(ui::Cue::Focus);
			return true;
		}
		if (press.button == Button::Touchpad)
		{
			// the next console (6.0: the Timeline is a stop on the console lists, no longer the touchpad's);
			// from the Timeline's stop, the first
			if (const int now = StopShown(); now == kTimelineBar)
				TurnTo(BarIndex(FirstShownSide()), 1);
			else if (SidesShown() > 1)
				TurnTo(BarIndex(NextShownSide(BarSide(now))), 1);
			else
				m_feedback.Play(ui::Cue::Denied);
			return true;
		}
		if (!m_onBar)
			return false;
		switch (press.button)
		{
		case Button::Left:
		case Button::Right:
		{
			// along the bar: the sides shown and the Timeline (the carousel's: Orbit's are on its dial),
			// then the two tabs
			const int step = press.button == Button::Right ? 1 : -1;
			std::vector<int> stops;
			if (!Orbit())
			{
				for (int i = 0; i < kSides; i++)
					if (SideShown(BarSide(i)))
						stops.push_back(i);
				stops.push_back(kTimelineBar);
			}
			stops.push_back(kSides);
			stops.push_back(kSides + 1);
			const int at = (int)(std::find(stops.begin(), stops.end(), m_barFocus) - stops.begin());
			const int to = at + step;
			if (at >= (int)stops.size() || to < 0 || to >= (int)stops.size())
			{
				m_feedback.Play(ui::Cue::Edge, press.repeat);
				break;
			}
			const int next = stops[to];
			m_barFocus = next;
			// onto a tab opens it, as the PS5's bar does
			if (next == kSides && m_tab != ScreenId::Library)
				ShowTab(ScreenId::Library);
			else if (next == kSides + 1 && m_tab != ScreenId::Settings)
				ShowTab(ScreenId::Settings);
			m_feedback.Play(ui::Cue::Focus);
			break;
		}
		case Button::Cross:
			if (m_barFocus == kTimelineBar)
			{
				// the Timeline's stop, on the Library, its card in focus
				m_onBar = false;
				if (m_tab != ScreenId::Library)
				{
					ShowTab(ScreenId::Library);
					TimelineStop(true);
					m_feedback.Play(ui::Cue::Focus);
				}
				else
					TurnTo(kTimelineBar, 1, ui::Cue::Focus);
			}
			else if (m_barFocus < kSides && (BarSide(m_barFocus) != m_side || m_timelineStop))
				SwitchSide(BarSide(m_barFocus));
			else
			{
				m_onBar = false;
				m_feedback.Play(ui::Cue::Select);
			}
			break;
		case Button::Down:
			m_onBar = false;
			m_feedback.Play(ui::Cue::Focus);
			break;
		case Button::Circle:
			if (m_tab != ScreenId::Library)
			{
				ShowTab(ScreenId::Library);
				m_barFocus = kSides;
				m_feedback.Play(ui::Cue::Back);
			}
			break;
		case Button::Up: m_feedback.Play(ui::Cue::Edge, press.repeat); break;
		default: break;
		}
		return true;
	}

	void Shell::DrawBar(Canvas& canvas, bool tabs)
	{
		const float y = kBarTop, h = kBarHeight;
		const float appear = Enter(0);
		canvas.PushAlpha(appear);
		// the mark: every console's controller in a ring on a dark disc, the open side's in the middle
		// (Orbit's is its dial, and its dial is its side switch)
		// and the name beside it, in the logo's lettering
		const bool orbit = Orbit();
		float nameRight = 160;
		if (!orbit)
		{
			DrawMark(canvas, 115, y + h / 2, 30);
			DrawHat(canvas, 101, y + h / 2 - 25, 38, -0.5f);
			nameRight += DrawWordmark(canvas, 160, y + h / 2, 30, kText);
		}
		else if (m_screen == ScreenId::Settings)
		{
			// Orbit's Library and Timeline have it beside the dial; Settings, which has no dial, at the left, as large
			DrawWordmark(canvas, kSafeX, 72, 38, kText);
			DrawHat(canvas, kSafeX + 5, 55, 28, -0.35f);
		}
		// the controllers and the clock, at the right (first: the side switch has the room they leave)
		char clock[16] = "";
		const std::time_t now = std::time(nullptr);
		std::tm local{};
		if (localtime_r(&now, &local))
			std::strftime(clock, sizeof(clock), "%H:%M", &local);
		const ui::TextStyle clockStyle = Style({24, ui::Weight::Medium, 1.0f, 0, false, true});
		const ui::TextBlock clockText = m_fonts.Layout(clockStyle, clock);
		float right = 1920 - kSafeX;
		canvas.Text(clockText, right - clockText.width, y + h / 2 - clockText.height * 0.5f, Secondary());
		right -= clockText.width + 28;
		// a look for games or a copy of the files it found going on (discover.cpp): its sign beside the clock,
		// in every layout and over Settings, breathing while it lasts (still when motion is reduced)
		if (ps5discover::Busy() || m_discovery.copying)
		{
			const float breath = m_settings.ui.reduceMotion ? 1.0f : 0.55f + 0.45f * (float)std::sin(m_now * 3.5);
			canvas.Draw(m_discovery.copying ? Icon::Download : Icon::Search, {right - 30, y + h / 2 - 15, 30, 30}, ui::SetAlpha(kText, 0.75f * breath));
			right -= 30 + 20;
		}
		bool pads = false;
		for (int player = ps5pad::kMaxPlayers - 1; player >= 0; player--)
		{
			if (!ps5pad::IsConnected(player))
				continue;
			const Box pad{right - 36, y + h / 2 - 13, 36, 26};
			if (player == 0)
				canvas.Rect(pad, 7, kText);
			else
				canvas.Ring(pad, 7, 2, Wash(0.35f));
			const ui::TextBlock text = m_fonts.Layout({18, ui::Weight::Bold, 1.0f}, fmt::format("P{}", player + 1));
			canvas.Text(text, pad.CentreX() - text.width * 0.5f, pad.CentreY() - text.height * 0.5f, player == 0 ? kInk1 : Secondary());
			right -= 44;
			pads = true;
		}
		// the tabs, Library and Settings, just left of them (28 from the controllers, as from the clock)
		// tr: the launcher's tabs
		const char* labels[2] = {TrC("tab", "Library"), TrC("tab", "Settings")};
		bool selected[2];
		ui::TextStyle styles[2];
		float tabWidths[2];
		float total = 0;
		for (int i = 0; i < 2; i++)
		{
			selected[i] = (i == 0 && m_tab == ScreenId::Library) || (i == 1 && m_tab == ScreenId::Settings);
			styles[i] = Style({26, selected[i] ? ui::Weight::SemiBold : ui::Weight::Medium, 1.0f});
			tabWidths[i] = m_fonts.Width(styles[i], labels[i]) + 52;
			total += tabWidths[i] + 6;
		}
		const float tabsLeft = tabs ? right - (pads ? 20 : 0) - total : right;

		// the side switch: the open side leads the page, its controller and its name in large type, and the sides
		// after it stand in a line at its right, each its controller in its own colour, in the bar's order (Wii U,
		// Switch, Switch 2, DS, 3DS, GameCube, Wii, N64...) and round from the last to the first. Turning it is as
		// a step along Recently played: the one gives up its name as the next comes to its place and opens. L1
		// and R1 at the line's end, as they turn it (BarUpdate)
		if (!orbit)
		{
			// and the Timeline, a stop of its own after the last side (6.0)
			int order[kSides + 1];
			int shown = 0, anchor = 0;
			const int anchorBar = m_onBar && (m_barFocus < kSides || m_barFocus == kTimelineBar) ? m_barFocus
																							  : StopShown();
			for (int i = 0; i < kSides; i++)
			{
				if (!SideShown(BarSide(i)))
					continue;
				if (i == anchorBar)
					anchor = shown;
				order[shown++] = i;
			}
			if (anchorBar == kTimelineBar)
				anchor = shown;
			order[shown++] = kTimelineBar;
			if (m_barSlide < 0 || m_barSlide > shown)
				m_barSlide = (float)anchor; // the first look: there at once
			const float way = std::remainder(anchor - m_barSlide, (float)shown); // the short way round
			m_barSlide += way * std::min(1.0f, m_dt * (m_settings.ui.reduceMotion ? 60.0f : 14.0f));
			if (std::fabs(way) < 0.002f)
				m_barSlide = (float)anchor;
			m_barSlide = std::fmod(m_barSlide + shown, (float)shown);

			constexpr float kOpen = 58, kQuiet = 40, kStep = 74; // a controller open, in the line, and from one to the next
			constexpr float kWords = 16, kAfter = 14;			 // to its name, and from its name to the next
			constexpr float kTurn = 36 + 4 + 36;				 // L1 and R1
			canvas.Rect({nameRight + 26, y + 10, 1.5f, h - 20}, 0.75f, Wash(0.2f));
			const float left = nameRight + 54, end = tabsLeft - 36 - kTurn - 12;
			const ui::TextStyle nameStyle = Style({32, ui::Weight::SemiBold, 1.0f});
			const int first = (int)m_barSlide;
			const float gone = m_barSlide - first; // how far the first has gone by, 0 to 1
			float x = left - gone * kStep;
			for (int j = 0; j <= shown && x < end; j++) // the first again at the end, as it comes round
			{
				const int which = order[(first + j) % shown];
				const bool timeline = which == kTimelineBar;
				// (the one being turned to is open at once, as the dial's: its colours come as the other's go)
				const float open = FocusMix(FocusKey("bar's stop", (uint64_t)which), which == StopShown());
				const float near = std::clamp(1 - std::fabs(j - gone), 0.0f, 1.0f), size = kQuiet + (kOpen - kQuiet) * near;
				const Box box{x, y + (h - size) / 2, size, size};
				// the one going by fades before the name at its left, the line before L1 and R1
				const float seen = (j == 0 ? 1 - gone * 1.6f : j == shown ? gone : 1.0f) * std::min(1.0f, (end - x - size) / 60);
				const float rest = m_settings.ui.highContrast ? 1.0f : 0.6f + 0.4f * open;
				float next = x + kStep;
				canvas.PushAlpha(std::clamp(seen, 0.0f, 1.0f));
				canvas.PushAlpha(rest + (1 - rest) * near);
				if (timeline)
				{
					uint32_t dots[3];
					TimelineStopColours(dots);
					DrawTimelineMark(canvas, box.CentreX(), box.CentreY(), box.w * 0.9f, ui::Mix(kText, kInk1, 0.3f) | 0xff000000, dots);
				}
				else
					DrawBareConsole(canvas, BarSide(which), box, true);
				canvas.PopAlpha();
				if (near > 0.01f)
				{
					// its name's room opens first and its name comes once it is all there, whole, never cut by the
					// room's edge or over the next one's controller; going, the name goes before the room closes
					// tr: the Timeline's name in the console lists
					const ui::TextBlock name = m_fonts.Layout(nameStyle, timeline ? std::string(Tr("Timeline")) : SystemName(BarSide(which)), end - left - kOpen - kWords, 1);
					constexpr float kRoomFirst = 0.6f; // of the step: its room, then its name
					const float room = ui::ease::CubicOut(std::min(1.0f, near / kRoomFirst)), words = std::clamp((near - kRoomFirst) / (1 - kRoomFirst), 0.0f, 1.0f);
					next += (kOpen - kQuiet + kWords + name.width + kAfter) * room;
					canvas.PushAlpha(words * words);
					canvas.Text(name, box.Right() + kWords, y + (h - name.height) * 0.5f, kText);
					canvas.PopAlpha();
					if (m_onBar && m_barFocus == which)
						Focus({left - 16, y, kOpen + kWords + name.width + 16 + 24, h}, h / 2);
				}
				canvas.PopAlpha();
				if (seen > 0.5f)
					Target({x - 10, y, next - x - 4, h}, h / 2, m_onBar && m_barFocus == which, [this, which] { m_onBar = true, m_barFocus = which; });
				x = next;
			}
			const float turn = std::min(x, end + 12);
			canvas.Draw(Icon::L1, {turn, y + 12, 36, 32}, Wash(0.45f));
			canvas.Draw(Icon::R1, {turn + 40, y + 12, 36, 32}, Wash(0.45f));
			KeyTarget({turn - 2, y + 8, 40, 40}, Button::L1);
			KeyTarget({turn + 38, y + 8, 40, 40}, Button::R1);
		}

		if (tabs)
		{
			float x = tabsLeft;
			for (int i = 0; i < 2; i++)
			{
				const Box tab{x, y, tabWidths[i], h};
				if (selected[i])
					canvas.Rect(tab, h / 2, ui::SetAlpha(kText, 0.94f));
				const ui::TextBlock text = m_fonts.Layout(styles[i], labels[i]);
				canvas.Text(text, x + 26, tab.CentreY() - text.height * 0.5f, selected[i] ? kInk1 : Secondary());
				if (m_onBar && m_barFocus == i + kSides)
					Focus(tab, h / 2);
				Target(tab, h / 2, selected[i], [this, i] {
					m_onBar = false;
					if (const ScreenId to = i ? ScreenId::Settings : ScreenId::Library; m_tab != to)
						ShowTab(to);
				}, Button::Count);
				x += tabWidths[i] + 6;
			}
		}
		canvas.PopAlpha();
	}

	std::string Shell::FolderSystems(const ps5folders::Plan& plan, bool shared)
	{
		std::vector<std::string> names;
		auto add = [&](const std::string& key) {
			const std::string name = SideTitle(ps5launcher::SideNamed(key));
			if (std::find(names.begin(), names.end(), name) == names.end())
				names.push_back(name);
		};
		for (const ps5folders::Group& group : plan.groups)
			if (group.Moves(shared) && (shared || !group.shared))
				for (const std::string& key : group.consoles)
					add(key);
		std::string text;
		for (const std::string& name : names)
			text += (text.empty() ? "" : ", ") + name;
		return text;
	}

	int Shell::Today()
	{
		return (int)(std::time(nullptr) / 86400);
	}

	std::vector<Hint> Shell::Hints() const
	{
		// the touchpad's next side (from the Timeline's stop, the first); none when one side is shown and open
		// (its hint goes: DrawHints leaves out an empty one)
		const std::string other = m_timelineStop ? SystemName(FirstShownSide()) : SidesShown() > 1 ? SystemName(NextShownSide(m_side)) : "";
		// tr: the hint for L2 and R2, which go to the Library and Settings tabs
		const std::string tabs = Tr("Library or Settings");
		if (m_update.open || m_unpack.open || m_reorganize.open)
			return {}; // their sheets' own
		// tr: the hints along the bottom: what a button does on this screen, a word or two
		if (m_keyboard.open && m_keyboard.secret)
			return {{Icon::Cross, Tr("Type")}, {Icon::Circle, Tr("Delete")}, {Icon::Triangle, Tr("Shift")},
				{Icon::Square, m_keyboard.secretShown ? Tr("Hide") : Tr("Show")}, {Icon::Options, Tr("Done")}};
		if (m_keyboard.open)
			return {{Icon::Cross, Tr("Type")}, {Icon::Circle, Tr("Delete")}, {Icon::Triangle, Tr("Shift")}, {Icon::Options, Tr("Done")}};
		if (m_picker.open)
			return {{Icon::Cross, Tr("Choose")}, {Icon::Circle, Tr("Cancel")}};
		if (m_help.open)
			return {{Icon::Circle, Tr("Close")}};
		if (m_menu.open)
			return {{Icon::Cross, Tr("Choose")}, {Icon::Circle, Tr("Close")}};
		if (m_onBar && (m_screen == ScreenId::Library || m_screen == ScreenId::Settings) && !InGameSettings())
			return {{Icon::LeftRight, Tr("Move")}, {Icon::Cross, m_barFocus < kSides && (BarSide(m_barFocus) != m_side || m_timelineStop) ? Tr("Switch") : Tr("Open")},
				{Icon::R2, tabs}, {Icon::Touchpad, other}};
		switch (m_screen)
		{
		case ScreenId::WhatsNew:
			return {{Icon::Cross, Tr("Continue")}};
		case ScreenId::Welcome:
			return {{Icon::LeftRight, Tr("Change")}, {Icon::Triangle, Tr("More info")},
				{Icon::Circle, Tr("Continue to the Library")}};
		case ScreenId::Setup:
		{
			std::vector<Hint> hints;
			if (const Check* check = SetupFocused())
			{
				if (!check->action.empty())
					hints.push_back({Icon::Cross, check->action});
			}
			else if (!SetupItems().empty())
			{
				const std::vector<SetupItem> items = SetupItems();
				hints.push_back({Icon::Cross, m_setupOpen[items[std::clamp(m_setupRow, 0, (int)items.size() - 1)].group] ? Tr("Hide") : Tr("Show")});
			}
			hints.push_back({Icon::Triangle, Tr("Check again")});
			if (!m_setupFirst)
				// tr: the Setup check's button hint: Square runs the first start's questions again
				hints.push_back({Icon::Square, Tr("First-time setup")});
			hints.push_back({Icon::Circle, !m_setupFirst ? Tr("Back") : Tr("Continue to the Library")});
			return hints;
		}
		case ScreenId::Start: return StartHints();
		case ScreenId::Timeline: return {}; // its own, on its own ground
		case ScreenId::Library:
		{
			if (Orbit())
			{
				std::string kicker, title, text;
				std::vector<std::string> buttons;
				return OrbitHints(!m_orbitHome && LibraryState(kicker, title, text, buttons));
			}
			// what the focus does, then the two every place in the Library has: the tabs, the next console
			std::vector<Hint> hints;
			std::string kicker, title, text;
			std::vector<std::string> buttons;
			if (m_timelineStop)
				hints = {{Icon::Cross, Tr("Open")}};
			else if (LibraryState(kicker, title, text, buttons))
			{
				if (!buttons.empty())
					hints = {{Icon::Cross, Tr("Choose")}};
			}
			else if (ConsoleMenu() && m_consoleDock >= 0)
				hints = {{Icon::Cross, Tr("Choose")}, {Icon::Circle, Tr("Back")}};
			else if (!ConsoleMenu() && m_libraryZone == 1)
				hints = {{Icon::LeftRight, Tr("Filters")}, {Icon::Square, Tr("Sort")}, {Icon::Triangle, Tr("Search")}};
			else if (!ConsoleMenu() && m_libraryZone == 2 && m_libraryIndex < ArticTiles())
				hints = {{Icon::Cross, Tr("Open")}};
			else
				hints = {{Icon::Cross, Tr("Play")}, {Icon::Options, Tr("Options")}}; // a game, in the row or the list
			hints.push_back({Icon::R2, tabs});
			hints.push_back({Icon::Touchpad, other});
			return hints;
		}
		case ScreenId::Hub: return {{Icon::Cross, m_hubAbout ? Tr("Back to the buttons") : Tr("Choose")}, {Icon::Options, Tr("Options")},
			{Icon::UpDown, Tr("Scroll")}, {Icon::Circle, Tr("Back")}};
		case ScreenId::Settings:
			if (!m_settings.ui.classicSettings)
				return AcrossHints(tabs, other);
			if (InGameSettings())
			{
				if (!m_onRows)
					return {{Icon::UpDown, Tr("Pages")}, {Icon::Cross, Tr("Open")}, {Icon::Circle, Tr("Done")}};
				if (m_page == "gamesaves") // a game's saves: held to move one aside, no defaults
					return {{Icon::Cross, Tr("Choose")}, {Icon::Triangle, Tr("More info")}, {Icon::Circle, Tr("Back")}};
				return SettingsRowHints(true);
			}
			// the rows as the pages: what they do, then the tabs and the next console, which work on either
			if (!m_onRows)
				return {{Icon::UpDown, Tr("Pages")}, {Icon::Cross, Tr("Open")}, {Icon::Circle, Tr("Close")}, {Icon::R2, tabs}, {Icon::Touchpad, other}};
			// Where games were found: a grid of places, each held to stop using it (FoundPlacesDraw)
			{
				std::vector<Hint> hints = m_subPage == "foundplaces" ?
					// tr: the hints of Settings > Finding games > Where games were found
					std::vector<Hint>{{Icon::LeftRight, Tr("Move")}, {Icon::Cross, Tr("Hold to stop using")}, {Icon::Triangle, Tr("More info")}, {Icon::Circle, Tr("Back")}} :
					SettingsRowHints(false);
				hints.push_back({Icon::R2, tabs});
				hints.push_back({Icon::Touchpad, other});
				return hints;
			}
		case ScreenId::Packs:
			if (!SelectedPack()) // none to turn on: Cross downloads the community's when there are none at all
				return ps5packs::Missing() ? std::vector<Hint>{{Icon::Cross, Tr("Choose")}, {Icon::Circle, Tr("Back")}} :
											 std::vector<Hint>{{Icon::Circle, Tr("Back")}};
			return m_presetsFocus ?
				std::vector<Hint>{{Icon::Cross, Tr("Choose")}, {Icon::LeftRight, Tr("Change")}, {Icon::Circle, Tr("Back to the packs")}} :
				std::vector<Hint>{{Icon::Cross, Tr("On / off")}, {Icon::LeftRight, Tr("Presets")}, {Icon::Circle, Tr("Back")}};
		case ScreenId::Player:
			return {{Icon::Cross, Tr("Choose")}, {Icon::LeftRight, Tr("Change")}, {Icon::Triangle, Tr("More info")}, {Icon::Circle, Tr("Back")}};
		case ScreenId::Mapping:
			if (m_capture.active) // the Wii U takes the touchpad's click as a press; a handheld's cancels
				return m_mappingSide == System::WiiU ? std::vector<Hint>{} : std::vector<Hint>{{Icon::Touchpad, Tr("Cancel")}};
			return {{Icon::Cross, Tr("Assign")}, {Icon::Square, Tr("Clear")}, {Icon::Circle, Tr("Back")}};
		case ScreenId::Files:
			if (m_installing)
				return {{Icon::Circle, Tr("Cancel")}};
			return {{Icon::Cross, Tr("Open")}, {Icon::Triangle, m_filesMode == 0 ? Tr("Use this folder") : Tr("Install")}, {Icon::Circle, Tr("Back")}};
		case ScreenId::Artic:
			if (m_articEditing)
				return {{Icon::LeftRight, Tr("Number")}, {Icon::UpDown, Tr("Change")}, {Icon::Cross, Tr("Keep")}};
			return {{Icon::Cross, m_articRow == 0 ? Tr("Edit") : m_articRow == 1 ? Tr("Connect") : Tr("Hold to set up")}, {Icon::Circle, Tr("Back")}};
		case ScreenId::Updates: return UpdatesHints();
		case ScreenId::Shares: return SharesHints();
		}
		return {};
	}

	std::vector<Hint> Shell::SettingsRowHints(bool game) const
	{
		// what the focused row's buttons do (SettingsUpdate): a slider's arrows, else Cross; Left is the page list
		std::vector<Hint> hints;
		const auto kind = (Row::Kind)m_focusedKind;
		if (m_focusedKind < 0)
			;
		else if (kind == Row::Kind::Slider)
			hints.push_back({Icon::LeftRight, Tr("Change")});
		else if (m_focusedOpens || kind == Row::Kind::Link)
			hints.push_back({Icon::Cross, Tr("Open")});
		else if (kind == Row::Kind::Hold)
		{
			if (m_focusedChoices)
				hints.push_back({Icon::LeftRight, Tr("Choose")});
			// tr: a Settings hint: Cross held until the ring fills
			hints.push_back({Icon::Cross, Tr("Hold")});
		}
		else if (kind == Row::Kind::Action)
			hints.push_back({Icon::Cross, Tr("Choose")});
		else
			hints.push_back({Icon::Cross, Tr("Change")});
		if (game)
			hints.push_back({Icon::Square, Tr("Default")});
		hints.push_back({Icon::Triangle, Tr("More info")});
		hints.push_back({Icon::Circle, Tr("Back")});
		return hints;
	}

	void Shell::DrawHints(Canvas& canvas, const std::vector<Hint>& hints, uint32_t ink)
	{
		// one row along the bottom, the same on every screen (Orbit and the Timeline had rows of their own,
		// each a little smaller and lower); a screen on a ground of its own, the Timeline's paper, gives the
		// ink for it
		if (!ink)
			ink = Secondary();
		const ui::TextStyle style = Style({24, ui::Weight::Medium, 1.0f});
		float x = 1920 - kSafeX;
		const float y = 1080 - kHintsBottom - 30;
		bool first = true;
		for (auto it = hints.rbegin(); it != hints.rend(); ++it)
		{
			if (it->text.empty())
				continue; // a hint with nothing to say (the touchpad's, with one side shown)
			// between two hints, a small dot in the gap
			if (!first)
				canvas.Rect({x + 15, y + 13, 4, 4}, 2, ui::SetAlpha(ink, 0.35f));
			first = false;
			const float hintRight = x;
			auto target = [&](float left) {
				const Button press = it->key && std::string_view(it->key) == "R3" ? Button::R3 : it->key ? Button::Count :
					it->icon == Icon::Cross	   ? Button::Cross :
					it->icon == Icon::Circle   ? Button::Circle :
					it->icon == Icon::Square   ? Button::Square :
					it->icon == Icon::Triangle ? Button::Triangle :
					it->icon == Icon::Options  ? Button::Options :
					it->icon == Icon::Touchpad ? Button::Touchpad :
					it->icon == Icon::L1	   ? Button::L1 :
					it->icon == Icon::R1	   ? Button::R1 :
					it->icon == Icon::L2	   ? Button::L2 :
					it->icon == Icon::R2	   ? (m_tab == ScreenId::Settings && m_screen == ScreenId::Settings ? Button::L2 : Button::R2) :
												 Button::Count;
				if (press != Button::Count)
					KeyTarget({left - 12, y - 8, hintRight - left + 24, 46}, press);
			};
			const ui::TextBlock text = m_fonts.Layout(style, it->text);
			x -= text.width;
			canvas.Text(text, x, y + 15 - text.height * 0.5f, ink);
			x -= 10;
			// a computer's pad or keyboard: its own names for the face buttons and Options (ps5pad::LabelOf)
			// the shoulders' and triggers' hints are both of theirs
			uint32_t bits[2] = {it->key ? 0 : it->icon == Icon::Cross ? ps5pad::kCross : it->icon == Icon::Circle ? ps5pad::kCircle :
				it->icon == Icon::Square ? ps5pad::kSquare : it->icon == Icon::Triangle ? ps5pad::kTriangle :
				it->icon == Icon::Options ? ps5pad::kOptions : it->icon == Icon::Touchpad ? ps5pad::kTouchPad : it->icon == Icon::L1 ? ps5pad::kL1 :
				it->icon == Icon::L2 ? ps5pad::kL2 : it->icon == Icon::R1 ? ps5pad::kR1 : it->icon == Icon::R2 ? ps5pad::kR2 : 0,
				it->icon == Icon::R1 ? ps5pad::kL1 : it->icon == Icon::R2 ? ps5pad::kL2 : 0};
			if (it->key && std::string_view(it->key) == "R3")
				bits[0] = ps5pad::kR3;
			// its prompts, where the platform has them: the pair of L1 and R1 as far as it has both (a GameCube pad's Z)
			if (m_prompts && bits[0])
			{
				const std::string& prompt = bits[0] == ps5pad::kR3 ? m_prompts[(int)Icon::R2 + 1] : m_prompts[(int)it->icon];
				const std::string* const other = !bits[1] || it->key ? nullptr : &m_prompts[(int)(it->icon == Icon::R1 ? Icon::L1 : Icon::L2)];
				if (!prompt.empty() && !(other && other->empty() && *ps5pad::LabelOf(bits[1])))
				{
					for (const std::string* each : {&prompt, other})
						if (each && !each->empty())
						{
							const ui::TextBlock glyph = m_fonts.Layout({30, ui::Weight::Regular, 1.0f}, *each);
							x -= glyph.width + (each == other ? 4 : 0);
							canvas.Text(glyph, x, y + 15 - glyph.height * 0.5f, ink);
						}
					target(x);
					x -= 34;
					continue;
				}
			}
			if (bits[0] && *ps5pad::LabelOf(bits[0]))
			{
				for (const uint32_t bit : bits)
				{
					if (!bit || (bit == bits[1] && it->key) || !*ps5pad::LabelOf(bit))
						continue;
					const ui::TextBlock name = m_fonts.Layout(Style({18, ui::Weight::SemiBold, 1.0f}), ps5pad::LabelOf(bit));
					const float width = std::max(30.0f, name.width + 16);
					x -= width + (bit == bits[1] ? 6 : 0);
					canvas.Rect({x, y, width, 30}, 15, ui::SetAlpha(ink, 0.22f));
					canvas.Text(name, x + (width - name.width) * 0.5f, y + 15 - name.height * 0.5f, ink);
				}
				target(x);
				x -= 34; // the same gap to the next hint as an icon's
				continue;
			}
			if (it->key)
			{
				const ui::TextBlock key = m_fonts.Layout(Style({18, ui::Weight::Bold, 1.0f}), it->key);
				x -= key.width + 14;
				canvas.Rect({x, y + 2, key.width + 14, 26}, 7, ui::SetAlpha(ink, 0.16f));
				canvas.Text(key, x + 7, y + 15 - key.height * 0.5f, ink);
			}
			else
			{
				x -= 30;
				canvas.Draw(it->icon, {x, y, 30, 30}, ink);
				if (it->icon == Icon::R1 || it->icon == Icon::R2)
				{
					x -= 34;
					canvas.Draw(it->icon == Icon::R1 ? Icon::L1 : Icon::L2, {x, y, 30, 30}, ink);
				}
			}
			target(x);
			x -= 34;
		}
		m_hintsLeft = x + 34;
	}

	// -- the backdrop (7.4): the focused game's colours and picture, the side's motif, grain ----------

	const ui::Picture& Shell::BackdropPicture(const std::string& path)
	{
		if (!Orbit())
			return m_images->Get(path, true);
		// a game's own moment as it is, however small its console's screen; a cover softened, not stretched
		const bool shot = path.find("/states/") != std::string::npos || path.find("/snaps/") != std::string::npos;
		const ui::Picture& whole = m_images->Get(path);
		if (shot || whole.width >= 960 || (!whole.texture && !whole.failed))
			return whole;
		return m_images->Get(path, true);
	}

	void Shell::DrawBackdropPictures(Canvas& canvas, float mix, float alpha)
	{
		// the one before under the one coming in, shown so much that the two together cover the ground as either
		// does: a plain cross-fade dips to the ground halfway
		const bool coming = !m_backdrop.empty() && BackdropPicture(m_backdrop).texture;
		auto picture = [&](const std::string& path, float shown) {
			if (path.empty() || shown <= 0)
				return;
			const ui::Picture& p = BackdropPicture(path);
			if (p.texture)
				canvas.ImageCover(p.texture, p.width, p.height, {0, 0, 1920, 1080}, 0, ui::SetAlpha(0xffffffff, shown));
		};
		if (mix < 1)
			picture(m_backdropOld, coming ? alpha * (1 - mix) / (1 - alpha * mix) : alpha * (1 - mix));
		picture(m_backdrop, alpha * mix);
	}

	bool Shell::BackdropReady(const std::string& path)
	{
		if (path.empty() || !m_settings.ui.gamePictures || m_settings.ui.highContrast)
			return true;
		const ui::Picture& picture = BackdropPicture(path);
		return picture.texture || picture.failed;
	}

	void Shell::DrawBackdrop(Canvas& canvas)
	{
		// the Setup check belongs to no side: the sides' colours, and the seam
		if (m_screen == ScreenId::Timeline)
		{
			canvas.Rect({0, 0, 1920, 1080}, 0, 0xffebe8e7); // #e7e8eb, on every theme
			return;
		}
		if (m_screen == ScreenId::Setup || m_screen == ScreenId::Welcome || m_screen == ScreenId::WhatsNew || m_screen == ScreenId::Start)
		{
			// What's new's seam between its second and third columns of cards, never through one
			DrawBrandBackdrop(canvas, m_screen == ScreenId::WhatsNew ? 1252.0f : 1140.0f);
			return;
		}
		// the colours glide to the focused game's (the side's own where there are none yet)
		const float mix = m_ambientMix.Value(m_now);
		const uint32_t own[2] = {ui::Mix(Accent(), kInk0, 0.55f), kInk0};
		for (int i = 0; i < 2; i++)
			m_ambient[i] = ui::Mix(m_ambientFrom[i] ? m_ambientFrom[i] : own[i], m_ambientTo[i] ? m_ambientTo[i] : own[i], mix);
		// the picture changes once the focus has rested and the next one is there to fade to (one at a time:
		// cut short, a fade would jump)
		if (m_backdropWanted != m_backdrop && m_now - m_wantedAt > kRestSeconds && m_backdropMix.Done(m_now) && BackdropReady(m_backdropWanted))
		{
			m_backdropOld = m_backdrop;
			m_backdrop = m_backdropWanted;
			m_backdropMix.Snap(0);
			m_backdropMix.Go(1, m_now, m_settings.ui.reduceMotion ? kReducedSeconds : kAmbientSeconds, ui::ease::InOut);
			for (int i = 0; i < 2; i++)
			{
				m_ambientFrom[i] = m_ambient[i];
				m_ambientTo[i] = m_wantedAmbient[i];
			}
			m_ambientMix.Snap(0);
			m_ambientMix.Go(1, m_now, m_settings.ui.reduceMotion ? kReducedSeconds : kAmbientSeconds, ui::ease::InOut);
		}
		const float side = m_sideMix.Value(m_now);
		const Box screen{0, 0, 1920, 1080};
		canvas.PushAlpha(m_sideLeft ? 1.0f : side); // the first side's comes up from the dark
		if (Orbit() && (m_screen == ScreenId::Library || m_screen == ScreenId::Settings))
		{
			DrawOrbitBackdrop(canvas, m_backdropMix.Value(m_now));
			canvas.PopAlpha();
			return;
		}
		// a light theme keeps the game's colours faint: its ground stays light under dark text
		const bool light = ui::LightTheme();
		const uint32_t base = ui::Mix(Accent(), kInk0, 0.86f);
		uint32_t glow = m_ambient[0];
		uint32_t deep = m_ambient[1];
		if (light)
		{
			glow = ui::Mix(glow, kInk0, 0.7f);
			deep = ui::Mix(deep, kInk0, 0.9f);
		}
		canvas.LinearGradient(screen, 0, base, deep | 0xff000000, 0, 0, 0, 1080);
		canvas.RadialGradient(screen, 0, ui::SetAlpha(glow, 0.75f), ui::SetAlpha(glow, 0), 1380, 260, 1250, 900);
		// the focused game's picture, softened
		if (m_settings.ui.gamePictures && !m_settings.ui.highContrast)
		{
			DrawBackdropPictures(canvas, m_backdropMix.Value(m_now), light ? 0.3f : 0.42f);
		}
		// the motif: bubbles rising on the Wii U side, waves rolling on the 3DS side, pixels rising on the
		// DS side, bars drifting in pairs on the Switch side, each later console's own (consoles.cpp)
		// (the theme's own instead, or none: theme.h)
		switch (ui::CurrentMotif())
		{
		case ui::Motif::Side:
			if (m_sideLeft && side < 1)
			{
				// the side left's goes as this one's comes, its shapes held where they are
				const float dt = std::exchange(m_dt, 0.0f);
				AsSide(*m_sideLeft, [&] { DrawSideMotif(canvas, 1 - side); });
				m_dt = dt;
				DrawSideMotif(canvas, side);
			}
			else
				DrawSideMotif(canvas, 1);
			break;
		case ui::Motif::Eden: DrawEden(canvas, 1); break;
		case ui::Motif::None: break;
		}
		// scrims, grain and a vignette
		canvas.LinearGradient(screen, 0, ui::SetAlpha(kInk0, 0.7f), ui::SetAlpha(kInk0, 0), 0, 0, 1300, 0);
		canvas.LinearGradient(screen, 0, ui::SetAlpha(kInk0, 0), ui::SetAlpha(kInk0, 0.8f), 0, 640, 0, 1080);
		if (!m_settings.ui.highContrast)
			canvas.Grain(screen, Wash(0.05f));
		canvas.RadialGradient(screen, 0, 0x00000000, light ? 0x1f000000 : 0x8c000000, 960, 432, 1248, 1026, 0.55f);
		// Eden's motes of light, over the shade so they show
		if (ui::CurrentMotif() == ui::Motif::Eden)
			DrawMotes(canvas, 1);
		canvas.PopAlpha();
	}

	void Shell::DrawBubbles(Canvas& canvas, float alpha)
	{
		const bool still = m_settings.ui.reduceMotion;
		for (Bubble& bubble : m_bubbles)
		{
			if (!still)
			{
				bubble.y -= bubble.speed * m_dt;
				bubble.x += bubble.drift * m_dt;
				if (bubble.y < -bubble.radius)
					bubble.y = 1080 + bubble.radius;
			}
			const Box disc{bubble.x - bubble.radius, bubble.y - bubble.radius, bubble.radius * 2, bubble.radius * 2};
			canvas.Rect(disc, bubble.radius, ui::SetAlpha(0xfff4e9de, bubble.alpha * 0.5f * alpha));
		}
	}

	void Shell::DrawPixels(Canvas& canvas, float alpha)
	{
		// the bubbles' places and speeds, as squares with rounded corners in melonDS's green, rising
		// straight, a third of them (fewer and larger than bubbles: a DS's pixels)
		const bool still = m_settings.ui.reduceMotion;
		for (size_t i = 0; i < m_bubbles.size(); i += 3)
		{
			Bubble& pixel = m_bubbles[i];
			if (!still)
			{
				pixel.y -= pixel.speed * 0.7f * m_dt;
				if (pixel.y < -pixel.radius * 2)
					pixel.y = 1080 + pixel.radius * 2;
			}
			const float size = 8 + pixel.radius * 0.9f;
			const Box square{pixel.x - size / 2, pixel.y - size / 2, size, size};
			canvas.Rect(square, size * 0.22f, ui::SetAlpha(kNds, std::min(1.0f, pixel.alpha * 1.6f) * 0.5f * alpha));
		}
	}

	// the Switch side's: pairs of tall rounded bars, as a Switch's two controllers either side of it (one
	// in the side's red, its partner in neon blue), rising slowly, a quarter of the bubbles' places
	void Shell::DrawJoyCons(Canvas& canvas, float alpha)
	{
		const bool still = m_settings.ui.reduceMotion;
		constexpr uint32_t kPartner = 0xfff5b800; // #00b8f5, the Switch's neon blue
		for (size_t i = 1; i < m_bubbles.size(); i += 4)
		{
			Bubble& pair = m_bubbles[i];
			if (!still)
			{
				pair.y -= pair.speed * 0.45f * m_dt;
				if (pair.y < -pair.radius * 4)
					pair.y = 1080 + pair.radius * 4;
			}
			const float width = 10 + pair.radius * 0.55f, height = width * 2.3f, gap = width * 0.35f;
			const float a = std::min(1.0f, pair.alpha * 1.6f) * 0.5f * alpha;
			const Box left{pair.x - gap / 2 - width, pair.y - height / 2, width, height};
			const Box right{pair.x + gap / 2, pair.y - height / 2, width, height};
			canvas.Rect(left, width * 0.48f, ui::SetAlpha(i % 8 == 1 ? kPartner : kNx, a));
			canvas.Rect(right, width * 0.48f, ui::SetAlpha(kNx, a));
		}
	}

	void Shell::DrawSideMotif(Canvas& canvas, float alpha)
	{
		if (IsWiiU())
			DrawBubbles(canvas, alpha);
		else if (Is3ds())
			DrawWaves(canvas, alpha);
		else if (IsSwitch())
			DrawJoyCons(canvas, alpha);
		else if (IsRetro())
			DrawConsoleMotif(canvas, alpha);
		else
			DrawPixels(canvas, alpha);
	}

	void Shell::DrawWaves(Canvas& canvas, float alpha)
	{
		static constexpr float kTop[3] = {580, 670, 770}, kWave[3] = {1280, 960, 720}, kAmplitude[3] = {36, 28, 22}, kSpeed[3] = {24, -36, 50};
		static constexpr uint32_t kColour[3] = {0xff8ce4ff, 0xffa6ecff, 0xffc4f4ff};
		for (int layer = 0; layer < 3; layer++)
		{
			if (!m_settings.ui.reduceMotion)
				m_wavePhase[layer] -= kSpeed[layer] * m_dt / kWave[layer] * 6.2831853f;
			canvas.Wave({0, kTop[layer] - 4, 1920, 1080 - kTop[layer] + 4}, kTop[layer] + kAmplitude[layer], kAmplitude[layer],
				kWave[layer] / 6.2831853f, m_wavePhase[layer], ui::SetAlpha(kColour[layer], (0.05f + 0.015f * layer) * alpha));
		}
	}

	// Eden's motif, after ProsperoEden 1.001's Canopy (its backdrop's light, drift and motes): the side's
	// light drifting slowly where Canopy's sun is, and the side's own bubbles, waves or pixels faint behind
	// the glass; DrawMotes adds its motes of light over the shade
	void Shell::DrawEden(Canvas& canvas, float alpha)
	{
		const Box screen{0, 0, 1920, 1080};
		const bool still = m_settings.ui.reduceMotion;
		const float t = still ? 0.0f : (float)(m_now - m_start);
		const uint32_t light = ui::Mix(Accent(), 0xffffffff, 0.45f);
		// the light: at Canopy's sun (0.71, 0.39 of the screen), wandering a little
		const float lx = 1363 + std::sin(t * 0.05f) * 60, ly = 422 + std::cos(t * 0.04f) * 30;
		canvas.RadialGradient(screen, 0, ui::SetAlpha(light, 0.34f * alpha), ui::SetAlpha(light, 0), lx, ly, 960, 640);
		canvas.RadialGradient(screen, 0, ui::SetAlpha(0xffffffff, 0.12f * alpha), ui::SetAlpha(0xffffffff, 0), lx, ly, 280, 210);
		// the side's own, faint behind the glass
		DrawSideMotif(canvas, (Is3ds() ? 0.5f : 0.45f) * alpha);
	}

	// 26 motes of light rising, each from its own seed, 14 to 36 pixels a second, swaying and glowing on its
	// own, fading out near the top
	void Shell::DrawMotes(Canvas& canvas, float alpha)
	{
		const bool still = m_settings.ui.reduceMotion;
		const float t = still ? 0.0f : (float)(m_now - m_start);
		const uint32_t light = ui::Mix(Accent(), 0xffffffff, 0.45f);
		auto fraction = [](float x) { return x - std::floor(x); };
		for (int i = 0; i < 26; i++)
		{
			const float a = fraction(std::sin(i * 12.9898f) * 43758.5453f), b = fraction(std::sin(i * 78.233f) * 12543.21f);
			const float speed = 14 + b * 22, size = 3 + a * 5;
			const float y = 1120 - std::fmod(t * speed + b * 1200, 1240.0f);
			const float x = a * 1920 + std::sin(t * 0.6f + i) * 18;
			const float glow = (0.45f + 0.35f * std::sin(t * 1.3f + i * 1.7f)) * std::clamp(y / 540.0f, 0.0f, 1.0f) * alpha;
			// its light, fading out from it, then the mote
			const float reach = size * 4;
			canvas.RadialGradient({x - reach, y - reach, reach * 2, reach * 2}, 0, ui::SetAlpha(light, 0.4f * glow), ui::SetAlpha(light, 0), x, y, reach, reach);
			canvas.Rect({x - size / 2, y - size / 2, size, size}, size / 2, ui::SetAlpha(0xffffffff, 0.85f * glow));
		}
	}

	// -- overlays: the dropdown, help, the Game menu, the keyboard, the update sheet, toasts, the launch --

	void Shell::OpenPicker(const std::string& kicker, const std::string& title, std::vector<std::string> options, int active,
		std::function<void(int)> choose)
	{
		if (options.empty())
			return;
		m_picker.open = true;
		m_picker.kicker = kicker;
		m_picker.title = title;
		m_picker.options = std::move(options);
		m_picker.active = active;
		m_picker.selected = std::max(active, 0);
		m_picker.choose = std::move(choose);
		m_picker.scroll.Snap(0);
		m_picker.at = m_now;
		m_feedback.Play(ui::Cue::Sheet);
	}

	void Shell::OpenHelp(const std::string& title, const std::string& text)
	{
		m_help = {true, title, text, m_now};
		m_feedback.Play(ui::Cue::Sheet);
	}

	void Shell::OpenGameMenu(int game)
	{
		if (game < 0 || game >= (int)m_games.size())
			return;
		m_menu.open = true;
		m_menu.game = game;
		m_menu.selected = 0;
		m_menu.at = m_now;
		const Game& g = m_games[game];
		m_menu.items = {{"play", Tr("Play")}};
		// a 3DS or DS game quit to the library left a state to go on from (ps5saves::ResumeState), and so
		// does a game on a libretro core (port/libretro/game.h: states/<its file>.state11)
		const bool onCore = IsRetro() && ps5libretro::Plays(SideIndex()) && m_settings.retro[ps5retro::Slot(SideIndex())].retroBackend == 0;
		if (Is3ds() || IsDs() || onCore)
		{
			const std::string state = onCore ? ps5paths::RetroStates(ps5retro::Of(SideIndex()).key, ps5retro::Of(SideIndex()).data) + "/" + g.entry.game.path.stem().string() + ".state" +
					std::to_string(ps5saves::kResumeSlot) :
											   ps5saves::ResumeState({Is3ds() ? 1 : 2, g.entry.game.titleId, g.entry.game.path.string()});
			std::error_code ec;
			if (!state.empty() && std::filesystem::exists(state, ec))
				m_menu.items.push_back({"resume", Tr("Resume where you left off")});
		}
		if (m_screen != ScreenId::Hub)
			m_menu.items.push_back({"hub", Tr("Game hub")});
		// a game with settings of its own says so (a GameCube or Wii game's are in its file of Porpoise's)
		std::error_code ownError;
		const bool own = ps5settings::HasOwn(m_settings, ps5launcher::SideName(m_side), g.entry.game.titleId) ||
			(IsPorpoise() && std::filesystem::exists(ps5porpoise::GameFile(g.entry.game.path.string()), ownError));
		m_menu.items.push_back({"settings", own ? Tr("Game settings: custom") : Tr("Game settings")});
		// its own, by account (6.15); a Switch game's too, by its real title ID (not one the library made up)
		if (!IsRetro() && g.entry.game.titleId != 0 && (!IsSwitch() || !ps5eden::IsMadeId(g.entry.game.titleId)))
			m_menu.items.push_back({"saves", Tr("Saves")});
		if (IsWiiU() && m_status.coreReady)
		{
			m_menu.items.push_back({"packs", Tr("Graphic packs")});
			m_menu.items.push_back({"mods", Tr("Add mods from USB")});
			m_menu.items.push_back({"updates", Tr("Updates and DLC")});
		}
		// a 3DS game's update or DLC installed from a CIA, which can keep it from starting (#80); a Wii U
		// game's installed in mlc01, which only FTP took out before (#58)
		bool installedUpdate = false, installedDlc = false;
		if (IsWiiU() && m_status.coreReady && g.entry.game.titleId)
			ps5emu::InstalledAddOns(g.entry.game.titleId, installedUpdate, installedDlc);
		if ((Is3ds() && (g.entry.game.hasUpdate || g.entry.game.dlcCount > 0)) || installedUpdate || installedDlc)
			m_menu.items.push_back({"removeaddons", Tr("Remove its update or DLC")});
		m_menu.items.push_back({"favourite", g.entry.favourite ? Tr("Not a favourite") : Tr("Favourite")});
		// tr: the game menu: named groups of games the player makes (Couch co-op, say), shown on the Library's filter row
		m_menu.items.push_back({"collections", Tr("Collections")});
		// tr: the game menu: a game left out of the Library's list (for demos and clutter), or put back
		m_menu.items.push_back({"hide", g.entry.hidden ? Tr("Show in the Library") : Tr("Hide from the Library")});
		if (!IsRetro() && ps5forwarders::HasTile(g.entry.game.path.string()))
			m_menu.items.push_back({"untile", Tr("Remove from home screen")});
		else if (!IsRetro())
			m_menu.items.push_back({"tile", Tr("Add to home screen")});
		m_feedback.Play(ui::Cue::Sheet);
	}

	void Shell::OpenCollections(int game)
	{
		const int side = SideIndex();
		if (game < 0)
		{
			// browsing: All, then the collections this side's games are in
			const std::vector<std::string> names = LibraryCollections();
			std::vector<std::string> choices{TrC("filter", "All")};
			choices.insert(choices.end(), names.begin(), names.end());
			const auto at = std::find(names.begin(), names.end(), m_libraryCollection[side]);
			OpenPicker(TrC("tab", "Library"), Tr("Collections"), choices, at != names.end() ? 1 + (int)(at - names.begin()) : 0,
				[this, names](int choice) { ShowCollection(choice > 0 ? names[choice - 1] : std::string()); });
			return;
		}
		// a game's: New collection, then every collection there is, a check on the ones it is in
		const ps5catalog::System catalog = CatalogSide();
		const uint64_t title = m_games[game].entry.game.titleId;
		const std::vector<std::string> names = ps5catalog::Collections();
		const ps5catalog::Entry* stored = ps5catalog::Find(catalog, title);
		// tr: the first choice of a game's Collections: a collection named with the keyboard, the game put in it
		std::vector<std::string> choices{Tr("New collection")};
		for (const std::string& name : names)
			choices.push_back((stored && ps5collections::Matches(*stored, name) ? "✓ " : "") + name);
		auto set = [this, catalog, title](const std::string& name, bool member) {
			if (!ps5catalog::SetCollection(catalog, title, name, member))
			{
				// tr: a game's collection could not be written to the console's storage
				Toast(Tr("Could not save the collection"));
				return;
			}
			if (const ps5catalog::Entry* now = ps5catalog::Find(catalog, title))
				for (Game& item : m_games)
					if (item.entry.game.titleId == title)
						ps5collections::SyncMembership(item.entry, *now);
			LibraryRefresh();
		};
		OpenPicker(m_games[game].entry.game.ShownName(), Tr("Collections"), choices, -1, [this, catalog, title, names, set](int choice) {
			if (choice == 0)
			{
				OpenNameKeyboard(Tr("New collection"), "", 48, [set](const std::string& name) {
					if (!name.empty())
						set(name, true);
				});
				return;
			}
			const ps5catalog::Entry* entry = ps5catalog::Find(catalog, title);
			const std::string& name = names[choice - 1];
			set(name, !(entry && ps5collections::Matches(*entry, name)));
		});
	}

	void Shell::OpenNameKeyboard(const std::string& title, const std::string& text, size_t limit, std::function<void(const std::string&)> done)
	{
		OpenKeyboard();
		m_keyboard.naming = true;
		m_keyboard.title = title;
		m_keyboard.text = text;
		m_keyboard.limit = limit;
		m_keyboard.done = std::move(done);
	}

	void Shell::OpenTextKeyboard(const std::string& title, const std::string& text, size_t limit, bool secret,
		std::function<void(const std::string&)> done)
	{
		OpenNameKeyboard(title, text, limit, std::move(done));
		m_keyboard.raw = true;
		m_keyboard.secret = secret;
		m_keyboard.secretShown = false;
		m_keyboard.page = ps5keyboard::FirstPage(ps5lang::Current(), true); // an address, a user name, a password
	}

	void Shell::OpenKeyboard()
	{
		m_keyboard.naming = false;
		m_keyboard.raw = false;
		m_keyboard.secret = false;
		m_keyboard.shift = false;
		m_keyboard.page = ps5keyboard::FirstPage(ps5lang::Current(), false);
		m_keyboard.done = nullptr;
		m_keyboard.open = true;
		m_keyboard.row = 1;
		m_keyboard.column = 0;
		m_keyboard.at = m_now;
		m_feedback.Play(ui::Cue::Sheet);
	}

	bool Shell::OverlayUpdate(const ui::Press& press)
	{
		const Button b = press.button;
		if (m_unpack.open)
		{
			// Circle stops it, and what it unpacked goes
			if (b == Button::Circle && !m_unpack.progress.cancel)
			{
				m_unpack.progress.cancel = true;
				m_feedback.Play(ui::Cue::Back);
			}
			return true;
		}
		if (m_reorganize.open)
		{
			// the one folder (app/folders.h): Move them, Keep as they are, Not now; once it could not, OK
			const int choices = m_reorganize.restartAt >= 0 ? 0 : m_reorganize.message.empty() ? 3 : 1;
			if ((b == Button::Left || b == Button::Right) && choices > 1)
			{
				const int next = m_reorganize.choice + (b == Button::Right ? 1 : -1);
				if (next < 0 || next >= choices)
					m_feedback.Play(ui::Cue::Edge);
				else
				{
					m_reorganize.choice = next;
					m_feedback.Play(ui::Cue::Focus);
				}
			}
			else if (choices > 0 && (b == Button::Circle || (b == Button::Cross && (m_reorganize.choice == 2 || choices == 1))))
			{
				// Not now: asked again in a week, and Settings > Game files > One folder has it meanwhile
				if (choices == 3)
				{
					m_settings.ui.reorganizeAsked = Today();
					SaveSettings();
					ps5log::Line("[folders] put off: asked again in a week");
				}
				m_reorganize.open = false;
				m_feedback.Play(b == Button::Circle ? ui::Cue::Back : ui::Cue::Select);
			}
			else if (b == Button::Cross && choices == 3)
			{
				// Move them: made as the app starts again; Keep as they are: written down at the next start, which then
				// uses every folder where it is
				const bool move = m_reorganize.choice == 0;
				if (ps5folders::Ask(ps5paths::Root(), move ? ps5folders::Request::Move : ps5folders::Request::Keep))
				{
					ps5log::Line("[folders] {}", move ? "Move them: the folders move as the app starts again" : "Keep as they are: from the next start");
					if (move)
						m_reorganize.restartAt = m_now; // once a frame has said so (Frame)
					else
					{
						m_reorganize.open = false;
						Toast(Tr("Your folders stay as they are"));
					}
				}
				else
					m_reorganize.message = TrF("Playtendeux cannot write to {0}. Is the HEN loaded?", ps5paths::Root());
				m_feedback.Play(ui::Cue::Select);
			}
			return true;
		}
		if (m_update.open)
		{
			const auto status = ps5update::GetStatus();
			using State = ps5update::Status::State;
			// Ready: Restart now, and Later too once the PS5 would not start the app again (its message)
			const int choices = m_update.restartAt >= 0 ? 0 :
				status.state == State::Available		? 3 :
				status.state == State::Ready			? (status.message.empty() ? 1 : 2) :
				status.state == State::Failed			? 1 :
														  0;
			if ((b == Button::Left || b == Button::Right) && choices > 1)
			{
				m_update.choice = (m_update.choice + (b == Button::Right ? 1 : choices - 1)) % choices;
				m_feedback.Play(ui::Cue::Focus);
			}
			else if (b == Button::Circle && m_update.restartAt < 0)
			{
				// a download stops (the release is offered again later); anything else is put off
				if (!ps5update::Cancel())
					ps5update::Dismiss();
				m_feedback.Play(ui::Cue::Back);
			}
			else if (b == Button::Cross && choices > 0)
			{
				// Available: Update now, Later, Skip this version; Ready: Restart now (Later); Failed: OK
				if (status.state == State::Available && m_update.choice == 0)
					ps5update::Install();
				else if (status.state == State::Available && m_update.choice == 2)
				{
					m_settings.ui.skipVersion = ps5update::Readable(status.latest);
					SaveSettings();
					ps5log::Line("[update] {} skipped: not offered at start", m_settings.ui.skipVersion);
					ps5update::Dismiss();
				}
				else if (status.state == State::Ready && m_update.choice == 0)
					m_update.restartAt = m_now; // once a frame has said so (Frame)
				else
					ps5update::Dismiss();
				m_update.choice = 0;
				m_feedback.Play(ui::Cue::Select);
			}
			return true;
		}
		if (m_picker.open)
		{
			const int count = (int)m_picker.options.size();
			if (b == Button::Circle)
			{
				m_picker.open = false;
				m_feedback.Play(ui::Cue::Back);
			}
			else if (b == Button::Cross)
			{
				m_picker.open = false;
				m_feedback.Play(ui::Cue::Select);
				auto choose = m_picker.choose;
				choose(m_picker.selected);
			}
			else if (b == Button::Up || b == Button::Down)
			{
				const int next = m_picker.selected + (b == Button::Down ? 1 : -1);
				if (next < 0 || next >= count)
					m_feedback.Play(ui::Cue::Edge, press.repeat);
				else
				{
					m_picker.selected = next;
					m_feedback.Play(ui::Cue::Focus);
				}
			}
			else if (b == Button::L2 || b == Button::R2 || b == Button::L1 || b == Button::R1)
			{
				m_picker.selected = std::clamp(m_picker.selected + (b == Button::R2 || b == Button::R1 ? 6 : -6), 0, count - 1);
				m_feedback.Play(ui::Cue::Focus);
			}
			return true;
		}
		if (m_help.open)
		{
			if (b == Button::Circle || b == Button::Cross || b == Button::Triangle)
			{
				m_help.open = false;
				m_feedback.Play(ui::Cue::Back);
			}
			return true;
		}
		if (m_keyboard.open)
		{
			const std::vector<ps5keyboard::Page>& pages = KeyboardPages();
			m_keyboard.page = std::clamp(m_keyboard.page, 0, (int)pages.size() - 1);
			const ps5keyboard::Page& page = pages[m_keyboard.page];
			// the page's rows, then Shift, Space, Delete and Done
			const int actionRow = (int)page.rows.size();
			auto rowLength = [&page, actionRow](int row) { return row < actionRow ? (int)page.rows[row].size() : 4; };
			// what was typed, its spaces at the ends left out, to the one who asked (who may open the
			// keyboard again for the next field: the call is made from a copy)
			auto finish = [this] {
				m_keyboard.open = false;
				if (m_keyboard.naming && m_keyboard.done)
				{
					const std::string& text = m_keyboard.text;
					const size_t first = text.find_first_not_of(' '), last = text.find_last_not_of(' ');
					const std::string typed = m_keyboard.raw ? text : first == std::string::npos ? std::string() : text.substr(first, last - first + 1);
					auto done = std::move(m_keyboard.done);
					m_keyboard.done = nullptr;
					done(typed);
				}
			};
			if (b == Button::Square && m_keyboard.secret)
			{
				// what was typed in the open, to check it, until pressed again
				m_keyboard.secretShown = !m_keyboard.secretShown;
				m_feedback.Play(ui::Cue::Toggle);
				return true;
			}
			switch (b)
			{
			case Button::R1:
			case Button::L1:
			{
				// the next page, or the one before; the focus where it was, on the keys Shift and the
				// others stay under
				const int count = (int)pages.size();
				m_keyboard.page = (m_keyboard.page + (b == Button::R1 ? 1 : count - 1)) % count;
				const ps5keyboard::Page& next = pages[m_keyboard.page];
				const int rows = (int)next.rows.size();
				m_keyboard.row = m_keyboard.row >= actionRow ? rows : std::min(m_keyboard.row, rows - 1);
				const int length = m_keyboard.row < rows ? (int)next.rows[m_keyboard.row].size() : 4;
				m_keyboard.column = std::min(m_keyboard.column, length - 1);
				m_feedback.Play(ui::Cue::Focus);
				break;
			}
			case Button::Up:
			case Button::Down:
			{
				const int row = m_keyboard.row + (b == Button::Down ? 1 : -1);
				if (row < 0 || row > actionRow)
					m_feedback.Play(ui::Cue::Edge, press.repeat);
				else
				{
					m_keyboard.row = row;
					m_keyboard.column = std::min(m_keyboard.column, rowLength(row) - 1);
					m_feedback.Play(ui::Cue::Focus);
				}
				break;
			}
			case Button::Left:
			case Button::Right:
			{
				const int length = rowLength(m_keyboard.row);
				m_keyboard.column = (m_keyboard.column + (b == Button::Right ? 1 : length - 1)) % length;
				m_feedback.Play(ui::Cue::Focus);
				break;
			}
			case Button::Cross:
			{
				std::string& text = m_keyboard.naming ? m_keyboard.text : m_search;
				// a name's limit is in characters, however many bytes they take
				auto fits = [this](const std::string& typed) { return !m_keyboard.naming || ps5keyboard::Length(typed) <= m_keyboard.limit; };
				const bool last = m_keyboard.row == actionRow;
				if (!last)
				{
					// a key types what it shows; some change the character before (a kana's marks, a
					// Korean syllable, a Vietnamese tone), and one that changes nothing says so
					const std::string typed =
						ps5keyboard::Typed(text, page, page.rows[m_keyboard.row][m_keyboard.column], m_keyboard.shift);
					if (typed == text || !fits(typed))
					{
						m_feedback.Play(ui::Cue::Denied);
						break;
					}
					text = typed;
				}
				else if (m_keyboard.column == 0)
					m_keyboard.shift = !m_keyboard.shift;
				else if (m_keyboard.column == 1)
				{
					if (!fits(text + ' '))
					{
						m_feedback.Play(ui::Cue::Denied);
						break;
					}
					text += ' ';
				}
				else if (m_keyboard.column == 2)
					text = ps5keyboard::Deleted(text);
				else
					finish();
				m_feedback.Play(ui::Cue::Select);
				if (!m_keyboard.naming)
					LibraryRefresh();
				break;
			}
			case Button::Square:
			{
				std::string& text = m_keyboard.naming ? m_keyboard.text : m_search;
				text = ps5keyboard::Deleted(text);
				m_feedback.Play(ui::Cue::Back);
				if (!m_keyboard.naming)
					LibraryRefresh();
				break;
			}
			case Button::Triangle:
				// Shift, as on the in-game keyboards: capitals and the second symbols until pressed again
				m_keyboard.shift = !m_keyboard.shift;
				m_feedback.Play(ui::Cue::Toggle);
				break;
			case Button::Options:
				// Done, as the hints have it: a name is kept
				finish();
				m_feedback.Play(ui::Cue::Select);
				break;
			case Button::Circle:
			{
				// deletes, as on the in-game keyboards; with nothing left, a fresh press closes the
				// keyboard (a name is left as it was), a held one stops at empty
				std::string& text = m_keyboard.naming ? m_keyboard.text : m_search;
				if (!text.empty())
				{
					text = ps5keyboard::Deleted(text);
					m_feedback.Play(ui::Cue::Back);
					if (!m_keyboard.naming)
						LibraryRefresh();
				}
				else if (!press.repeat)
				{
					m_keyboard.open = false;
					m_feedback.Play(ui::Cue::Back);
				}
				break;
			}
			default: break;
			}
			return true;
		}
		if (m_menu.open)
		{
			const int count = (int)m_menu.items.size();
			if (b == Button::Circle || b == Button::Options)
			{
				m_menu.open = false;
				m_feedback.Play(ui::Cue::Back);
			}
			else if (b == Button::Up || b == Button::Down)
			{
				const int next = m_menu.selected + (b == Button::Down ? 1 : -1);
				if (next < 0 || next >= count)
					m_feedback.Play(ui::Cue::Edge, press.repeat);
				else
				{
					m_menu.selected = next;
					m_feedback.Play(ui::Cue::Focus);
				}
			}
			else if (b == Button::Cross)
			{
				m_menu.open = false;
				const std::string id = m_menu.items[m_menu.selected].first;
				const int game = m_menu.game;
				Game& g = m_games[game];
				if (id == "play")
					Launch(game);
				else if (id == "resume")
					Launch(game, true);
				else if (id == "hub")
				{
					m_feedback.Play(ui::Cue::Select);
					HubOpen(game, m_screen);
				}
				else if (id == "packs")
				{
					m_feedback.Play(ui::Cue::Select);
					PacksOpen(game, m_screen);
				}
				else if (id == "updates") // that game's alone (6.12)
					UpdatesOpen(g.entry.game.titleId, m_screen);
				else if (id == "mods")
					AddMods(g.entry.game.titleId, g.entry.game.name);
				else if (id == "tile")
					AddTile(g);
				else if (id == "untile")
					RemoveTile(g);
				else if (id == "removeaddons")
				{
					// which of them: the picker is the confirmation, and Circle leaves both. A Wii U game's are
					// those installed in mlc01, not those Cemu reads in the games folder
					const bool wiiu = IsWiiU();
					bool update = g.entry.game.hasUpdate, dlc = g.entry.game.dlcCount > 0;
					if (wiiu)
						ps5emu::InstalledAddOns(g.entry.game.titleId, update, dlc);
					std::vector<std::string> options;
					std::vector<std::pair<bool, bool>> choices;
					if (update)
					{
						options.push_back(Tr("The update"));
						choices.push_back({true, false});
					}
					if (dlc)
					{
						options.push_back(Tr("The DLC"));
						choices.push_back({false, true});
					}
					if (update && dlc)
					{
						options.push_back(Tr("The update and the DLC"));
						choices.push_back({true, true});
					}
					const uint64_t titleId = g.entry.game.titleId;
					OpenPicker(g.entry.game.ShownName(), Tr("Remove its update or DLC"), options, -1, [this, titleId, choices, wiiu](int choice) {
						std::string error;
						const auto& [update, dlc] = choices[choice];
						if (wiiu ? ps5emu::RemoveInstalled(titleId, update, dlc, error) : ps5azahar::RemoveInstalled(titleId, update, dlc, error))
						{
							if (wiiu)
								// tr: after a Wii U game's update or DLC is removed: Updates and DLC (the game's Options) installs it again
								Toast(Tr("Removed. Reinstall it from Updates and DLC."));
							else
								Toast(Tr("Removed. Reinstall it with Install a CIA file."));
						}
						else
						{
							// tr: {0} is the system's reason, as it gives it
							const std::string why = TrF("Some files could not be removed: {0}", error);
							OpenHelp(Tr("Remove its update or DLC"), why);
						}
						LookForGames();
					});
				}
				else if (id == "settings")
				{
					m_feedback.Play(ui::Cue::Select);
					GameSettingsOpen(game);
				}
				else if (id == "saves")
				{
					// its game settings, on their Saves page (6.15)
					m_feedback.Play(ui::Cue::Select);
					GameSettingsOpen(game);
					if (InGameSettings())
						m_page = "gamesaves";
				}
				else if (id == "collections")
					OpenCollections(game);
				else if (id == "favourite")
				{
					g.entry.favourite = !g.entry.favourite;
					ps5catalog::SetFavourite(CatalogSide(), g.entry.game.titleId, g.entry.favourite);
					ps5catalog::Save();
					m_feedback.Play(ui::Cue::Toggle);
					Toast(g.entry.favourite ? Tr("Added to Favourites") : Tr("Removed from Favourites"));
					LibraryRefresh();
				}
				else if (id == "hide")
				{
					g.entry.hidden = !g.entry.hidden;
					ps5catalog::SetHidden(CatalogSide(), g.entry.game.titleId, g.entry.hidden);
					ps5catalog::Save();
					m_feedback.Play(ui::Cue::Toggle);
					// where it is found again: the Hidden filter only while the filters' row is shown (Settings > Launcher)
					if (!g.entry.hidden)
						Toast(Tr("Show in the Library"));
					else if (m_settings.ui.libraryFilters)
						Toast(Tr("Hidden. Find it with the Hidden filter or Search."));
					else
						// tr: a game just hidden from the Library while its filters' row is off: Search still lists it
						Toast(Tr("Hidden. Find it with Search."));
					LibraryRefresh();
				}
			}
			return true;
		}
		return false;
	}

	void Shell::DrawOverlays(Canvas& canvas)
	{
		// toasts, top right
		std::erase_if(m_toasts, [this](const ToastItem& toast) { return m_now - toast.at > 3.6; });
		float ty = 124;
		for (const ToastItem& toast : m_toasts)
		{
			const float age = (float)(m_now - toast.at);
			const float alpha = std::min({1.0f, age / 0.2f, (3.6f - age) / 0.4f}) * (1 - LaunchShown());
			const ui::TextStyle style = Style(kLabelStyle);
			const ui::TextBlock text = m_fonts.Layout(style, toast.text, 760, 2);
			const Box box{1920 - kSafeX - text.width - 56, ty, text.width + 56, text.height + 32};
			canvas.PushAlpha(std::max(0.0f, alpha));
			canvas.PushOffset(0, (1 - std::min(1.0f, age / 0.25f)) * -12);
			DrawSheet(canvas, box, alpha);
			canvas.Rect({box.x + 18, box.CentreY() - 5, 10, 10}, 5, Accent());
			canvas.Text(text, box.x + 38, box.y + 16, kText);
			canvas.PopOffset();
			canvas.PopAlpha();
			ty += box.h + 12;
		}

		auto appear = [this](double at) { return m_settings.ui.reduceMotion ? std::min(1.0f, (float)((m_now - at) / kReducedSeconds)) :
																			ui::ease::CubicOut((float)((m_now - at) / 0.3)); };
		if (m_picker.open)
		{
			const float a = appear(m_picker.at);
			Scrim(canvas, 0.7f * a);
			const int count = (int)m_picker.options.size(), visible = std::min(count, 8);
			const float rowH = 64;
			// wider, to 900, for a longer language's options (the one in use has a check and "In use" after it)
			float widest = 0;
			for (const std::string& option : m_picker.options)
				widest = std::max(widest, m_fonts.Width(Style(kBodyStyle), option));
			const float inUseWidth = m_fonts.Width(Style(kCaptionStyle), Tr("In use"));
			const float sheetWidth = std::clamp(widest + 40 + 20 + 20 + 56 + std::min(160.0f, inUseWidth) + 40, 620.0f, 900.0f);
			const Box sheet{1920 - kSafeX - sheetWidth, 540 - (visible * rowH + 170) / 2, sheetWidth, visible * rowH + 170};
			canvas.PushAlpha(a);
			canvas.PushOffset((1 - a) * 40, 0);
			DrawSheet(canvas, sheet, a);
			canvas.Text(Style(kOverlineStyle), sheet.x + 36, sheet.y + 34, m_picker.kicker, Kicker());
			canvas.Text(Style(kHeadingStyle), sheet.x + 36, sheet.y + 60, m_picker.title, kText, sheet.w - 72, 1);
			const int first = std::clamp(m_picker.selected - visible / 2, 0, std::max(0, count - visible));
			m_picker.scroll.target = (float)first;
			m_picker.scroll.omega = kScrollOmega;
			m_picker.scroll.Update(m_dt);
			const Box list{sheet.x + 20, sheet.y + 124, sheet.w - 40, visible * rowH};
			canvas.PushClip(list);
			for (int i = 0; i < count; i++)
			{
				const Box row{list.x, list.y + (i - m_picker.scroll.value) * rowH, list.w, rowH - 6};
				if (row.Bottom() < list.y || row.y > list.Bottom())
					continue;
				const bool focused = i == m_picker.selected;
				if (focused)
					canvas.Rect(row, 14, Surface2());
				Target(row, 14, focused, [this, i] { m_picker.selected = i; });
				// the option, and on the one in use a check and "In use" (at most 160 wide) after it
				float labelWidth = row.w - 180;
				if (i == m_picker.active)
				{
					canvas.Draw(Icon::Check, {row.Right() - 46, row.CentreY() - 13, 26, 26}, Accent());
					const ui::TextBlock inUse = canvas.Text(Style(kCaptionStyle), row.Right() - 216, row.CentreY() - 13, Tr("In use"), Secondary(), 160, 1,
						ui::Align::Right);
					labelWidth = std::min(labelWidth, row.w - 20 - 56 - inUse.width - 20);
				}
				canvas.Text(Style(kBodyStyle), row.x + 20, row.CentreY() - 19, m_picker.options[i], focused ? kText : Secondary(), labelWidth, 1);
			}
			canvas.PopClip();
			canvas.PopOffset();
			canvas.PopAlpha();
		}
		if (m_help.open)
		{
			const float a = appear(m_help.at);
			Scrim(canvas, 0.75f * a);
			const ui::TextBlock body = m_fonts.Layout(Style(kBodyStyle), m_help.text, 820, 14);
			const ui::TextBlock title = m_fonts.Layout(Style(kHeadingStyle), m_help.title, 820, 2);
			const float h = 48 + title.height + 20 + body.height + 48;
			const Box sheet{960 - 450, 540 - h / 2, 900, h};
			canvas.PushAlpha(a);
			canvas.PushOffset(0, (1 - a) * 30);
			DrawSheet(canvas, sheet, a);
			canvas.Text(title, sheet.x + 40, sheet.y + 48, kText);
			canvas.Text(body, sheet.x + 40, sheet.y + 48 + title.height + 20, Secondary());
			canvas.PopOffset();
			canvas.PopAlpha();
		}
		if (m_menu.open && m_menu.game >= 0 && m_menu.game < (int)m_games.size())
		{
			const float a = appear(m_menu.at);
			Scrim(canvas, 0.6f * a);
			const int count = (int)m_menu.items.size();
			// rows of 66, closer when that many would reach the button hints (a Wii U game's eleven): the
			// sheet ends 24 above them
			const float rowsRoom = 1080 - kHintsBottom - 30 - 24 - 150 - 150;
			const float rowH = std::min(66.0f, rowsRoom / (float)std::max(count, 1));
			const Box sheet{1920 - kSafeX - 560, 150, 560, 150 + count * rowH};
			canvas.PushAlpha(a);
			canvas.PushOffset((1 - a) * 40, 0);
			DrawSheet(canvas, sheet, a);
			Game& game = m_games[m_menu.game];
			Badge(canvas, sheet.x + 36, sheet.y + 32, m_side);
			canvas.Text(Style(kHeadingStyle), sheet.x + 36, sheet.y + 78, game.shown, kText, sheet.w - 72, 1);
			// an item with no icon here gets More: map::at threw for one (Remove its update or DLC) and ended the app
			static const std::map<std::string, Icon> kIcons = {{"play", Icon::Play}, {"hub", Icon::ChevronRight}, {"settings", Icon::Sparkle},
				{"saves", Icon::Save}, {"packs", Icon::Gear}, {"mods", Icon::Usb}, {"updates", Icon::Download}, {"removeaddons", Icon::Dash},
				{"favourite", Icon::Star}, {"hide", Icon::Dash}, {"tile", Icon::Home}, {"untile", Icon::Home}, {"resume", Icon::Play}};
			for (int i = 0; i < count; i++)
			{
				const Box row{sheet.x + 20, sheet.y + 136 + i * rowH, sheet.w - 40, rowH - 6};
				const bool focused = i == m_menu.selected;
				if (focused)
					canvas.Rect(row, 14, Surface2());
				Target(row, 14, focused, [this, i] { m_menu.selected = i; });
				const auto icon = kIcons.find(m_menu.items[i].first);
				canvas.Draw(icon != kIcons.end() ? icon->second : Icon::More, {row.x + 18, row.CentreY() - 14, 28, 28}, focused ? kText : Secondary());
				canvas.Text(Style(kBodyStyle), row.x + 62, row.CentreY() - 19, m_menu.items[i].second, focused ? kText : Secondary());
				if (focused)
					DrawLens(canvas, row, 14);
			}
			canvas.PopOffset();
			canvas.PopAlpha();
		}
		if (m_keyboard.open)
		{
			const float a = appear(m_keyboard.at);
			const std::vector<ps5keyboard::Page>& pages = KeyboardPages();
			const int pageIndex = std::clamp(m_keyboard.page, 0, (int)pages.size() - 1);
			const ps5keyboard::Page& page = pages[pageIndex];
			// as tall as the language's tallest page, its keys as wide as its longest row lets ten keys'
			// width hold them: the sheet stays as it is from page to page
			const float keyH = 56, gap = 10, tenKeys = 92 * 10 + gap * 9;
			const int tallest = ps5keyboard::MostRows(ps5lang::Current());
			const int longest = std::max(10, ps5keyboard::MostKeys(ps5lang::Current()));
			const float keyW = std::floor((tenKeys - gap * (longest - 1)) / longest);
			const float height = 86 + (tallest + 1) * (keyH + gap) + 4;
			// (over the hints' row no longer: what its buttons do shows under it)
			const Box sheet{960 - 560, 1080 - kHintsBottom - 30 - 24 - height, 1120, height};
			canvas.PushAlpha(a);
			canvas.PushOffset(0, (1 - a) * 60);
			DrawSheet(canvas, sheet, a);
			std::string typed = m_keyboard.naming ? m_keyboard.text : m_search;
			if (m_keyboard.secret && !m_keyboard.secretShown)
			{
				// a password: a dot for each character
				std::string dots;
				for (size_t i = 0; i < ps5keyboard::Length(typed); i++)
					dots += "•";
				typed = dots;
			}
			const std::string empty = m_keyboard.naming ? m_keyboard.title : std::string(Tr("Search"));
			canvas.Draw(m_keyboard.naming ? Icon::Sparkle : Icon::Search, {sheet.x + 36, sheet.y + 30, 30, 30}, Secondary());
			canvas.Text(Style(kHeadingStyle), sheet.x + 80, sheet.y + 26, typed.empty() ? empty : typed + "_", typed.empty() ? Tertiary() : kText,
				sheet.w - 120 - (m_keyboard.raw ? 260 : 0), 1);
			// the page R1 goes to, by the letters it has ("abc", "äöü", "абв", "#+=")
			canvas.Text(Style({24, ui::Weight::Medium, 1.0f}), sheet.Right() - 40 - 240, sheet.y + 34,
				TrF("L1 R1: {0}", pages[(pageIndex + 1) % pages.size()].label), Secondary(), 240, 1, ui::Align::Right);
			const int actionRow = (int)page.rows.size();
			for (int row = 0; row <= actionRow; row++)
			{
				const bool last = row == actionRow;
				const int length = last ? 4 : (int)page.rows[row].size();
				// the last row as wide as ten keys, under the tallest page's rows: Shift 2 keys, Space 4,
				// Delete 2, Done 2
				const float widths[4] = {92 * 2 + gap, 92 * 4 + gap * 3, 92 * 2 + gap, 92 * 2 + gap};
				float total = 0;
				for (int k = 0; k < length; k++)
					total += (last ? widths[k] : keyW) + (k ? gap : 0);
				float x = sheet.CentreX() - total / 2;
				const float y = sheet.y + 86 + (last ? tallest : row) * (keyH + gap);
				for (int k = 0; k < length; k++)
				{
					const float w = last ? widths[k] : keyW;
					const Box key{x, y, w, keyH};
					const bool focused = m_keyboard.row == row && m_keyboard.column == k;
					const bool lit = last && k == 0 && m_keyboard.shift; // Shift held on
					canvas.Rect(key, 12, focused ? kText : lit ? Accent() : Surface2());
					Target(key, 12, focused, [this, row, k] { m_keyboard.row = row, m_keyboard.column = k; });
					// tr: the on-screen keyboard's keys
					const std::string label = !last ? ps5keyboard::Label(page.rows[row][k], m_keyboard.shift) :
						k == 0 ? std::string(m_keyboard.shift ? Tr("Shift: on") : Tr("Shift")) : k == 1 ? Tr("Space") : k == 2 ? Tr("Delete") : Tr("Done");
					canvas.Text(Style({26, ui::Weight::Medium, 1.0f}), key.x + 8, key.CentreY() - 15, label, focused ? kInk1 : kText, key.w - 16, 1,
						ui::Align::Centre);
					x += w + gap;
				}
			}
			canvas.PopOffset();
			canvas.PopAlpha();
		}
		if (m_update.open)
		{
			const float a = appear(m_update.at);
			Scrim(canvas, 0.8f * a);
			using State = ps5update::Status::State;
			const auto status = ps5update::GetStatus();
			const std::string next = ps5update::Readable(status.latest), mine = ps5update::Readable(PS5CEMU_VERSION);
			std::string title, text;
			float done = -1;
			std::vector<std::string> choices;
			switch (status.state)
			{
			case State::Available:
				title = TrF("Playtendeux {0} is out", next);
				text = TrF("You have {0}. Download and install it now? Your games, saves and settings are kept.", mine);
				choices = {Tr("Update now"), Tr("Later"), Tr("Skip this version")};
				break;
			case State::Downloading:
				title = TrF("Updating to {0}", next);
				text = status.total ? TrF("Downloading: {0} of {1} MB", status.received >> 20, status.total >> 20) : Tr("Downloading…");
				done = status.total ? (float)status.received / (float)status.total : 0.0f;
				break;
			case State::Verifying:
				title = TrF("Updating to {0}", next);
				text = Tr("Checking the download");
				done = 1;
				break;
			case State::Installing:
				title = TrF("Updating to {0}", next);
				text = Tr("Installing");
				done = 1;
				break;
			case State::Ready:
				title = TrF("{0} is installed", next);
				if (m_update.restartAt >= 0)
					text = Tr("Restarting Playtendeux…");
				else if (!status.message.empty())
				{
					text = status.message; // the PS5 did not start it again
					choices = {Tr("Restart now"), Tr("Later")};
				}
				else
				{
					text = Tr("Playtendeux will restart to finish the update.");
					choices = {Tr("Restart now")};
				}
				break;
			case State::Failed:
				title = Tr("The update did not finish");
				text = status.message + "\n" + TrF("Playtendeux is still {0}.", mine);
				choices = {Tr("OK")};
				break;
			default: title = Tr("Checking for updates"); break;
			}
			const Box sheet{960 - 520, 300, 1040, 440};
			canvas.PushAlpha(a);
			canvas.PushOffset(0, (1 - a) * 40);
			DrawSheet(canvas, sheet, a);
			canvas.Text(Style(kOverlineStyle), sheet.x + 48, sheet.y + 44, Tr("Playtendeux update"), Kicker(), sheet.w - 96, 1);
			canvas.Text(Style(kTitleStyle), sheet.x + 48, sheet.y + 72, title, kText, sheet.w - 96, 1);
			ui::TextStyle body = Style(kBodyStyle);
			body.tabular = true;
			canvas.Text(body, sheet.x + 48, sheet.y + 140, text, Secondary(), sheet.w - 96, 3);
			if (done >= 0)
			{
				const Box bar{sheet.x + 48, sheet.y + 260, sheet.w - 96, 12};
				canvas.Rect(bar, 6, Wash(0.14f));
				canvas.Rect({bar.x, bar.y, bar.w * std::clamp(done, 0.0f, 1.0f), bar.h}, 6, Accent());
			}
			m_update.choice = std::min<int>(m_update.choice, std::max<int>(0, (int)choices.size() - 1));
			float x = sheet.x + 48;
			for (int i = 0; i < (int)choices.size(); i++)
			{
				const Box b = PillButton(canvas, x, sheet.Bottom() - 48 - 72, choices[i], i == 0, i == m_update.choice);
				Target(b, b.h / 2, i == m_update.choice, [this, i] { m_update.choice = i; });
				x += b.w + 20;
			}
			DrawFocusRing(canvas);
			if (!choices.empty())
				DrawHints(canvas, choices.size() > 1 ? std::vector<Hint>{{Icon::LeftRight, Tr("Choose")}, {Icon::Cross, Tr("Select")}, {Icon::Circle, Tr("Later")}} :
													   std::vector<Hint>{{Icon::Cross, status.state == State::Failed ? Tr("OK") : Tr("Restart")}});
			else if (status.state == State::Downloading || status.state == State::Verifying)
				DrawHints(canvas, {{Icon::Circle, Tr("Cancel")}}); // (a download that stalls fails by itself too)
			canvas.PopOffset();
			canvas.PopAlpha();
		}

		// the one folder, offered to an install from before (app/folders.h)
		if (m_reorganize.open)
		{
			const float a = appear(m_reorganize.at);
			Scrim(canvas, 0.8f * a);
			const bool restarting = m_reorganize.restartAt >= 0;
			const std::string text = restarting					 ? std::string(Tr("Restarting Playtendeux…")) :
				!m_reorganize.message.empty() ? m_reorganize.message :
												// tr: {0} is the data folder (/data/playtendeux); {1} names the systems whose files move: "Wii U, Nintendo 3DS, Super Nintendo"
												TrF("Everything goes in {0}: your games in roms, saves in saves, mods in mods, BIOS and keys in system, a folder for each console, and each emulator's own files in cores. {1} move. Nothing is copied or deleted, games you keep elsewhere stay where they are, and so do folders other apps use. Playtendeux restarts to do it.",
													ps5paths::Root(),
													// tr: the one folder's sheet, what moves when no system's files do: "Playtendeux's own files move."
													FolderSystems(m_folders).empty() ? std::string(Tr("Playtendeux's own files")) : FolderSystems(m_folders));
			std::vector<std::string> choices;
			if (!restarting)
				choices = m_reorganize.message.empty() ? std::vector<std::string>{Tr("Move them"), Tr("Keep as they are"), Tr("Not now")} :
														 std::vector<std::string>{Tr("OK")};
			const Box sheet{960 - 520, 250, 1040, 540};
			canvas.PushAlpha(a);
			canvas.PushOffset(0, (1 - a) * 40);
			DrawSheet(canvas, sheet, a);
			canvas.Text(Style(kOverlineStyle), sheet.x + 48, sheet.y + 44, Tr("Game files"), Kicker(), sheet.w - 96, 1);
			canvas.Text(Style(kTitleStyle), sheet.x + 48, sheet.y + 72, Tr("Everything in one folder"), kText, sheet.w - 96, 1);
			canvas.Text(Style(kBodyStyle), sheet.x + 48, sheet.y + 140, text, Secondary(), sheet.w - 96, 8);
			m_reorganize.choice = std::min<int>(m_reorganize.choice, std::max<int>(0, (int)choices.size() - 1));
			float x = sheet.x + 48;
			for (int i = 0; i < (int)choices.size(); i++)
			{
				const Box b = PillButton(canvas, x, sheet.Bottom() - 48 - 72, choices[i], i == 0, i == m_reorganize.choice);
				Target(b, b.h / 2, i == m_reorganize.choice, [this, i] { m_reorganize.choice = i; });
				x += b.w + 20;
			}
			DrawFocusRing(canvas);
			if (choices.size() > 1)
				DrawHints(canvas, {{Icon::LeftRight, Tr("Choose")}, {Icon::Cross, Tr("Select")}, {Icon::Circle, Tr("Not now")}});
			else if (!choices.empty())
				DrawHints(canvas, {{Icon::Cross, Tr("OK")}});
			canvas.PopOffset();
			canvas.PopAlpha();
		}

		// a game in an archive being unpacked before it starts, or one on a network share copied: how far it is,
		// and Circle to stop it
		if (UnpackShown())
		{
			const float a = m_unpack.open ? m_now < m_unpack.at ? 0.0f : appear(m_unpack.at) :
											1 - ui::ease::CubicOut((float)((m_now - m_unpack.goneAt) / kSheetOutSeconds));
			Scrim(canvas, 0.8f * a);
			const uint64_t done = m_unpack.progress.done, total = m_unpack.progress.total;
			const bool stopping = m_unpack.progress.cancel;
			const float fraction = total ? std::clamp((float)done / (float)total, 0.0f, 1.0f) : 0.0f;
			const Box sheet{960 - 520, 330, 1040, 360};
			canvas.PushAlpha(a);
			canvas.PushOffset(0, (1 - a) * 40);
			DrawSheet(canvas, sheet, a);
			canvas.Text(Style(kOverlineStyle), sheet.x + 48, sheet.y + 44, Is3ds() ? Tr("Starting the 3DS") : Tr("Getting ready"), Kicker(), sheet.w - 96, 1);
			canvas.Text(Style(kTitleStyle), sheet.x + 48, sheet.y + 72, m_unpack.name, kText, sheet.w - 96, 1);
			canvas.Text(Style(kBodyStyle), sheet.x + 48, sheet.y + 140,
				// tr: under a Switch game's name while it is copied from a network share, the first time it starts
				m_unpack.share ? Tr("Copying the game to the PS5. This only happens once.") :
				// tr: under an archived game's name while it is unpacked, the first time it starts
								 Tr("Unpacking the game. This only happens once."),
				Secondary(), sheet.w - 96, 2);
			const Box bar{sheet.x + 48, sheet.y + 248, sheet.w - 96, 12};
			canvas.Rect(bar, 6, Wash(0.14f));
			canvas.Rect({bar.x, bar.y, bar.w * fraction, bar.h}, 6, Accent());
			ui::TextStyle figures = Style(kBodyStyle);
			figures.tabular = true;
			canvas.Text(figures, bar.x, bar.y + 30, stopping ? std::string(Tr("Stopping…")) :
				total ? TrF("{0} of {1}", SizeWords(done), SizeWords(total)) : std::string(Tr("Looking…")), // a share not heard from yet
				Secondary(), bar.w - 160, 1);
			canvas.Text(figures, bar.Right() - 150, bar.y + 30, ps5lang::Percent((long long)(fraction * 100)), kText, 150, 1, ui::Align::Right);
			if (!stopping)
				DrawHints(canvas, {{Icon::Circle, Tr("Cancel")}});
			canvas.PopOffset();
			canvas.PopAlpha();
		}
	}
}
