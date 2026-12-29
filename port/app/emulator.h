// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PS5Cemu: Cemu's core, started and driven the way its desktop frontend does (src/main.cpp's
// CemuCommonInit, gui/wxgui's CemuApp::OnInit and MainWindow::FileLoad), without wxWidgets.
//
// The launcher includes this header, so it names no Cemu type.

#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace ps5settings
{
	struct Launcher;
}

namespace ps5emu
{
	struct Game
	{
		uint64_t titleId = 0;		 // the base title
		std::string name;			 // from meta.xml
		std::filesystem::path path;	 // what Cemu launches
		uint16_t version = 0;		 // the base's, or the update's when installed
		bool hasUpdate = false;
		uint32_t dlcCount = 0;
		std::string versionName;	 // a Switch game's update's version as the game shows it ("1.2.0"); empty when unknown
		std::string format;			 // WUA, WUD, WUX, folder (code/content/meta) or RPX; 3DS, CIA, 3DSX...; NDS, DSI
		std::string publisher;		 // a 3DS game's, from its SMDH; a DS game's, from its banner
		std::string gameId;			 // the ID on its box, GameTDB's (boxart.h): ALZE01 (Wii U), AREE (3DS), AMCE (DS), AHNXA (Switch)
		bool nds = false;			 // a Nintendo DS game, which the DS side lists and melonDS plays (port/melonds)
		// A 3DS or Wii U game in an archive (app/game_archives.h): path is the archive's, and this the
		// entry unpacked to start it, a ROM (index, its name and size) or a Wii U title's folder
		// (archiveFolder, archiveMember its folder in the archive, "" at the top). Unset for every
		// other game, a DS game in an archive too (melonDS reads its ROM out of the archive itself)
		std::string archiveMember;
		int archiveIndex = -1;
		uint64_t archiveSize = 0;
		bool archiveFolder = false;
		bool Archived() const { return archiveIndex >= 0 || archiveFolder; }
		// Its name in the menus' language where name is another (a Switch game's, which GameTDB is asked by, a
		// classic's and a disc's, which their files give: ps5gameinfo::LocalName); empty: name is what is shown
		std::string shown;
		const std::string& ShownName() const { return shown.empty() ? name : shown; }
	};

	// What the launcher's settings change in Cemu's.
	struct Options
	{
		std::string gamesFolder;
		bool overlay = false; // the performance overlay from the start
		int volume = 100;	  // the TV's, in percent
		int upscaleFilter = 1; // Cemu's upscale_filter: 0 linear, 1 bicubic, 2 bicubic Hermite, 3 nearest, 4 AMD FSR 1
		bool asyncShaders = true; // Cemu's async_compile
		bool gamePadSpeaker = false; // the GamePad's sound on player 1's DualSense speaker (Cemu's pad_device)
		bool shaderNotices = true;	 // Cemu's "compiled shaders/pipelines" notices (its notification.shader_compiling)
		int touchpadClick[4] = {0, 0, 0, 0}; // each player's touchpad click (ApplyTouchpadClick)
		// the games folder (a network share's, #75) not looked through as Cemu starts: the titles of its
		// last look (title_list_cache.xml) as they are, until Rescan
		bool keepGameList = false;
		int overlayCorner = 0; // the performance overlay's corner: 0 top left, 1 top right, 2 bottom left, 3 bottom right
		// Settings > Emulator's (port/frontend/shell/emulator_options.cpp), Cemu's key: value, where not Cemu's own,
		// and a game's own of its game profile
		std::map<std::string, std::string> emulatorOptions;
	};

	// Cemu's own settings that Settings shows on the Wii U side's pages beside the launcher's, kept in Cemu's
	// settings.xml as its own windows keep them (the in-game menu has some of them too): every Wii U game's,
	// none a game's own. Read and changed only once the core is up (StartCore).
	struct CemuSettings
	{
		bool stretch = false;		  // fullscreen_scaling: the picture fills the screen, not the game's own shape
		bool accurateBarriers = true; // vk_accurate_barriers: off is faster, but some games flicker
		bool drawDoneSync = true;	  // gx2drawdone_sync, Cemu's "Full sync at GX2DrawDone": off is faster, some games glitch
		int language = 1;			  // console_language: 0 Japanese, 1 English ... 11 Chinese (traditional), the 3DS's order
		int padVolume = 100;		  // pad_volume: the GamePad speaker's sound, in percent
		// what the performance overlay shows (its overlay.fps, drawcalls, cpu_usage, ram_usage)
		bool overlayFps = true, overlayDrawCalls = false, overlayCpu = true, overlayRam = true;
	};
	CemuSettings GetCemuSettings();
	// Writes them into Cemu's settings and saves settings.xml; each takes effect at once but the language,
	// which the next game starts with
	void SetCemuSettings(const CemuSettings& settings);
	// The performance overlay's corner the launcher last set (Options::overlayCorner), for the in-game menu's
	// Performance overlay
	int OverlayCorner();

