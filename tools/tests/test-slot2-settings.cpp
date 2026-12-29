// SPDX-License-Identifier: GPL-3.0-or-later
#include "frontend/settings.h"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
static int failures = 0;
static void Check(bool ok, const char* name) { std::cout << (ok ? "PASS " : "FAIL ") << name << '\n'; failures += !ok; }
int main()
{
	using namespace ps5settings;
	std::filesystem::create_directories(ps5paths::Root());
	Launcher settings;
	Check(!settings.nds.dsSlot2, "new Slot-2 feature defaults off");
	const uint64_t title = 0x1234;
	settings.games[GameKey("ds", title)]["dsSlot2"] = 1;
	settings.games[GameKey("ds", title)]["dsMicSource"] = 2;
	settings.games[GameKey("ds", title)]["dsTouchX"] = 10;
	settings.games[GameKey("ds", title)]["dsTouchScale"] = 75;
	Check(Save(settings), "settings serialize");
	auto loaded = Load();
	Check(!loaded.nds.dsSlot2 && ForGame(loaded, "ds", title).nds.dsSlot2, "game-specific opt-in survives save/load");
	Check(!ForGame(loaded, "ds", title + 1).nds.dsSlot2, "other DS games retain default");
	Check(!ForGame(loaded, "3ds", title).n3ds.dsSlot2 && !ForGame(loaded, "switch", title).nx.dsSlot2, "other systems do not inherit DS opt-in");
	int value = 0;
	Check(Value(ForGame(loaded, "ds", title), "ds", "dsSlot2", value) && value == 1, "per-game setting adapter resolves Slot-2");
	Check(loaded.nds.dsMicSource == 0 && ForGame(loaded, "ds", title).nds.dsMicSource == 2, "recorded microphone is opt-in per DS game and persists");
	Check(Value(ForGame(loaded, "ds", title), "ds", "dsMicSource", value) && value == 2, "microphone setting adapter resolves recorded source");
	Check(ForGame(loaded, "3ds", title).n3ds.dsMicSource == 0, "3DS does not inherit DS microphone source");
	Check(ForGame(loaded, "ds", title).nds.dsTouchX == 10 && ForGame(loaded, "ds", title).nds.dsTouchScale == 75 && loaded.nds.dsTouchScale == 100, "touch calibration persists per game with identity defaults elsewhere");
	loaded.nx2.nxBlockList = false;
	loaded.games[GameKey("switch2", title)]["nxBlockList"] = 1;
	Check(Save(loaded), "Switch 2 precompilation setting serializes");
	auto switch2 = Load();
	Check(!switch2.nx2.nxBlockList && ForGame(switch2, "switch2", title).nx2.nxBlockList,
		"Switch 2 game profile can override precompilation without changing the side default");
	const auto& switch2Settings = GameSettingNames("switch2");
	Check(std::find(switch2Settings.begin(), switch2Settings.end(), "nxBlockList") != switch2Settings.end(),
		"Switch 2 exposes precompilation in its per-game settings list");
	Check(Value(ForGame(switch2, "switch2", title), "switch2", "nxBlockList", value) && value == 1,
		"Switch 2 precompilation profile value resolves through the shared settings adapter");
	switch2.nx2.nxDeadzone = 8;
	switch2.nx2.performance = false;
	switch2.games[GameKey("switch2", title)]["nxDeadzone"] = 20;
	switch2.games[GameKey("switch2", title)]["performance"] = 1;
	Check(Save(switch2), "Switch 2 deadzone and HUD profiles serialize");
	const auto controls = Load();
	const auto perGame = ForGame(controls, "switch2", title);
	Check(perGame.nx2.nxDeadzone == 20 && perGame.nx2.performance && controls.nx2.nxDeadzone == 8 && !controls.nx2.performance,
		"Switch 2 title profile overrides controls and HUD without changing side defaults");
	Check(Value(perGame, "switch2", "nxDeadzone", value) && value == 20 &&
		  Value(perGame, "switch2", "performance", value) && value == 1,
		"Switch 2 deadzone and HUD resolve through the shared per-game settings adapter");
	auto after = perGame;
	SetValue(after, "switch2", "volume", 30);
	SaveChanges("switch2", title, perGame, after);
	const auto saved = Load();
	Check(saved.nx2.nxDeadzone == 8 && !saved.nx2.performance,
		"Changing another menu setting does not copy the game's controls or HUD to side defaults");
	Check(ForGame(saved, "switch2", title).nx2.nxDeadzone == 20 && ForGame(saved, "switch2", title).nx2.performance,
		"Saving menu changes preserves the game's controls and HUD overrides");
	// The Switch 2 side's GPU shortcuts are EglantinePS5's own (fast GPU on, reactive flushing off); a
	// file saved with the Switch's gets them once, and what the player chooses after that stays
	Check(Launcher{}.nx2.nxFastGpu && !Launcher{}.nx2.nxReactiveFlushing && !Launcher{}.nx.nxFastGpu && Launcher{}.nx.nxReactiveFlushing,
		"Switch 2 starts from EglantinePS5's GPU shortcuts, the Switch from its own");
	{
		std::ofstream old(ps5paths::Root() + "/ps5cemu.json");
		old << R"({"switch2": {"nxFastGpu": false, "nxReactiveFlushing": true, "nxDocked": false}})";
	}
	auto migrated = Load();
	Check(migrated.nx2.nxFastGpu && !migrated.nx2.nxReactiveFlushing && !migrated.nx2.nxDocked,
		"settings saved with the Switch's GPU shortcuts get EglantinePS5's once, the rest kept");
	migrated.nx2.nxFastGpu = false;
	migrated.nx2.nxReactiveFlushing = true;
	Check(Save(migrated), "the player's own GPU shortcuts serialize");
	const auto chosen = Load();
	Check(!chosen.nx2.nxFastGpu && chosen.nx2.nxReactiveFlushing, "after that, the player's own GPU shortcuts stay");
	// The Switch 2 pages' rows are the Switch 2's own, not the 3DS's: a side's settings by its name
	Launcher sides;
	Check(&Handheld(sides, "switch2") == &sides.nx2 && &Handheld(sides, "switch") == &sides.nx && &Handheld(sides, "3ds") == &sides.n3ds &&
		  &Handheld(sides, "ds") == &sides.nds && &Handheld(sides, ps5retro::kSystems[0].key) == &sides.retro[0],
		"a side's settings by its name: the Switch 2's are nx2");
	// a game's page, as the shell does it (KeepGameSetting): the row changes the game's view, the view's value is kept
	sides.nx2.nxResolution = 2;
	sides.nx2.nxPacking = 0;
	Launcher view = ForGame(sides, "switch2", title);
	Check(Handheld(view, "switch2").nxResolution == 2, "a Switch 2 game's page shows the side's resolution until the game has its own");
	Handheld(view, "switch2").nxResolution = 1;
	Handheld(view, "switch2").nxPacking = 1;
	Check(Value(view, "switch2", "nxResolution", value) && value == 1, "a Switch 2 game's resolution changes on its page");
	sides.games[GameKey("switch2", title)]["nxResolution"] = value;
	Check(Value(view, "switch2", "nxPacking", value) && value == 1, "a Switch 2 game's memory packing changes on its page");
	sides.games[GameKey("switch2", title)]["nxPacking"] = value;
	Check(Save(sides), "a Switch 2 game's own resolution and packing serialize");
	const auto reread = Load();
	const auto game = ForGame(reread, "switch2", title);
	Check(Handheld(game, "switch2").nxResolution == 1 && game.nx.nxResolution == 1 && game.nx.nxPacking == 1 && reread.nx2.nxResolution == 2 &&
		  reread.nx2.nxPacking == 0,
		"a Switch 2 game's own values show on its page and reach the launch (nx), the side's stay");
	Check(reread.n3ds.nxResolution == Launcher{}.n3ds.nxResolution, "the 3DS's settings are not the Switch 2's");
	// anti-aliasing, FSR sharpening and the speed limit: on the Switch 2's pages, each game's own as well
	for (const char* name : {"nxAntiAliasing", "nxSharpening", "nxSpeedLimit"})
		Check(std::find(switch2Settings.begin(), switch2Settings.end(), name) != switch2Settings.end(), name);
	sides.games[GameKey("switch2", title)]["nxAntiAliasing"] = 2;
	sides.games[GameKey("switch2", title)]["nxSharpening"] = 50;
	sides.games[GameKey("switch2", title)]["nxSpeedLimit"] = 4;
	const auto effects = ForGame(sides, "switch2", title);
	Check(effects.nx.nxAntiAliasing == 2 && effects.nx.nxSharpening == 50 && effects.nx.nxSpeedLimit == 4 && sides.nx2.nxAntiAliasing == 0,
		"a Switch 2 game's anti-aliasing, sharpening and speed limit reach the launch (nx), the side's stay");
	// Settings > Performance > Memory: texture memory, how textures go, the shaders kept, the side's and a game's
	Check(Launcher{}.nx2.nxTextureMemory == 3 && Launcher{}.nx2.nxGiveBack == 2 && !Launcher{}.nx2.nxKeepShaders,
		"Switch 2's memory rows start at 1.5 GB of textures, all after 1 s, shaders let go");
	for (const char* name : {"nxTextureMemory", "nxGiveBack", "nxKeepShaders"})
		Check(std::find(switch2Settings.begin(), switch2Settings.end(), name) != switch2Settings.end(), name);
	sides.nx2.nxTextureMemory = 1;
	sides.games[GameKey("switch2", title)]["nxGiveBack"] = 4;
	sides.games[GameKey("switch2", title)]["nxKeepShaders"] = 1;
	sides.games[GameKey("switch2", title)]["nxTextureMemory"] = 9; // past its steps: clamped
	Check(Save(sides), "Switch 2's memory rows serialize");
	const auto memory = Load();
	const auto memoryGame = ForGame(memory, "switch2", title);
	Check(memory.nx2.nxTextureMemory == 1 && memory.nx2.nxGiveBack == 2 && !memory.nx2.nxKeepShaders && memoryGame.nx.nxGiveBack == 4 &&
			  memoryGame.nx.nxKeepShaders && memoryGame.nx.nxTextureMemory == 3,
		"a Switch 2 game's own memory rows reach the launch (nx), the side's stay, out of range clamped");
	// the Wii U's Corner opacity (the in-game menu's Screens, #95), changed there as its menu saves it (SaveChanges)
	Check(Launcher{}.cornerOpacity == 100, "the Wii U's corner screen starts opaque");
	const auto change = [&](uint64_t game, int opacity) {
		const Launcher before = ForGame(Load(), "wiiu", game);
		Launcher after = before;
		after.cornerOpacity = opacity;
		SaveChanges("wiiu", game, before, after);
	};
	change(title, 60);
	Check(Load().cornerOpacity == 60 && ForGame(Load(), "wiiu", title + 1).cornerOpacity == 60,
		"changed in a game with no settings of its own: the side's, every game's");
	SetGameOwn("wiiu", title, true, ForGame(Load(), "wiiu", title));
	change(title, 30);
	Check(Load().cornerOpacity == 60 && ForGame(Load(), "wiiu", title).cornerOpacity == 30 && ForGame(Load(), "wiiu", title + 1).cornerOpacity == 60,
		"changed in a game with its own: that game's alone");
	Launcher faint = Load();
	faint.games[GameKey("wiiu", title)]["cornerOpacity"] = 0; // under its least: never a screen that cannot be seen
	Check(Save(faint) && ForGame(Load(), "wiiu", title).cornerOpacity == 10, "never under 10%");
	SetGameOwn("wiiu", title, false, Load());
	Check(ForGame(Load(), "wiiu", title).cornerOpacity == 60, "a game's own given up: the side's again");

	// a game's own buttons (#102), as an in-game menu changes them: what the game started with, then with a button changed
	using Buttons = std::map<std::string, std::string>;
	const auto press = [&](const char* side, uint64_t game, const Buttons& buttons) {
		const Launcher before = ForGame(Load(), side, game);
		Launcher after = before;
		Handheld(after, side).buttons = buttons;
		SaveChanges(side, game, before, after);
	};
	const auto sideButtons = [](const char* side) { return Handheld(Load(), side).buttons; };
	const auto buttonsOf = [](const char* side, uint64_t game) { return Handheld(ForGame(Load(), side, game), side).buttons; };
	const Buttons swapped = {{"a", "Cross"}, {"b", "Circle"}}, jump = {{"a", "Square"}, {"y", "Circle"}};
	for (const char* side : {"3ds", "ds", "switch", "snes"})
	{
		const uint64_t mine = 0x7001, other = 0x7002;
		const std::string named = std::string(side) + ": ";
		press(side, mine, swapped);
		Check(sideButtons(side) == swapped && buttonsOf(side, other) == swapped && !HasOwn(Load(), side, mine),
			(named + "a button changed in a game with no settings of its own is every game's").c_str());
		SetGameOwn(side, mine, true, ForGame(Load(), side, mine));
		Check(HasOwn(Load(), side, mine) && buttonsOf(side, mine) == swapped, (named + "a game given settings of its own keeps the buttons it had").c_str());
		press(side, mine, jump);
		Check(buttonsOf(side, mine) == jump && sideButtons(side) == swapped && buttonsOf(side, other) == swapped,
			(named + "a button changed there is that game's alone").c_str());
		press(side, mine, {});
		Check(buttonsOf(side, mine).empty() && Load().gameButtons.count(GameKey(side, mine)) && sideButtons(side) == swapped,
			(named + "a game's buttons as the console has them are its own too, whatever the side's").c_str());
		press(side, mine, jump);
		{
			// something else changed: a game's own buttons never reach its side's
			const Launcher before = ForGame(Load(), side, mine);
			Launcher after = before;
			Handheld(after, side).volume = 40;
			SaveChanges(side, mine, before, after);
		}
		Check(sideButtons(side) == swapped && buttonsOf(side, mine) == jump, (named + "the volume changed leaves both as they are").c_str());
		press(side, other, {});
		Check(sideButtons(side).empty() && buttonsOf(side, mine) == jump, (named + "the side's changed leaves the game's own").c_str());
		SetGameOwn(side, mine, false, ForGame(Load(), side, mine));
		Check(!HasOwn(Load(), side, mine) && buttonsOf(side, mine).empty(), (named + "its own given up: the side's again").c_str());
	}
	// a game's own emulator options (Game settings > Emulator), every side's but the Wii U's (its Cemu profile's)
	using Options = std::map<std::string, std::string>;
	const auto optionsOf = [](const char* side, uint64_t game) { return Handheld(ForGame(Load(), side, game), side).coreOptions; };
	for (const char* side : {"3ds", "ds", "switch", "switch2", "snes"})
	{
		const uint64_t mine = 0x7101, other = 0x7102;
		const std::string named = std::string(side) + ": ";
		const Options sides = {{"custom_layout", "1"}, {"typed", "Hello"}};
		Launcher launcher = Load();
		Handheld(launcher, side).coreOptions = sides;
		launcher.gameCoreOptions[GameKey(side, mine)] = {{"typed", "Only here"}};
		Save(launcher);
		Check(HasOwn(Load(), side, mine) && optionsOf(side, mine) == Options{{"custom_layout", "1"}, {"typed", "Only here"}} && optionsOf(side, other) == sides,
			(named + "a game's own emulator option is over its side's, for that game alone").c_str());
		// an in-game menu that ends one, as the 3DS's layout ends Custom layout
		const auto end = [&](uint64_t game) {
			const Launcher before = ForGame(Load(), side, game);
			Launcher after = before;
			Handheld(after, side).coreOptions.erase("custom_layout");
			SaveChanges(side, game, before, after);
		};
		end(mine);
		Check(!optionsOf(side, mine).count("custom_layout") && Handheld(Load(), side).coreOptions == sides && optionsOf(side, other) == sides,
			(named + "one ended in the game's menu stays ended there, and on elsewhere").c_str());
		end(other);
		Check(Handheld(Load(), side).coreOptions == Options{{"typed", "Hello"}}, (named + "ended in a game with none of its own, it is the side's").c_str());
		SetGameOwn(side, other, true, ForGame(Load(), side, other));
		launcher = Load();
		Handheld(launcher, side).coreOptions.clear();
		Save(launcher);
		Check(optionsOf(side, other) == Options{{"typed", "Hello"}}, (named + "a game given settings of its own keeps the options it had").c_str());
		SetGameOwn(side, other, false, Load());
		SetGameOwn(side, mine, false, Load());
		Check(!HasOwn(Load(), side, mine) && optionsOf(side, mine).empty() && optionsOf(side, other).empty(), (named + "given up: the side's again").c_str());
	}
	// the turbo button, the side's and a game's own, kept in a game's settings as a number
	Launcher turbo = Load();
	turbo.turbo = "Cross";
	turbo.n3ds.turbo = "R2";
	turbo.games[GameKey("3ds", title)]["turbo"] = 3;
	turbo.games[GameKey("ds", title)]["turbo"] = 99; // no such button: none
	turbo.games[GameKey("wiiu", title)]["turbo"] = 0;
	turbo.games[GameKey("snes", title + 2)]["turbo"] = 3;
	Check(Save(turbo), "turbo buttons serialize");
	turbo = Load();
	Check(ForGame(turbo, "3ds", title).n3ds.turbo == "Square" && ForGame(turbo, "3ds", title + 1).n3ds.turbo == "R2" && turbo.n3ds.turbo == "R2",
		"a 3DS game's own turbo button, the side's elsewhere");
	Check(ForGame(turbo, "ds", title).nds.turbo.empty(), "a turbo button there is none of is none");
	Check(ForGame(turbo, "wiiu", title).turbo.empty() && ForGame(turbo, "wiiu", title + 1).turbo == "Cross", "a Wii U game's own can be none");
	Check(Handheld(ForGame(turbo, "snes", title), "snes").turbo.empty(), "the Wii U's is not a classic's");
	Check(Handheld(ForGame(turbo, "snes", title + 2), "snes").turbo == "Square" && Handheld(turbo, "snes").turbo.empty(),
		"a classic's game keeps its own turbo button, its system's none");
	Check(Value(turbo, "3ds", "turbo", value) && value == 8 && std::string(kTurboInputs[value - 1]) == "R2", "read as a number, its place in the list");
	// a Wii U game's own controllers are in Cemu's profiles: the settings say that it has some, and keep what
	// each player's touchpad click is for it
	const uint64_t wiiuGame = 0x0005000010143500, wiiuOther = 0x0005000010145d00;
	const auto click = [&](uint64_t game, std::array<int, 4> clicks, bool controllers) {
		const Launcher before = ForGame(Load(), "wiiu", game);
		Launcher after = before;
		std::copy(clicks.begin(), clicks.end(), std::begin(after.touchpadClick));
		if (controllers)
			after.gameButtons.try_emplace(GameKey("wiiu", game));
		SaveChanges("wiiu", game, before, after);
	};
	const auto clicksOf = [](const Launcher& settings) { return std::to_array(settings.touchpadClick); };
	const auto has = [](uint64_t game) { return Load().gameButtons.count(GameKey("wiiu", game)) != 0; };
	const std::array<int, 4> every = {2, 0, 0, 1}, own = {1, 2, 0, 2};
	click(wiiuGame, every, true);
	Check(clicksOf(Load()) == every && !has(wiiuGame) && !HasOwn(Load(), "wiiu", wiiuGame),
		"a Wii U game with no settings of its own has no controllers of its own, its touchpad clicks every game's");
	SetGameOwn("wiiu", wiiuGame, true, ForGame(Load(), "wiiu", wiiuGame));
	Check(!has(wiiuGame), "settings of its own, its controllers every game's until saved");
	click(wiiuGame, own, true);
	Check(has(wiiuGame) && clicksOf(ForGame(Load(), "wiiu", wiiuGame)) == own && clicksOf(Load()) == every && clicksOf(ForGame(Load(), "wiiu", wiiuOther)) == every,
		"its own controllers and touchpad clicks, every other game's as they were");
	Check(ForGame(Load(), "wiiu", wiiuGame).n3ds.buttons == Load().n3ds.buttons, "which are no 3DS buttons");
	SetGameOwn("wiiu", wiiuGame, false, Load());
	Check(!has(wiiuGame) && clicksOf(ForGame(Load(), "wiiu", wiiuGame)) == every, "given up: every game's again");
	return failures ? 1 : 0;
}
