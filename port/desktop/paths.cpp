// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux on the desktop: where its data is (port/app/paths.h's DesktopConsoleRoot). A folder of the
// app's own stands for the console's /, and its data/ for /data, so every folder keeps the console's
// layout inside it: ~/.local/share/playtendeux/data/playtendeux, .../data/cemu, .../data/PS5NES... (on a
// Mac ~/Library/Application Support/playtendeux, on Windows %APPDATA%\playtendeux, in a Flatpak its
// own ~/.var/app/<id>/data/playtendeux). PLAYTENDEUX_HOME names another.
#include "platform.h"
#include "../app/paths.h"

#include <cstdlib>
#include <filesystem>

namespace ps5paths
{
	const char* DesktopConsoleRoot()
	{
		static const std::string root = [] {
			std::string folder;
			if (const char* home = std::getenv("PLAYTENDEUX_HOME"); home && *home)
				folder = home;
			else
				folder = ps5desktop::DataFolder();
			std::error_code ec;
			std::filesystem::create_directories(folder + "/data", ec);
			return folder;
		}();
		return root.c_str();
	}

	const char* DesktopDefaultRoot()
	{
		static const std::string root = std::string(DesktopConsoleRoot()) + "/data/playtendeux";
		return root.c_str();
	}
}
