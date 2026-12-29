// SPDX-License-Identifier: GPL-3.0-or-later
// The safe start's count of crashes (port/app/safe_start.h) and the settings one starts with
// (ps5settings::Plain); tools/tests/test-safe-start.sh runs it.

#include "app/safe_start.h"
#include "frontend/settings.h"

#include <cstdio>

namespace
{
	int s_failed = 0;
	void Check(bool ok, const char* what)
	{
		std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
		s_failed += ok ? 0 : 1;
	}
}

int main(int argc, char* argv[])
{
	using namespace ps5safestart;
	const std::string file = std::string(argc > 1 ? argv[1] : ".") + "/crashes.txt";
	const std::string game = "wiiu:00050000101C9400", other = "3ds:0004000000055D00";

	Check(!Offered(file, game) && Ended(file, true) == 0, "no file: nothing offered, and a crash with no game is no game's");
	Begin(file, game, false);
	Check(Read(file).open == game, "a game that starts is noted");
	Check(Ended(file, true) == 1 && !Offered(file, game), "one crash is not enough");
	Begin(file, game, false);
	Check(Ended(file, true) == 2 && Offered(file, game), "after the second in a row a safe start is offered");
	Check(Ended(file, true) == 0 && Read(file).crashes.at(game) == 2, "the same crash is not counted twice");
	Check(!Offered(file, other), "not for another game");
	Begin(file, other, false);
	Check(Ended(file, false) == 0 && Offered(file, game), "another game played well leaves it as it is");
	Begin(file, game, true);
	Check(Ended(file, false) == 1 && !Offered(file, game), "a safe start that went well: the next start is as always");
	Begin(file, game, false);
	Check(Ended(file, true) == 2 && Offered(file, game), "and one more crash offers it again");
	Begin(file, game, true);
	Check(Ended(file, true) == 3 && Offered(file, game), "a safe start that crashed: still offered");
	Begin(file, game, false);
	Check(Ended(file, false) == 0 && !Offered(file, game) && !std::filesystem::exists(file), "played well: its count is gone, and the file with it");
	std::ofstream(file) << "not a count at all\nopen\n-3 " << game << "\n";
	Check(!Offered(file, game) && Read(file).crashes.empty(), "a broken file says nothing");

	using namespace ps5settings;
	const auto value = [](const Launcher& settings, const char* side, const char* name) {
		int found = -1;
		Value(settings, side, name, found);
		return found;
	};
	const Launcher first;
	Launcher mine;
	mine.framePacing = 3;
	mine.reshade = true;
	mine.volume = 40;
	mine.cemuOptions["cpu_mode"] = "1";
	mine.games[GameKey("wiiu", 1)]["frameGeneration"] = 1;
	const Launcher plain = Plain(mine, "wiiu", 1);
	Check(ForGame(mine, "wiiu", 1).frameGeneration && !plain.frameGeneration && plain.framePacing == 1 && !plain.reshade && plain.cemuOptions.empty(),
		"a Wii U game's safe start has none of its own settings, its side's or Cemu's");
	Check(plain.volume == 40, "but the player's volume");
	Check(mine.framePacing == 3 && mine.cemuOptions.size() == 1 && mine.games.size() == 1, "and what is saved stays as it is");
	mine.n3ds.resolution = first.n3ds.resolution + 1;
	mine.n3ds.layout = first.n3ds.layout + 1;
	mine.n3ds.coreOptions["use_vsync"] = "0";
	const Launcher n3ds = Plain(mine, "3ds", 2);
	Check(value(n3ds, "3ds", "resolution") == value(first, "3ds", "resolution") && n3ds.n3ds.coreOptions.empty() && n3ds.n3ds.layout == mine.n3ds.layout,
		"the 3DS's: its settings as at first, its screens as the player has them");
	Check(value(n3ds, "3ds", "hwShaders") == 1 && value(Plain(mine, "3ds", 0x0004000000055D00), "3ds", "hwShaders") == 0,
		"a Pokemon game's vertices stay on the CPU");
	if (s_failed)
		std::printf("%d failed\n", s_failed);
	return s_failed ? 1 : 0;
}