	// Paths, settings (with PS5 defaults on first start), MLC, graphic packs, controllers and
	// Cemu's own initialisation. False, with a reason, when something essential is missing.
	bool InitializeCore(std::string& error);

	// Writes the launcher's settings into Cemu's (settings.xml). A new games folder is scanned.
	void ApplyOptions(const Options& options);

	// InitializeCore, then ApplyOptions, on a thread of their own, so the launcher draws (from its
	// catalogue) while Cemu's settings, graphic packs and controllers load; nothing more once started.
	// CoreStarted says when it has finished, with how, and joins the thread; FinishCoreStart waits
	// for it (before a game: the launcher leaves no thread behind).
	void StartCore(const Options& options);
	bool CoreStarted(bool& ok, std::string& error);
	// Whether the core started with the last look's titles (Options::keepGameList, and Cemu had a list)
	bool KeptGameList();
	void FinishCoreStart();

	// The game about to start and the settings it starts with (its side's, with its own over them:
	// ps5settings::ForGame), so that what its menu changes is saved where it belongs
	// (ps5settings::SaveChanges); the corner screen's opacity is set from them here, and its own controllers
	// (UseGameControllers): before ApplyOptions, whose touchpad clicks are for those.
	void SetGameSettings(uint64_t titleId, const ps5settings::Launcher& settings);

	// How many draws Cemu records in a command buffer before it submits it, from the process's start
	// (ps5cemu.json's cemuSubmitDraws, a driver experiment: docs/DRIVER-PERFORMANCE.md); 0 keeps
	// Cemu's own 300.
	void SetSubmitDraws(int draws);

	// How many frames the GPU may still be drawing as the next is presented, from the process's start
	// (ps5cemu.json's framesInFlight, an experiment): 1, Cemu's own, waits at each swap for the
	// previous frame; 2 for the one before it, a frame later on screen.
	void SetFramesInFlight(int frames);
	// Frame generation (port/cemu/FrameGenPS5.h): the game's setting, read at each present
	void SetFrameGeneration(bool on);
	bool FrameGeneration();
	// ReShade's preset on the TV's picture (port/cemu/ReShadePS5.h): the game's setting, read at each frame
	void SetReShade(bool on);
	bool ReShade();

	// Whether Cemu is still looking for games (the library fills in when it is done).
	bool Scanning();

	// The games Cemu found in the game files folder and the MLC, sorted by name. Does not wait
	// for a scan in progress: it lists what was found so far.
	std::vector<Game> ListGames();

	// The Vulkan renderer on VideoOut, then the title. False, with a reason, when it cannot start.
	bool LaunchGame(const Game& game, std::string& error);

	// Whether LaunchGame got as far as the renderer: a failure after that point needs a fresh
	// process (RestartToLibrary) before the launcher can show again.
	bool RendererStarted();

	// Runs while the game does, handling the port's shortcuts. Returns when the player asks for the
	// library, with the game stopped and its memory given back: the launcher can show again in this
	// process. False when stopping it took too long: the app is being started over (RestartToLibrary).
	bool RunGame();

	// Starts PS5Cemu over (sceSystemServiceLoadExec on its own eboot), which shows the library with
	// the last game selected. Cemu cannot yet shut a game down and start another reliably in one
	// process (MainWindow::EndEmulation says so), so a game after a Wii U game starts in a fresh
	// process (main_ps5.cpp). Each place the app can be started from is tried in turn;
	// returns only if none took, once a notification has said so.
	void RestartToLibrary();
	// At the app's start: whether the last restart (RestartToLibrary) is what started it. One that
	// ended the app without starting it again (the app started from the home screen a while after,
	// #68) is said in the boot log, and its eboot is left out of later restarts.
	void TakeRestartRecord();
	// One of the app's own programs in place of this process (sceSystemServiceLoadExec): program is its
	// path in the app's folder ("eboot.bin", or the Switch side's "eden/eboot.bin"), args its arguments;
	// withReturn adds "--return <that folder>/eboot.bin", the way back to this program. Each place the
	// app can be started from is tried in turn, as for RestartToLibrary; returns only if none took.
	// argsFile, when given, has the arguments too, one a line, for a program that reads them there: on
	// the console LoadExec does not carry them (MihawkOS saw argc 1 on every restart). It is taken
	// away again when none took.
	void LoadExecApp(const std::string& program, const std::vector<std::string>& args, bool withReturn, const std::string& argsFile = {});
	// Closes PS5Cemu, back to the PS5's home screen (sceSystemServiceLoadExec("exit")), after the game
	// of a home screen tile that asked for it (--exit-after-game). Returns only if the console refused.
	void ExitApp();
	// Whether leaving the game being played closes PS5Cemu (ExitApp) instead of showing the library:
	// the game of a home screen tile that asked for it (main_ps5.cpp). The in-game menus' last row says
	// which (#48).
	void SetExitAfterGame(bool exit);
	bool ExitAfterGame();

