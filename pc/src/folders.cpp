// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: its folder, laid out as port/app/folders.h has the consoles' (roms/, saves/, mods/,
// system/, cores/, launcher/), from the first start. The console's app has installs from before it, whose
// folders lie beside the data folder and are moved in; a PC has none, and what is beside the app's folder
// there is the player's own (a "cemu" in their home), so nothing here looks at it, moves it or offers to.
#include "app.h"
#include "../../port/app/folders.h"
#include "../../port/app/reorganize.h"
#include "../../port/app/system_layout.h"

#include <cstdio>
#include <filesystem>

namespace ps5folders
{
	bool Plan::Moves(bool) const { return false; }
	bool Plan::Shared() const { return false; }
	Plan Look(const std::string&, const std::string&) { return {}; }
	bool Ask(const std::string&, Request) { return false; }
	Request Asked(const std::string&) { return Request::None; }

	Outcome Start(const std::string& root, const std::string&, std::vector<std::string>& log)
	{
		Outcome outcome;
		std::error_code ec;
		std::filesystem::create_directories(root, ec);
		if (ecam_layout::ReadFolders(root).decided)
			return outcome;
		const std::string file = root + "/" + ecam_layout::kFolders, partial = file + ".new";
		FILE* out = std::fopen(partial.c_str(), "wb");
		const bool written = out && std::fprintf(out, "%s\n", ecam_layout::kFoldersHeader) > 0;
		if (out && std::fclose(out) == 0 && written && std::rename(partial.c_str(), file.c_str()) == 0)
		{
			outcome.decided = true;
			log.push_back("a new folder: " + root);
		}
		else
			log.push_back("the folder cannot be written: " + root);
		return outcome;
	}
}

namespace ps5reorganize
{
	Layout Look(const std::string&, const std::string&) { return {}; }
	bool Ask(const std::string&, Request, const std::vector<std::string>&) { return false; }
	Request Asked(const std::string&, std::vector<std::string>& only)
	{
		only.clear();
		return Request::None;
	}
	Request Asked(const std::string&) { return Request::None; }
	void DefaultTogether(const std::string&, const std::string&, std::vector<std::string>&) {}
	Outcome Run(const std::string&, const std::string&, std::vector<std::string>&) { return {}; }
}
