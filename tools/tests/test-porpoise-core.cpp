// SPDX-License-Identifier: GPL-3.0-or-later
// GameCube and Wii games in the app (port/retro/porpoise_core.cpp), with a core file of the test's own in
// Porpoise's place (tools/tests/core/toy-porpoise.cpp, tools/tests/test-porpoise-core.sh)
#include "retro/porpoise_core.h"
#include "retro/launch.h"
#include "retro/registry.h"
#include "app/paths.h"
#include "ps5/core_loader.h"

#include <algorithm>
#include <cfenv>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

namespace
{
	int s_failures = 0;
	std::mutex s_mutex;
	std::vector<std::string> s_events;
	std::string s_program;

	void Check(bool ok, const char* what)
	{
		std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
		s_failures += !ok;
	}
	void Add(const std::string& event)
	{
		std::lock_guard lock(s_mutex);
		s_events.push_back(event);
	}
	bool Said(const std::string& event)
	{
		std::lock_guard lock(s_mutex);
		return std::find(s_events.begin(), s_events.end(), event) != s_events.end();
	}
	// where an event came, or -1
	int At(const std::string& event)
	{
		std::lock_guard lock(s_mutex);
		const auto found = std::find(s_events.begin(), s_events.end(), event);
		return found == s_events.end() ? -1 : int(found - s_events.begin());
	}
	void Forget()
	{
		std::lock_guard lock(s_mutex);
		s_events.clear();
	}
	void OurFault(int) {}
	std::string Variable(const char* name)
	{
		const char* const value = std::getenv(name);
		return value ? value : "(none)";
	}
}

extern "C" void toy_event(int, const char* what) { Add(what); }
namespace ps5emu { void LoadExecApp(const std::string& program, const std::vector<std::string>&, bool, const std::string&) { s_program = program; } }
namespace ps5lang { const char* Tr(const char* english) { return english; } std::string Tr(const std::string& english) { return english; } }
namespace ps5porpoise { bool ExtractWiiBanner(const std::string&, const std::string&, std::string& error) { error = "not in this test"; return false; } }