	// A game's icon (meta/iconTex.tga) as an uncompressed top-down TGA in /data/playtendeux/covers,
	// extracted on first use; empty when the game has none or it cannot be read.
	std::string CoverPath(uint64_t titleId);
	// Where it is kept (or its boot screen) once read, there or not: covers.cpp writes it there, as an
	// archive's scan does (wiiu_archives.h)
	std::string CoverFile(uint64_t titleId, bool bootScreen);
	// Its boot screen (meta/bootTvTex.tga, the 1280 x 720 picture the Wii U shows while it loads), the
	// same way in /data/playtendeux/covers/boot: the launcher's backdrop for it.
	// Mounts the title, so the launcher asks for one a frame at most.
	std::string BootScreenPath(uint64_t titleId);

	// The community graphic packs (graphic_packs.cpp): what Cemu's Graphic Packs window shows for
	// one game, with its choices saved to settings.xml as that window saves them.
	struct GraphicPackChoice
	{
		std::string category;			  // "Resolution"; empty for a pack's presets without one
		std::vector<std::string> presets; // those the pack's conditions allow now, in its order
		int active = 0;					  // in presets
	};
	struct GraphicPackInfo
	{
		std::string name;		 // "Graphics"
		std::string folder;		 // "Mods", the folders between the game and the pack ("" for none)
		std::string description; // lines end with '\n'
		bool enabled = false;
		std::vector<GraphicPackChoice> choices; // one dropdown each, as in Cemu's window
	};
	std::vector<GraphicPackInfo> ListGraphicPacks(uint64_t titleId);
	int EnabledGraphicPackCount(uint64_t titleId);
	// Turns a pack of the game (by its index in ListGraphicPacks) on or off; returns its new state.
	bool ToggleGraphicPack(uint64_t titleId, size_t index);
	// A safe start (app/safe_start.h): the game's packs and mods that are on are off while it runs, and still on in
	// settings.xml; one turned on in its menu is on. 0: those of the last such game are on again.
	void SetPacksAside(uint64_t titleId);
	// Chooses one of a pack's presets in a category, as Cemu's window does, and turns the pack on.
	// The presets other categories allow can change with it (their conditions).
	void SetGraphicPackPreset(uint64_t titleId, size_t index, const std::string& category, const std::string& preset);
	// The in-game menu's graphic packs (the running game's): its thread asks, and the game's main
	// thread (RunGame) makes the change as Cemu's Graphic Packs window does while a game runs: the
	// pack activated or deactivated at once, its shaders and patches reloaded; a pack that replaces
	// textures takes effect when the game starts again. The menu reads the list as the main thread
	// last made it.
	struct RunningGraphicPacks
	{
		std::vector<GraphicPackInfo> packs;
		std::vector<bool> nextStart; // per pack: changed, but only the next start shows it
		uint32_t version = 0;		 // goes up each time the list is made again
	};
	void RequestGraphicPackToggle(size_t index);
	void RequestGraphicPackPreset(size_t index, const std::string& category, const std::string& preset);
	void RequestGraphicPackList();
	RunningGraphicPacks GetRunningGraphicPacks();
	// RunGame's: the requests made, and the list made again when asked
	void ServiceGraphicPackRequests();
	// Every pack read again (after newer community packs were installed: pack_updates.h), with the
	// choices settings.xml keeps.
	void ReloadGraphicPacks();

