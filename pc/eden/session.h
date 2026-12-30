// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: a Switch game as the launcher asks for it (ps5eden::GameArguments, port/eden/launch.cpp), and the
// settings it brings, given to Eden.
#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace pceden
{
	struct Session
	{
		std::string rom, gamesFolder;
		std::vector<std::string> addOns;						  // update and DLC files the library gave the game
		std::map<std::string, std::string> settings;			  // the launcher's own, by name
		std::vector<std::pair<std::string, std::string>> edens; // Eden's own by their names (Settings > Emulator)

		std::string Of(const std::string& name, const std::string& otherwise = {}) const;
		int Number(const std::string& name, int otherwise) const;
	};
	// --rom FILE and --set NAME=VALUE; what a PC has no use for is left alone
	Session Read(int argc, const char* const* argv);
	// Eden's settings as they come from its project, then the game's over them
	void Apply(const Session& session);
	// The controller type (auto -1, then as ps5ingamenx::Settings::controller) and the buttons it asks for
	int ControllerOf(const Session& session);
	std::vector<int> ButtonsOf(const Session& session);
	// the speed limits' percents, in the menu's order; 0: none
	constexpr int kSpeedLimits[] = {100, 150, 200, 300, 0};
}
