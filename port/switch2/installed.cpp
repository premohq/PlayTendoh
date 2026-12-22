// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux on the Switch 2: the console's own games, which the Switch and Switch 2 sides list and
// start (eden/library.h's InstalledGame), as the console's HOME Menu does. The console's records of its
// games (ns) give each one installed, by its title ID (a Switch game's begins 01, a Switch 2 game's 04),
// with its name, publisher and version as the console shows them in its language, and its icon, which
// becomes its cover. A game is started by asking the console for it (am's launch of another
// application, which the app has as the game kaiHEN's menu runs in): it starts once the app has ended.
#include "platform.h"
#include "../eden/library.h"
#include "../ps5/log.h"

#include <switch.h>

#include <fmt/format.h>

#include <memory>
#include <vector>

namespace
{
	// the console's error, as it shows one: 2xxx-yyyy
	std::string Shown(Result result)
	{
		return fmt::format("{:04}-{:04}", 2000 + R_MODULE(result), R_DESCRIPTION(result));
	}
}

namespace ps5eden
{
	std::vector<InstalledGame> InstalledGames()
	{
		std::vector<InstalledGame> games;
		if (const Result result = nsInitialize(); R_FAILED(result))
		{
			ps5log::Line("[switch2] the console's games could not be listed (ns: {})", Shown(result));
			return games;
		}
		std::vector<u64> ids;
		std::vector<NsApplicationRecord> records(64);
		for (s32 offset = 0;;)
		{
			s32 count = 0;
			if (R_FAILED(nsListApplicationRecord(records.data(), (s32)records.size(), offset, &count)) || count <= 0)
				break;
			for (s32 i = 0; i < count; i++)
				ids.push_back(records[i].application_id);
			offset += count;
		}
		auto control = std::make_unique<NsApplicationControlData>();
		for (const u64 id : ids)
		{
			// a game the console keeps a record of but has archived or deleted: not listed
			bool installed = false;
			if (R_FAILED(nsIsAnyApplicationEntityInstalled(id, &installed)) || !installed)
				continue;
			u64 size = 0;
			if (R_FAILED(nsGetApplicationControlData(NsApplicationControlSource_Storage, id, control.get(), sizeof(*control), &size)) ||
				size < sizeof(control->nacp))
				continue;
			NacpLanguageEntry* entry = nullptr;
			if (R_FAILED(nsGetApplicationDesiredLanguage(&control->nacp, &entry)) || !entry)
				continue;
			InstalledGame game;
			game.game.titleId = id;
			game.game.path = fmt::format("{}{:016X}", kInstalled, id);
			game.game.name = std::string(entry->name, strnlen(entry->name, sizeof(entry->name)));
			game.game.publisher = std::string(entry->author, strnlen(entry->author, sizeof(entry->author)));
			game.game.versionName = std::string(control->nacp.display_version, strnlen(control->nacp.display_version, sizeof(control->nacp.display_version)));
			game.game.format = (id >> 56) == 0x04 ? "Switch 2" : "Switch";
			game.icon.assign(control->icon, control->icon + (size - sizeof(control->nacp)));
			if (!game.game.name.empty())
				games.push_back(std::move(game));
		}
		nsExit();
		return games;
	}
}

namespace ps5switch2
{
	bool StartGame(uint64_t titleId, std::string& error)
	{
		const Result result = appletRequestLaunchApplication(titleId, nullptr);
		if (R_SUCCEEDED(result))
			return true;
		error = Shown(result);
		return false;
	}
}