	// Cemu's controller settings for the four players (controllers.cpp), saved in its controller
	// profiles (controllerProfiles/controller0-3.xml) as its Input Settings window saves them. Each
	// player's controller is that player's DualSense, or a real Wii Remote: an original Wii Remote or
	// Wii Remote Plus through a Mayflash DolphinBar (mode 4) in a USB port, read by Cemu's own Wii
	// Remote code over Project Porpoise's USB layer (cemu/PS5HidWiimote.h). The players with one take
	// the DolphinBar's Remotes in their order: the first such player the first Remote found.
	enum class EmulatedType
	{
		None,		 // no controller for this player
		GamePad,	 // the Wii U GamePad
		Pro,		 // the Wii U Pro Controller
		Classic,	 // the Classic Controller Pro
		Wiimote,	 // the Wii Remote
		Nunchuk,	 // the Wii Remote with a Nunchuk
		RealWiimote, // a real Wii Remote, with its pointer, motion and speaker's rumble its own
		RealNunchuk, // a real Wii Remote with its Nunchuk
	};
	inline bool IsRealWiiRemote(EmulatedType type) { return type == EmulatedType::RealWiimote || type == EmulatedType::RealNunchuk; }
	inline bool IsWiiRemote(EmulatedType type)
	{
		return type == EmulatedType::Wiimote || type == EmulatedType::Nunchuk || IsRealWiiRemote(type);
	}
	struct PlayerControls
	{
		EmulatedType type = EmulatedType::None;
		bool connected = false; // the player's DualSense, or their real Wii Remote
		bool hasMotion = false; // the emulated controller has motion sensors (GamePad, Wii Remote)
		bool motion = false;	// the DualSense's are its
		int rumble = 0;			// vibration strength, percent
		int leftDeadzone = 25, rightDeadzone = 25; // percent of the stick's travel
	};
	PlayerControls GetPlayerControls(int player);
	// A new emulated controller, with the default buttons for it.
	void SetEmulatedType(int player, EmulatedType type);
	void SetMotion(int player, bool enabled);
	void SetRumble(int player, int percent);
	void SetDeadzones(int player, int left, int right);
	// The default buttons and settings for the emulated controller the player has.
	void ResetControls(int player);
	// Players 2-4 in a game: their emulated controller exists for the game only while their
	// DualSense is there, so a game sees no Pro Controller nobody holds (Skylanders Giants could not
	// start with three, #29). Each player keeps the controller chosen for them, in the launcher and
	// in their profile. Detach before the game starts; Attach as players come and go (RunGame's
	// controller rescan, about every two seconds), which a game sees as a controller connected or
	// disconnected.
	void DetachAbsentPlayers();
	void AttachJoinedPlayers();
	// A game's own controllers (#102): while a game with settings of its own plays, what its menu changes of a
	// player's controller is saved to a profile of the game's, beside the side's, which stays as it is. Before
	// the game starts: titleId, whether it has settings of its own, and whether controllers are among them
	// (ps5settings::Launcher::gameButtons names it then), which the players get; a player without one keeps the
	// side's. 0: no game, every player's the side's again.
	void UseGameControllers(uint64_t titleId, bool own, bool saved);
	// Settings for this game only, changed in the game's menu: on, the controllers are the game's as they are
	// now; off, it has none, and the players have the side's again at once
	void KeepGameControllers(uint64_t titleId, bool own);
	// Whether the game playing has any of its own
	bool GameControllersSaved();

	// What a mapping can be: a DualSense input. Sticks and triggers count in one direction each.
	enum class PadInput
	{
		None,
		Cross, Circle, Square, Triangle,
		L1, R1, L2, R2, L3, R3,
		Create, Options,
		Up, Down, Left, Right,
		LeftStickUp, LeftStickDown, LeftStickLeft, LeftStickRight,
		RightStickUp, RightStickDown, RightStickLeft, RightStickRight,
		TouchPad, // the touchpad's click, for a player whose click is a button (ps5pad::SetTouchpadButton)
	};
	struct ButtonMapping
	{
		std::string button; // the emulated controller's ("ZL", "Left stick up")
		std::string input;	// the DualSense's ("L2"), empty when unmapped
	};
	std::vector<ButtonMapping> ListMappings(int player);
	// A DualSense input for one of the controller's buttons (ListMappings' index). One another of its
	// buttons had moves to the input this one had, so the two swap and none is pressed twice by mistake.
	void SetMapping(int player, size_t index, PadInput input);
	// A, B, X and Y where the Wii U has them (A on Circle), or with A on Cross (and B on Circle, X on
	// Square, Y on Triangle), as PlayStation games confirm; for the controllers that have the four
	enum class FaceLayout
	{
		None,	   // no A, B, X and Y (a Wii Remote), or set some other way
		Nintendo,  // A on Circle
		PlayStation, // A on Cross
	};
	FaceLayout GetFaceLayout(int player);
	void SetFaceLayout(int player, FaceLayout layout);
	// The touchpad's click as a button for this player (or a touch of the GamePad's screen): the
	// DualSense's, as ps5pad::SetTouchpadButton; setting as ps5settings::Launcher::touchpadClick has it.
	// Whether the emulated controller has a screen to touch decides when the setting is automatic (0).
	// chosen: the player just made it a button, and with nothing on it, - (Select) moves to it (#37).
	void ApplyTouchpadClick(int player, int setting, bool chosen = false);
	int TouchpadClick(int player); // the setting ApplyTouchpadClick was last given
	void ClearMapping(int player, size_t index);

