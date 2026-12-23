// SPDX-License-Identifier: GPL-3.0-or-later
// Switch games in the app (port/eden/eden_core.cpp), with a core file of the test's own in Eden's place
// (tools/tests/core/toy-porpoise.cpp, tools/tests/test-eden-core.sh)
#include "eden/eden_core.h"
#include "app/lang.h"
#include "app/paths.h"

#include <algorithm>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{
	int s_failures = 0;
	std::mutex s_mutex;
	std::vector<std::string> s_events;
	std::string s_request;
	bool s_canStart = true, s_exits = false;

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
	int At(const std::string& event)
	{
		std::lock_guard lock(s_mutex);
		const auto found = std::find(s_events.begin(), s_events.end(), event);
		return found == s_events.end() ? -1 : int(found - s_events.begin());
	}
	bool Said(const std::string& event) { return At(event) >= 0; }
	void OurFault(int) {}
	std::string Variable(const char* name)
	{
		const char* const value = std::getenv(name);
		return value ? value : "(none)";
	}
}

extern "C" void toy_event(int, const char* what) { Add(what); }
namespace ps5lang { const char* Tr(const char* english) { return english; } std::string Tr(const std::string& english) { return english; } }
// port/eden/launch.cpp's, which has the launcher's pictures and settings behind it
namespace ps5eden
{
	bool CanStart(const ps5emu::Game&, std::string& error)
	{
		if (!s_canStart)
			error = "not this one";
		return s_canStart;
	}
	std::vector<std::string> GameArguments(const ps5emu::Game& game, const ps5settings::Launcher&, const std::vector<std::string>&, bool exitAfterGame)
	{
		s_exits = exitAfterGame;
		return {"--rom", game.path.string(), "--set", "volume=80"};
	}
	std::string RequestFile() { return s_request; }
}

// WORK: one.so, ahead.so (a version this app does not know) and words.so (no core file) in it
int main(int argc, char** argv)
{
	if (argc != 2)
		return 2;
	using ps5cores::Played;
	const fs::path work = fs::canonical(argv[1]), app = work / "app", eden = app / "eden", file = eden / "eden_core.so";
	fs::create_directories(eden);
	std::ofstream(eden / "eboot.bin") << "program";
	std::ofstream(app / "eboot.bin") << "app";
	ps5paths::detail::AppDirSlot() = app.string();
	s_request = (work / "launch-request.txt").string();
	const ps5cores::Host host = {
		[](const std::string& line) { Add(line); },
		[] { Add("controllers taken"); },
		[] { Add("controllers back"); },
		[] { return 7; },
		[] { Add("first picture"); },
	};
	const ps5settings::Launcher settings;
	ps5emu::Game game;
	auto play = [&](const char* rom, std::string& error) {
		s_events.clear();
		game.path = work / rom;
		return ps5eden::PlayInApp(game, settings, {}, host, error); // (no copies from a network share)
	};
	std::string error;
	Check(!ps5eden::HasCore() && play("Game.nsp", error) == Played::NoCore && s_events.empty(), "without the core file, nothing here: the program");

	fs::copy_file(work / "one.so", file);
	setenv("TOY_WAS_SET", "ours", 1);
	setenv("TOY_WAS_THERE", "ours", 1);
	signal(SIGSEGV, OurFault);
	std::ofstream(s_request) << "--rom\nanother.nsp\n";
	Check(ps5eden::HasCore() && play("Game.nsp", error) == Played::Ended && error.empty(), "a game plays, and the app goes on after it");
	Check(At(eden.string()) == At("controllers taken") + 1 && Said("--rom") && Said((work / "Game.nsp").string()) && Said("volume=80"),
		"it is told its folder, the game and its settings");
	Check(At("--return") >= 0 && At("--return") + 1 == At(ps5paths::Eboot()) && !s_exits, "and the way back, for a stop that hangs, a tile's game too");
	Check(!fs::exists(s_request), "a request its program never took does not play in its place");
	Check(At("first picture") >= 0 && At("first picture") < At("controllers back") && At("controllers back") < At("destroyed"),
		"the controllers come back before it is unloaded, whole");
	Check(Variable("TOY_WAS_SET") == "ours" && Variable("TOY_WAS_THERE") == "ours" && Variable("RADV_THREADED_RECORDING") == "(none)" &&
			  Variable("EDEN_APP_FOLDER") == "(none)" && signal(SIGSEGV, OurFault) == OurFault,
		"what it changed in the process is as it was");
	Check(play("Game.nsp", error) == Played::Ended && Said("first picture") && Said("destroyed"), "a second game plays in the same process");

	Check(play("fails.nsp", error) == Played::Failed && error == "Dolphin could not read this disc.", "one that does not start says why");
	Check(play("silent fails.nsp", error) == Played::Failed && error == "The game could not be started.", "and has words when it gives none");
	s_canStart = false;
	Check(play("Game.nsp", error) == Played::Failed && error == "not this one" && s_events.empty(), "one Eden cannot be asked for never loads it");
	s_canStart = true;

	fs::copy_file(work / "ahead.so", file, fs::copy_options::overwrite_existing);
	Check(play("Game.nsp", error) == Played::NoCore && !Said("controllers taken"), "a core file of another version: the program");
	fs::copy_file(work / "words.so", file, fs::copy_options::overwrite_existing);
	Check(play("Game.nsp", error) == Played::NoCore && !Said("controllers taken") && Variable("EDEN_APP_FOLDER") == "(none)", "a file that is no core: the program");
	return s_failures ? 1 : 0;
}