// WORK: one.so, ahead.so (a version this app does not know), before.so (its functions by the names from before
// Playtendeux's: playtendeux_core.h) and words.so (no core file) in it
int main(int argc, char** argv)
{
	if (argc != 2)
		return 2;
	using ps5cores::Played;
	const fs::path work = fs::canonical(argv[1]);
	const fs::path app = work / "app", porpoise = app / "retro/porpoise", file = porpoise / "porpoise_core.so";
	fs::create_directories(porpoise);
	std::ofstream(porpoise / "eboot.bin") << "program";
	std::ofstream(app / "eboot.bin") << "app";
	ps5paths::detail::AppDirSlot() = app.string();
	int gamecube = -1, nes = -1;
	for (int side = 0; side < ps5retro::kFirst + (int)std::size(ps5retro::kSystems); side++)
		if (ps5retro::IsRetro(side))
		{
			gamecube = !std::strcmp(ps5retro::Of(side).key, "gamecube") ? side : gamecube;
			nes = !std::strcmp(ps5retro::Of(side).key, "nes") ? side : nes;
		}
	auto disc = [&](const char* name) {
		std::string header(0x20, '\0');
		header.replace(0x1c, 4, "\xc2\x33\x9f\x3d", 4);
		std::ofstream(work / name, std::ios::binary) << header;
		return (work / name).string();
	};
	const std::string game = disc("Game.iso");
	const ps5cores::Host host = {
		[](const std::string& line) { Add(line); },
		[] { Add("controllers taken"); },
		[] { Add("controllers back"); },
		[] { return 7; },
		[] { Add("first picture"); },
	};
	std::string error;

	Check(!ps5porpoise::HasCore(gamecube) && ps5porpoise::PlayInApp(gamecube, game, host, error) == Played::NoCore,
		"a copy with no core file plays by the program");
	fs::copy_file(work / "one.so", file);
	Check(ps5porpoise::HasCore(gamecube) && !ps5porpoise::HasCore(nes) && !ps5porpoise::HasCore(0), "the core file is GameCube's and Wii's only");

	setenv("TOY_WAS_SET", "before", 1);
	setenv("TOY_WAS_THERE", "still=here", 1);
	unsetenv("RADV_THREADED_RECORDING");
	signal(SIGSEGV, OurFault);
	std::ofstream(porpoise / "ecam-request.txt") << "--rom\n/an/older/game.iso\n--ecam-return\n/app0/eboot.bin\n";
	Check(ps5porpoise::PlayInApp(gamecube, game, host, error) == Played::Ended && error.empty(), "a game plays, and the app goes on after it");
	Check(Said(porpoise.string()), "the core has its folder as it loads, wherever the app is");
	Check(Said("--rom") && Said(game) && Said("--ecam-return") && Said((app / "eboot.bin").string()), "it is given the game and the app, as its program is");
	Check(Said("output 7"), "and the TV's output as the driver has it open");
	Check(!fs::exists(porpoise / "ecam-request.txt"), "a request its program never took is not played instead");
	Check(At("controllers taken") >= 0 && At("controllers taken") < At("--rom") && At("first picture") < At("controllers back") &&
			  At("controllers back") < At("destroyed"),
		"the controllers are its own while it runs, and it is unloaded once they are back");
	Check(Variable("TOY_WAS_SET") == "before" && Variable("TOY_WAS_THERE") == "still=here" && Variable("RADV_THREADED_RECORDING") == "(none)" &&
			  Variable("PORPOISE_APP_FOLDER") == "(none)",
		"the variables it set, changed and removed are as they were");
	struct sigaction fault{};
	sigaction(SIGSEGV, nullptr, &fault);
	Check(fault.sa_handler == OurFault, "the crash report answers a fault again");
	Check(std::fegetround() == FE_TONEAREST, "this thread rounds as it did");
	uintptr_t offset = 0;
	Check(!ps5_core_at(0x100010, &offset), "the core that core loaded is forgotten with it");

	Forget();
	Check(ps5porpoise::PlayInApp(gamecube, game, host, error) == Played::Ended && Said("first picture") && Said("destroyed"), "a second game plays in the same process");
	Forget();
	Check(ps5porpoise::PlayInApp(gamecube, "", host, error) == Played::Ended && Said("--ecam-library") && !Said("--rom"), "with no game, its own menus");

	Forget();
	Check(ps5porpoise::PlayInApp(gamecube, disc("fails.iso"), host, error) == Played::Failed && error == "Dolphin could not read this disc." &&
			  Said("controllers back") && Said("destroyed"),
		"a game that does not start: its reason, and the app goes on");
	Check(ps5porpoise::PlayInApp(gamecube, disc("silent fails.iso"), host, error) == Played::Failed && error == "The game could not be started.",
		"or that it did not, when there is no reason");
	Forget();
	Check(ps5porpoise::PlayInApp(gamecube, (work / "gone.iso").string(), host, error) == Played::Failed && s_events.empty(),
		"a game that has moved is refused before anything is loaded");

	Forget();
	Check(ps5porpoise::PlayInApp(gamecube, disc("lingers.iso"), host, error) == Played::Ended && !Said("destroyed") && !Said("lingered"),
		"a core whose thread has not ended stays loaded, its objects with it");
	Check(ps5_core_at(0x100010, &offset) && offset == 0x10 && !std::strcmp(ps5_core_at(0x100010, &offset), "dolphin_libretro.so"),
		"a crash report names the core that core loaded");
	Check(ps5porpoise::PlayInApp(gamecube, game, host, error) == Played::Ended && Said("first picture"), "and the next game plays all the same");
	while (ps5_core_threads_live())
		usleep(20 * 1000);
	Check(Said("lingered"), "the thread ends in its own time");

	fs::copy_file(work / "before.so", file, fs::copy_options::overwrite_existing);
	Forget();
	Check(ps5porpoise::PlayInApp(gamecube, game, host, error) == Played::Ended && Said("first picture") && error.empty(),
		"a core built with the interface's names from before Playtendeux's plays as well");
	fs::copy_file(work / "ahead.so", file, fs::copy_options::overwrite_existing);
	Forget();
	Check(ps5porpoise::PlayInApp(gamecube, game, host, error) == Played::NoCore && !Said("controllers taken"), "a core file of another version: the program");
	fs::copy_file(work / "words.so", file, fs::copy_options::overwrite_existing);
	Check(ps5porpoise::PlayInApp(gamecube, game, host, error) == Played::NoCore && !Said("controllers taken") && Variable("PORPOISE_APP_FOLDER") == "(none)",
		"a file that is no core: the program");
	Check(!ps5retro::Launch(gamecube, game, error) && s_program == "retro/porpoise/eboot.bin", "which starts as it always has");
	return s_failures ? 1 : 0;
}