	// Installing a game, update or DLC into the MLC, as Cemu's "Install game title, update or DLC"
	// does (install.cpp): from a folder with code, content and meta.
	struct InstallCandidate
	{
		enum class Kind
		{
			None,	// not a title Cemu can install (note says why)
			Game,
			Update,
			Dlc,
			System,
		} kind = Kind::None;
		std::string name;		  // the game's, from meta.xml
		uint64_t titleId = 0;
		uint16_t version = 0;
		int installedVersion = -1; // what the MLC has in its place; -1 for nothing
		std::string note;
	};
	InstallCandidate InspectInstall(const std::string& folder);
	// Copies it on a thread of its own. False, with a reason, when it cannot start.
	bool StartInstall(const std::string& folder, std::string& error);
	struct InstallStatus
	{
		enum class State
		{
			Idle,
			Running,
			Done,
			Failed,
			Cancelled,
		} state = State::Idle;
		uint64_t copied = 0, total = 0; // bytes
		std::string message;			// the reason, when it failed
	};
	InstallStatus GetInstallStatus();
	// Stops an install and puts back what was there.
	void CancelInstall();
	// A game's update and DLC installed in the Wii U's storage (mlc01), which Remove its update or DLC
	// takes out: not those Cemu reads where they are (title.tmd and .app files in the games folder)
	void InstalledAddOns(uint64_t titleId, bool& update, bool& dlc);
	// Takes them out of mlc01, as a failed install's are: out of the way at once, deleted after. The
	// installer puts one back. False with why when a folder stayed.
	bool RemoveInstalled(uint64_t titleId, bool update, bool dlc, std::string& error);

	// The Wii U's accounts (accounts.cpp): Cemu's, each with its own saves of
	// every game; the one games start on is Cemu's setting. Names are a Mii's, ten letters at most.
	struct WiiuAccount
	{
		uint32_t id; // Cemu's persistent ID, 80000001 and up
		std::string name;
	};
	std::vector<WiiuAccount> ListAccounts();
	void ReloadAccounts(); // their files read again (a backup restored)
	uint32_t CurrentAccount();
	void SetCurrentAccount(uint32_t id); // the next game starts on it
	uint32_t CreateAccount(const std::string& name, std::string& error); // games start on it; 0 when it cannot
	bool RenameAccount(uint32_t id, const std::string& name);
	bool DeleteAccount(uint32_t id, std::string& error); // never the one games start on, never the last; its saves stay
	// One account for each PS5 user: theirs (byUser: user ID to persistent ID, as ps5cemu.json keeps it),
	// made the first time with their name; games start on it
	uint32_t AccountForUser(const std::string& user, const std::string& userName, std::map<std::string, std::string>& byUser);

	// Updates and DLC (and games) to install, found on the drives, on a
	// thread of their own: each folder given looked through so many folders deep for titles, unpacked
	// (code, content and meta: installable) or packed (title.tmd and .app: Cemu reads them as they are)
	struct FindRoot
	{
		std::string folder, drive; // drive: "/mnt/usb0", "/mnt/ext0", or "/data" for the PS5's own
		int depth = 4;
	};
	struct Installable
	{
		std::string folder, drive;
		std::string name;			// from its meta.xml (empty for a packed one)
		uint64_t titleId = 0, baseTitleId = 0; // its own, and its game's (00050000...)
		InstallCandidate::Kind kind = InstallCandidate::Kind::None;
		uint16_t version = 0;
		int installedVersion = -1;	// what the MLC has in its place; -1 for nothing
		uint64_t bytes = 0;			// 0 until measured, after the list is made
		bool packed = false;		// read as it is: nothing to install
	};
	void StartFindingInstallables(const std::vector<FindRoot>& roots);
	bool FindingInstallables(std::string* where = nullptr); // where: the folder being looked in
	std::vector<Installable> FoundInstallables();
	void RefreshInstalledVersions(std::vector<Installable>& found); // after an install
	void StopFindingInstallables(); // and joins its thread (before a game)
	// The boot log's memory line, once a minute in a game (Cemu's or Azahar's).
	void LogMemory();

	// Looks for games again (after an install), as at start: Scanning() is true until done.
	void Rescan();
}
