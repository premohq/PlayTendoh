// SPDX-License-Identifier: GPL-3.0-or-later
// PS5-ECAM: the Setup check. It answers "why doesn't it work?" in one place: storage, the recompilers, each side's games and keys,
// the 3DS's system files, the DS's BIOS and box art, each with its status, what it means and what to
// do, and a QR code to the guide's page about it. It shows on the first start and whenever storage or
// the recompilers fail at start, then the app opens on a side's Library; Settings > Diagnostics opens
// it at any time. Nothing asks which side (5.3): the app opens on the side last used.

#include "shell_internal.h"
#include "../actions.h"
#include "../../app/paths.h"
#include "../../app/updates.h"
#include "../../azahar/azahar.h"
#include "../../eden/library.h"
#include "../../eglantine/launch.h"
#include "../../melonds/melonds.h"
#include "../../ps5/privilege.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <sys/statvfs.h>

namespace ps5shell
{
	using namespace ui::tokens;
	using namespace ps5actions;

	namespace
	{
		constexpr float kListTop = 300, kListWidth = 1000, kRowHeight = 82, kRowGap = 8;
		constexpr float kAsideX = 1196, kAsideWidth = 628, kAsidePad = 36;
		constexpr const char* kSite = "premohq.github.io/PlayTendoh";

		// a page of the step-by-step guide on the project's site (site/guide), as the QR code beside a check
		// opens it: "wii-u#disc-keys"
		std::string Guide(const char* page)
		{
			return std::string("https://premohq.github.io/PlayTendoh/guide/") + page;
		}

		// how many disc keys a keys.txt holds: the lines that start with 32 hex digits, as Cemu reads them
		// (a comment may follow); -1 when it cannot be read. Opened to read only, so it is never emptied.
		int DiscKeyCount(const std::string& file)
		{
			std::FILE* f = std::fopen(file.c_str(), "r");
			if (!f)
				return -1;
			int keys = 0;
			char line[512];
			while (std::fgets(line, sizeof line, f))
			{
				const char* p = line;
				while (*p == ' ' || *p == '\t')
					p++;
				int hex = 0;
				while (hex < 32 && std::isxdigit((unsigned char)p[hex]))
					hex++;
				keys += hex == 32;
			}
			std::fclose(f);
			return keys;
		}

		// another copy of the app's version, from its sce_sys/param.json (tools/package.sh's contentVersion:
		// 05.001.000 is 5.1.0, the patch in hundreds and a letter after it); empty when it cannot be read
		std::string CopyVersion(const std::string& folder)
		{
			std::FILE* f = std::fopen((folder + "/sce_sys/param.json").c_str(), "r");
			if (!f)
				return {};
			char text[8192];
			const size_t length = std::fread(text, 1, sizeof text - 1, f);
			std::fclose(f);
			text[length] = 0;
			const char* at = std::strstr(text, "\"contentVersion\"");
			int major = 0, minor = 0, patch = 0;
			if (!at || !(at = std::strchr(at + 16, ':')) || !(at = std::strchr(at, '"')) ||
				std::sscanf(at + 1, "%d.%d.%d", &major, &minor, &patch) != 3)
				return {};
			std::string version = std::to_string(major) + "." + std::to_string(minor) + "." + std::to_string(patch / 100);
			if (patch % 100 > 0 && patch % 100 <= 26)
				version += (char)('a' + patch % 100 - 1);
			return version;
		}

		std::string FreeSpace(const char* path)
		{
			struct statvfs info{};
			if (statvfs(path, &info) != 0 || info.f_frsize == 0)
				return {};
			const double gigabytes = (double)info.f_bavail * (double)info.f_frsize / 1e9;
			// tr: free space on the PS5's storage, as in 412 GB free
			return TrF("{0} GB free", ps5lang::Decimal(gigabytes, gigabytes >= 10 ? 0 : 1));
		}

		// where a folder is, as a person names it: "USB drive 1 / 3DS"
		std::string Place(const std::string& folder)
		{
			for (const std::string& drive : ConnectedDrives())
				if (folder == drive || folder.starts_with(drive + "/"))
				{
					std::string place = DriveName(drive);
					for (char c : folder.substr(drive.size()))
						place += c == '/' ? std::string(" / ") : std::string(1, c);
					return place;
				}
			return folder;
		}

		// the covers fetched so far, both sides'
		int Covers()
		{
			int covers = 0;
			for (const char* side : {"wiiu", "3ds", "ds"})
			{
				bool ok = false;
				for (const std::string& name : ListEntries(ps5paths::Covers() + "/boxart/" + side, false, ok))
					covers += Lower(name).ends_with(".tga");
			}
			return covers;
		}
	}

	// -- the Setup check ------------------------------------------------------------------------------

	bool Shell::SetupNeeded() const
	{
		const ps5privilege::Result& privileges = ps5privilege::Current();
		return !privileges.filesystem || (!privileges.jit && !privileges.executable);
	}

	void Shell::SetupOpen(bool first)
	{
		m_setupFirst = first;
		// the first start's first question is the language (the PS5's, unless another is chosen)
		m_setupOnLanguage = first && !m_settings.ui.setupDone;
		if (!first)
			m_setupFrom = m_screen == ScreenId::Settings ? ScreenId::Settings : ScreenId::Library;
		else if (!m_settings.ui.setupDone)
		{
			// shown once (and again whenever storage or the recompilers fail at start)
			m_settings.ui.setupDone = true;
			SaveSettings();
		}
		RunChecks();
		// the focus on the first that needs a look
		m_setupRow = 0;
		for (int i = 0; i < (int)m_checks.size(); i++)
			if (m_checks[i].state == 1)
			{
				m_setupRow = i;
				break;
			}
		m_onBar = false;
		Show(ScreenId::Setup);
	}

	void Shell::FinishStart()
	{
		m_setupFirst = false;
		// (a start that went straight to the Setup check has not been asked which layout yet)
		StartAsk([this] { OpenSide(m_side, true); });
	}

	void Shell::RunChecks()
	{
		m_checks.clear();
		const ps5privilege::Result& privileges = ps5privilege::Current();
		const std::string henGuide = Guide("jailbreak#app-jailbreak");

		// where everything is kept
		Check storage{"storage", Tr("Storage")};
		storage.guide = henGuide;
		// tr: what the QR code opens: "Scan it for the HEN setup guide"
		storage.guideTitle = Tr("the HEN setup guide");
		if (privileges.filesystem)
		{
			const std::string free = FreeSpace(ps5paths::Root().c_str());
			storage.state = 0;
			// where the data is when it is on the app's drive (#52); in /data, that /data is open
			storage.detail = Join({ps5paths::Root() == ps5paths::kDefaultRoot ? std::string(Tr("/data is reachable")) : ps5paths::Root(), free}, " · ");
			storage.aboutTitle = Tr("Where everything is kept");
			storage.about = TrF("Settings, saves, caches and logs are kept in {0}, which your HEN unlocks for Playtendoh.",
				ps5paths::Root());
		}
		else
		{
			storage.state = 1;
			storage.detail = Tr("/data can't be reached: nothing can be saved");
			storage.aboutTitle = Tr("Give Playtendoh access to /data");
			storage.about = Tr("Add PPSA99360 to your HEN's app jailbreak list (etaHEN: its app jailbreak list; OnionHEN: the end of "
							   "exact_title_ids in config.ini, with no comma after it), or have elfldr listening on port 9021. Then start "
							   "Playtendoh again.");
		}
		m_checks.push_back(storage);

		// what runs the games' code
		Check recompilers{"recompilers", Tr("Game speed")};
		recompilers.guide = Guide("jailbreak#game-speed");
		recompilers.guideTitle = Tr("the HEN setup guide");
		recompilers.aboutTitle = Tr("Whether games can run at full speed");
		if (privileges.jit || privileges.executable)
		{
			recompilers.state = 0;
			recompilers.detail = privileges.jit ? Tr("JIT memory from your HEN: games run at full speed") :
												  Tr("Executable memory: games run at full speed, no HEN grant needed");
			recompilers.about = Tr("Wii U and 3DS games need special memory from your HEN, or that Playtendoh makes itself, to run at full speed.");
		}
		else
		{
			recompilers.state = 1;
			recompilers.detail = Tr("No JIT memory: Wii U games will run much slower");
			recompilers.about = Tr("Wii U games will run much slower. Add PPSA99360 to your HEN's app jailbreak list, then start Playtendoh again. Settings > Diagnostics shows what it got.");
		}
		m_checks.push_back(recompilers);

		// each side's games: as its last scan found them, else as its folder holds them
		for (int index = 0; index < kSides; index++)
		{
			const System side = (System)index;
			if (!SideShown(side))
				continue; // a side the bar does not offer (Settings > Launcher) has nothing to check
			if (ps5retro::IsRetro(index))
			{
				// the other sides': as the first four's, and their emulator in the package
				const std::string& folder = GamesFolder(side);
				int count = std::max((int)ps5catalog::Games((ps5catalog::System)index).size(), Handheld(side).gameCount);
				bool readable = true;
				if (count <= 0)
				{
					std::string error;
					count = (int)ps5retro::Scan(ps5retro::Of(index).key, folder, error).size();
					readable = error.empty();
				}
				const bool runtime = ps5retro::Available(index, Handheld(side).retroBackend);
				Check games{std::string(ps5launcher::SideName(side)) + "-games", TrF("{0} games", SystemName(side))};
				games.action = Tr("Choose a folder");
				games.state = count > 0 && runtime ? 0 : 1;
				const std::string where = ShortPath(Place(folder), 44);
				games.detail = !runtime ? Tr("This system's emulator is not in this copy of Playtendoh.") :
					count > 0			? TrP(count, "{0} game in {1}", "{0} games in {1}", where) :
					readable			? TrF("None in {0} yet", where) :
										  TrF("{0} cannot be read", where);
				games.games = runtime ? count : 0;
				games.aboutTitle = TrF("{0} games", SystemName(side));
				games.about = TrF("Put this system's games in {0}, or choose any folder, such as one on a USB drive. Subfolders are searched too.", folder);
				const bool porpoise = ps5retro::Is(index, "gamecube") || ps5retro::Is(index, "wii");
				games.guide = Guide(porpoise ? "gamecube-wii#games" : "classics#games");
				// tr: what the QR code opens: "Scan it for the GameCube and Wii page"
				games.guideTitle = porpoise ? Tr("the GameCube and Wii page") : Tr("the classic consoles page");
				m_checks.push_back(games);
				continue;
			}
			const bool n3ds = side == System::N3ds, nds = side == System::Nds, nx = side == System::Switch, nx2 = side == System::Switch2;
			const std::string& folder = GamesFolder(side);
			const int catalogued = (int)ps5catalog::Games((ps5catalog::System)SideIndex(side)).size();
			int count = std::max(catalogued, side == System::WiiU ? m_settings.gameCount : Handheld(side).gameCount);
			bool readable = true;
			if (count <= 0)
			{
				count = n3ds ? Count3dsGames(folder) : nds ? CountDsGames(folder) : nx ? ps5eden::CountGames(folder) : nx2 ? ps5eden::CountGames(folder, true) : CountGames(folder);
				readable = count >= 0;
			}
			// the side's own words, so each keeps its translation
			const char* gamesTitle = n3ds ? Tr("3DS games") : nds ? Tr("DS games") : nx ? Tr("Switch games") : nx2 ? Tr("Switch 2 games") : Tr("Wii U games");
			Check games{std::string(ps5launcher::SideName(side)) + "-games", gamesTitle};
			games.action = Tr("Choose a folder");
			games.state = count > 0 ? 0 : 1;
			games.games = count;
			const std::string where = ShortPath(Place(folder), 44);
			// tr: {1} is a folder
			games.detail = count > 0 ? TrP(count, "{0} game in {1}", "{0} games in {1}", where) :
				readable		   ? TrF("None in {0} yet", where) :
									 TrF("{0} cannot be read", where);
			games.aboutTitle = n3ds ? Tr("Where your 3DS games go") :
				nds					? Tr("Where your DS games go") :
				nx					? Tr("Where your Switch games go") :
									  Tr("Where your Wii U games go");
			games.about = n3ds ? TrF("Put them in {0}, or choose any folder, such as one on a USB drive. Subfolders are searched too. Install CIA files from Settings > Game files.",
									 folder) :
				nds			   ? TrF("Put them in {0}, or choose any folder, such as one on a USB drive. Subfolders are searched too.",
									 folder) :
				nx			   ? TrF("Put .nsp and .xci files in {0}, each alone or in a folder with its update and DLC. You also need your Switch's keys and firmware.",
									 ps5eden::ScanFolder(folder)) :
								 TrF("Put them in {0}, or choose any folder, such as one on a USB drive. Install updates and DLC from Settings > Game files (a .wua already has them).",
									 folder);
			games.chips = n3ds ? std::vector<std::string>{".3ds", ".cci", ".cxi", ".3dsx", ".z3ds", ".cia", ".7z", ".zip"} :
				nds			   ? std::vector<std::string>{".nds", ".srl", ".7z", ".zip"} :
				nx			   ? std::vector<std::string>{".nsp", ".xci"} :
								 std::vector<std::string>{".wua", ".wud", ".wux", Tr("code · content · meta"), ".rpx", ".7z", ".zip"};
			games.guide = Guide(n3ds ? "3ds#games" : nds ? "ds#games" : nx ? "switch#games" : "wii-u#games");
			// tr: what the QR code opens: "Scan it for the Wii U page"
			games.guideTitle = n3ds ? Tr("the 3DS page") : nds ? Tr("the DS page") : nx ? Tr("the Switch page") : Tr("the Wii U page");
			if (nx2)
			{
				games.aboutTitle = Tr("Where your Switch 2 games go");
				games.about = TrF("Put them in {0}, or choose any folder, such as one on a USB drive. Subfolders are searched too.", folder);
				games.chips = {"exefs/main", "romfs/", "base/", "updates/", "dlc/", "firmware/"};
				games.guide = Guide("switch-2#games");
				games.guideTitle = Tr("the Switch 2 page");
			}
			m_checks.push_back(games);
		}

		// the keys encrypted dumps need
		// a keys.txt with no keys in it (an empty one: players saw 5.1.0 empty theirs) says so, rather than "found"
		const bool discKeys = IsFile(ps5paths::DiscKeys());
		const int discKeyCount = discKeys ? DiscKeyCount(ps5paths::DiscKeys()) : 0;
		Check wiiuKeys{"wiiu-keys", Tr("Wii U disc keys")};
		wiiuKeys.state = !discKeys ? 1 : discKeyCount == 0 ? 2 : 0;
		// tr: the Setup check, Wii U disc keys: {0} is how many keys keys.txt holds
		wiiuKeys.detail = !discKeys	   ? std::string(Tr("keys.txt is missing: only encrypted .wud and .wux need it")) :
			discKeyCount == 0		   ? std::string(Tr("keys.txt has no keys: only encrypted .wud and .wux need them")) :
			discKeyCount > 0		   ? TrP(discKeyCount, "keys.txt found · {0} key", "keys.txt found · {0} keys") :
										 std::string(Tr("keys.txt found"));
		wiiuKeys.action = discKeyCount > 0 ? "" : Tr("How to");
		wiiuKeys.aboutTitle = Tr("Keys for encrypted discs");
		wiiuKeys.about = TrF("Encrypted .wud and .wux need their disc keys in {0}/keys.txt, one per line. Other formats need none.",
			ps5paths::CemuRoot());
		wiiuKeys.guide = Guide("wii-u#disc-keys");
		wiiuKeys.guideTitle = Tr("the Wii U page");
		if (SideShown(System::WiiU))
			m_checks.push_back(wiiuKeys);
		// no 3DS keys to check: Azahar's own are built in (tools/build-azahar.sh), and it plays only
		// decrypted games whatever keys it has

		// the 3DS's own files, which only the Home Menu and a few games need. Azahar looks for them in its
		// own files, which only the 3DS side opens (asked from elsewhere, its logging would start and run
		// on beside a Wii U game): elsewhere, the check says what they are for
		ps5emu::Game homeMenu;
		const bool systemFiles =
			ps5azahar::Available() && m_prepared == System::N3ds && ps5azahar::HomeMenu(m_settings.n3ds.region, homeMenu);
		Check system{"3ds-system", Tr("3DS system files")};
		system.state = systemFiles ? 0 : 2;
		system.detail = systemFiles ? Tr("Artic Setup is done: the Home Menu can start") : Tr("Artic Setup copies them from your 3DS, for the Home Menu");
		system.action = systemFiles || !ps5azahar::Available() ? "" : Tr("Artic Base");
		system.aboutTitle = Tr("Your 3DS's own files");
		system.about = Tr("The 3DS Home Menu and a few games need your 3DS's system files. Start the Artic Setup Tool on your 3DS, then Artic Base here.");
		system.guide = Guide("3ds#system-files");
		system.guideTitle = Tr("the 3DS page");
		if (SideShown(System::N3ds))
			m_checks.push_back(system);

		// a DS's own BIOS, which DS games run without (melonDS's FreeBIOS) but a few run better with
		const bool dsBios = ps5melonds::OwnBiosFound();
		Check nds{"ds-bios", "DS BIOS"};
		nds.state = dsBios ? 0 : 2;
		nds.detail = dsBios ? Tr("Your DS BIOS was found and is used") : Tr("Using the built-in BIOS. Your own DS BIOS is optional");
		nds.action = dsBios ? "" : Tr("How to");
		nds.aboutTitle = Tr("Your DS's own BIOS and firmware");
		nds.about = TrF("DS games run on a built-in BIOS and firmware, which most games are fine with. For the few that aren't, put bios7.bin, bios9.bin and firmware.bin from your own DS in {0}/bios. Playtendoh does not include a BIOS.",
			ps5melonds::Root());
		nds.guide = Guide("ds#bios");
		nds.guideTitle = Tr("the DS page");
		if (SideShown(System::Nds))
			m_checks.push_back(nds);

		// the classic consoles' BIOS files, where their emulator in the app reads one from the side's system
		// folder (libretro/game.h): the two that cannot start without theirs, and the ones with a built-in
		// stand-in that use the console's own when it is there
		struct BiosFile
		{
			const char* key; // ps5retro::kSystems'
			const char* file;
			bool needed;
			uintmax_t size; // 0: any
		};
		static constexpr BiosFile kBiosFiles[] = {
			{"fds", "disksys.rom", true, 8192},		   // Mesen's Disk System
			{"satellaview", "BS-X.bin", true, 0},	   // Mesen-S's
			{"gb", "gb_bios.bin", false, 0},		   // mGBA's boot ROMs: its own stand-in without
			{"gbc", "gbc_bios.bin", false, 0},
			{"sgb", "sgb_bios.bin", false, 0},
			{"gba", "gba_bios.bin", false, 0},
			{"pokemini", "bios.min", false, 0},		   // PokeMini's FreeBIOS without
		};
		for (const BiosFile& bios : kBiosFiles)
		{
			const ps5retro::System* system = ps5retro::Find(bios.key);
			const int index = system ? ps5retro::kFirst + (int)(system - ps5retro::kSystems.data()) : -1;
			if (index < 0 || !SideShown((System)index) || !ps5libretro::Plays(index) || Handheld((System)index).retroBackend != 0)
				continue;
			const std::filesystem::path folder = std::filesystem::path(system->data) / "system";
			std::error_code ec;
			const bool found = std::filesystem::is_regular_file(folder / bios.file, ec) && !ec &&
				(bios.size == 0 || (std::filesystem::file_size(folder / bios.file, ec) == bios.size && !ec));
			const std::string name = SystemName((System)index);
			const bool games = !ps5catalog::Games((ps5catalog::System)index).empty() || Handheld((System)index).gameCount > 0;
			Check check{std::string(bios.key) + "-bios", std::string(ps5launcher::SideTitle((System)index)) + " BIOS"};
			// missing and needed is a problem once the console has games; before, as an optional one, it is a note
			check.state = found ? 0 : bios.needed && games ? 1 : 2;
			// tr: the Setup check, a console's BIOS file: {0} is the file's name, {1} the console
			check.detail = found		 ? TrF("{0} found", bios.file) :
						   bios.needed ? TrF("{0} is missing: {1} games need it", bios.file, name) :
										 TrF("Using the built-in BIOS. {0} is optional", bios.file);
			check.action = found ? "" : Tr("How to");
			// tr: the Setup check's panel for a console's BIOS file
			check.aboutTitle = Tr("The console's own BIOS");
			// tr: {0} is a console, {1} its BIOS file's name, {2} the folder it goes in
			check.about = bios.needed ?
				TrF("{0} games need the console's BIOS: put {1} from your own console in {2}. Playtendoh does not include a BIOS.", name, bios.file, folder.string()) :
				TrF("{0} games run on a built-in BIOS, which most games are fine with. To use the console's own, put {1} in {2}. Playtendoh does not include a BIOS.",
					name, bios.file, folder.string());
			check.guide = Guide("classics#bios");
			check.guideTitle = Tr("the classic consoles page");
			m_checks.push_back(check);
		}

		// the Switch's keys and firmware, which Eden needs and none of which come with the app: dumped from
		// the player's own Switch
		const std::string edenFiles = ps5eden::GameFilesFolder();
		const bool nxKeysFile = ps5eden::KeysFound(), nxFirmware = ps5eden::FirmwareFound();
		struct stat keysInfo{};
		const bool nxKeysEmpty = nxKeysFile && stat((edenFiles + "/keys/prod.keys").c_str(), &keysInfo) == 0 && keysInfo.st_size == 0;
		const bool nxKeys = nxKeysFile && !nxKeysEmpty;
		Check switchKeys{"switch-keys", Tr("Switch keys")};
		switchKeys.state = nxKeys ? 0 : 1;
		switchKeys.detail = nxKeys ? Tr("prod.keys found") :
			nxKeysEmpty			   ? Tr("prod.keys is empty: Switch games need your keys in it") :
									 Tr("prod.keys is missing: Switch games need it");
		switchKeys.action = nxKeys ? "" : Tr("How to");
		switchKeys.aboutTitle = Tr("Your Switch's keys");
		switchKeys.about = TrF("Switch games need your own console's keys: prod.keys (and title.keys) from your Switch, in {0}/keys. Playtendoh does not include keys.",
			edenFiles);
		switchKeys.guide = Guide("switch#keys-and-firmware");
		switchKeys.guideTitle = Tr("the Switch page");
		Check switchFirmware{"switch-firmware", Tr("Switch firmware")};
		switchFirmware.state = nxFirmware ? 0 : 1;
		switchFirmware.detail = nxFirmware ? Tr("Firmware found") :
											 Tr("No firmware yet: many games need it to start");
		switchFirmware.action = nxFirmware ? "" : Tr("How to");
		switchFirmware.aboutTitle = Tr("Your Switch's firmware");
		switchFirmware.about = TrF("Many Switch games need firmware: the .nca files from your Switch, in {0}/firmware. Playtendoh does not include firmware.",
			edenFiles);
		switchFirmware.guide = switchKeys.guide;
		switchFirmware.guideTitle = switchKeys.guideTitle;
		if (SideShown(System::Switch))
		{
			m_checks.push_back(switchKeys);
			m_checks.push_back(switchFirmware);
		}
		Check switch2Keys{"switch2-keys", Tr("Switch 2 keys")};
		switch2Keys.state = ps5eglantine::KeysFound() ? 0 : 1;
		switch2Keys.detail = ps5eglantine::KeysFound() ? Tr("prod.keys found for Lichii") : Tr("prod.keys is missing: Lichii needs your own Switch keys");
		switch2Keys.action = ps5eglantine::KeysFound() ? "" : Tr("How to");
		switch2Keys.aboutTitle = Tr("Your Switch 2 keys");
		switch2Keys.about = TrF("Put your own prod.keys in {0}/keys. Playtendoh and Lichii do not include keys.", ps5eglantine::DataFolder());
		switch2Keys.guide = Guide("switch-2#keys-and-firmware");
		switch2Keys.guideTitle = Tr("the Switch 2 page");
		Check switch2Firmware{"switch2-firmware", Tr("Switch 2 firmware")};
		switch2Firmware.state = ps5eglantine::FirmwareFound() ? 0 : 1;
		switch2Firmware.detail = ps5eglantine::FirmwareFound() ? Tr("Firmware found for Lichii") : Tr("Firmware is missing: some games need it");
		switch2Firmware.action = ps5eglantine::FirmwareFound() ? "" : Tr("How to");
		switch2Firmware.aboutTitle = Tr("Your Switch 2 firmware");
		switch2Firmware.about = TrF("Put your own Switch firmware files in {0}/firmware. Playtendoh and Lichii do not include firmware.", ps5eglantine::DataFolder());
		switch2Firmware.guide = switch2Keys.guide;
		switch2Firmware.guideTitle = switch2Keys.guideTitle;
		if (SideShown(System::Switch2))
		{
			m_checks.push_back(switch2Keys);
			m_checks.push_back(switch2Firmware);
		}

		// covers
		Check boxArt{"boxart", Tr("Box art")};
		boxArt.guide = Guide("setup-check#box-art");
		boxArt.guideTitle = Tr("what Playtendoh fetches online");
		boxArt.aboutTitle = Tr("Covers from GameTDB");
		boxArt.about = Tr("Covers for new games come from GameTDB. Offline, game icons are shown and Playtendoh tries again next time.");
		const int covers = Covers();
		if (!m_settings.boxArt)
		{
			boxArt.state = 2;
			boxArt.detail = Tr("Off: the games' icons are shown instead");
			boxArt.action = Tr("Turn on");
		}
		else if (ps5boxart::Answered() == 0)
		{
			boxArt.state = 1;
			boxArt.detail = Tr("GameTDB did not answer: the games' icons are shown instead");
		}
		else
		{
			boxArt.state = 0;
			boxArt.detail = ps5boxart::Answered() == 1 ? TrP(covers, "GameTDB is reachable · {0} cover", "GameTDB is reachable · {0} covers") :
				covers > 0								  ? TrP(covers, "On · {0} cover", "On · {0} covers") :
															std::string(Tr("On: covers download as games are added"));
		}
		m_checks.push_back(boxArt);

		// where each system's files go: together by default, any of them in a folder of its own when picked
		// (Settings > Game files > A folder for each system, app/reorganize.h)
		{
			Check folders{"folders", Tr("System folders")};
			folders.state = 2;
			const ps5reorganize::Layout layout = ps5reorganize::Look(ps5paths::Root(), ps5paths::kDefaultRoot);
			folders.detail = layout.separated.empty() ? TrF("Together in {0}", ps5paths::Root()) :
				// tr: the Setup check: how many of the systems that can move have a folder of their own
				TrP((long long)layout.separated.size(), "{0} system in its own folder", "{0} systems in their own folders");
			folders.action = Tr("Choose");
			folders.aboutTitle = Tr("Where each system's files go");
			folders.about = TrF("Saves, BIOS files and settings for every system are kept together in {0}. You can give the Wii U, 3DS, DS or "
								"Switch a folder of its own instead. Cross shows them, each with its own switch.",
				ps5paths::Root());
			folders.guide = Guide("files");
			// tr: what the QR code opens: "Scan it for where your files go"
			folders.guideTitle = Tr("where your files go");
			m_checks.push_back(folders);
		}

		// another copy of the app in /data/homebrew or a drive's homebrew folder, beside the one running: the
		// home screen's tile can start that one instead, so an older version seems to come back after a
		// restart. Told apart by their eboot.bin, as updates are (ps5paths::RunsFrom: none when the running
		// one cannot be read).
		{
			std::vector<std::string> others;
			for (const std::string& folder : ps5paths::InstallFolders())
				if (IsFile(folder + "/eboot.bin") && !ps5paths::RunsFrom(folder))
					others.push_back(folder);
			if (!others.empty())
			{
				std::string places;
				for (const std::string& folder : others)
					places += (places.empty() ? "" : ", ") + Place(folder);
				const std::string version = CopyVersion(others.front());
				const std::string where = ShortPath(Place(others.front()), 40);
				Check copies{"copies", Tr("Another copy of Playtendoh")};
				copies.state = 1;
				// tr: the Setup check, another copy of the app: {0} is its version, {1} where it is
				copies.detail = version.empty() ? TrF("In {0}: the home screen may start it instead", where) :
												  TrF("{0} in {1}: the home screen may start it instead", version, where);
				copies.aboutTitle = Tr("Why an old version comes back");
				// tr: {0} is where the other copies are
				copies.about = TrF("Playtendoh is also in {0}. The PS5's home screen can start that copy instead of this one, so an older "
								   "version seems to come back after a restart. Keep one: delete the copy you don't use, with FTP or a file manager.",
					places);
				copies.guide = Guide("troubleshooting#old-version");
				copies.guideTitle = Tr("the troubleshooting page");
				m_checks.push_back(copies);
			}
		}
		// 6.0: what needs a look first, then what is optional, then what is ready, each in the order made
		std::stable_sort(m_checks.begin(), m_checks.end(), [](const Check& a, const Check& b) {
			auto rank = [](int state) { return state == 1 ? 0 : state == 2 ? 1 : 2; };
			return rank(a.state) < rank(b.state);
		});
	}

	void Shell::SetupUpdate(const ui::Press& press)
	{
		const int count = (int)m_checks.size();
		switch (press.button)
		{
		case Button::Up:
		case Button::Down:
		{
			const bool down = press.button == Button::Down;
			if (m_setupOnLanguage)
			{
				if (down && count > 0)
				{
					m_setupOnLanguage = false;
					m_setupRow = 0;
					m_feedback.Play(ui::Cue::Focus);
				}
				else
					m_feedback.Play(ui::Cue::Edge, press.repeat);
				break;
			}
			const int next = m_setupRow + (down ? 1 : -1);
			if (next < 0)
			{
				m_setupOnLanguage = true; // the language, above the checks
				m_feedback.Play(ui::Cue::Focus);
			}
			else if (next >= count)
				m_feedback.Play(ui::Cue::Edge, press.repeat);
			else
			{
				m_setupRow = next;
				m_feedback.Play(ui::Cue::Focus);
			}
			break;
		}
		case Button::Cross:
		{
			if (m_setupOnLanguage)
			{
				m_feedback.Play(ui::Cue::Select);
				OpenLanguagePicker(Tr("Setup"));
				break;
			}
			if (m_setupRow >= count || m_checks[m_setupRow].action.empty())
			{
				m_feedback.Play(ui::Cue::Denied);
				break;
			}
			const Check& check = m_checks[m_setupRow];
			m_feedback.Play(ui::Cue::Select);
			if (check.id.ends_with("-games"))
			{
				m_filesSide = ps5launcher::SideNamed(check.id.substr(0, check.id.find('-')));
				FilesOpen(0); // back here when it is done
			}
			else if (check.id == "3ds-system")
				ArticOpen();
			else if (check.id == "folders" && !IsRetro())
			{
				// Settings > Game files, on its A folder for each system
				SettingsOpen("files", true);
				const auto rows = SettingRows("files");
				for (int i = 0; i < (int)rows.size(); i++)
					if (rows[i].opens == "systemfolders")
					{
						m_settingRow = i;
						OpenSubPage(rows[i]);
						break;
					}
			}
			else if (check.id == "boxart")
			{
				m_settings.boxArt = true;
				ps5boxart::SetEnabled(true);
				SaveSettings();
				RunChecks();
			}
			else
				OpenHelp(check.aboutTitle, check.about);
			break;
		}
		case Button::Triangle:
			RunChecks();
			m_feedback.Play(ui::Cue::Select);
			Toast(Tr("Checked again"));
			break;
		case Button::Circle:
			m_feedback.Play(ui::Cue::Back);
			if (m_setupFirst)
				FinishStart();
			else if (m_setupFrom == ScreenId::Library)
				ShowTab(ScreenId::Library);
			else
				SettingsOpen("diagnostics", true);
			break;
		default: break;
		}
	}

	void Shell::SetupDraw(Canvas& canvas)
	{
		if (m_checks.empty())
			RunChecks();
		const int count = (int)m_checks.size();
		m_setupRow = std::clamp(m_setupRow, 0, std::max(0, count - 1));

		// what this is, and how far along: a card of glass with one bar, rather than a dash for each check
		canvas.PushAlpha(Enter(0));
		canvas.Text(Style(kOverlineStyle), kSafeX, 92, m_setupFirst ? Tr("Welcome to Playtendoh") : Tr("Help"), Secondary(), 1100, 1);
		canvas.Text(Style({44, ui::Weight::Bold, 1.1f, -0.8f}), kSafeX, 122, Tr("Let’s check your setup"), kText, 1100, 1);
		const int ready = (int)std::count_if(m_checks.begin(), m_checks.end(), [](const Check& check) { return check.state != 1; });
		const int needs = count - ready;
		{
			const Box card{kSafeX, 206, kListWidth, 64};
			Glass(canvas, card, 32, Surface());
			const uint32_t tone = needs ? kWarn : kGood;
			const Box dot{card.x + 14, card.y + 12, 40, 40};
			canvas.Rect(dot, 20, ui::SetAlpha(tone, 0.18f));
			canvas.Draw(needs ? Icon::Warning : Icon::Check, dot.Inset(9), tone);
			// tr: the Setup check's summary: how many checks need the player, or that every one is ready
			const std::string headline = needs ? TrP(needs, "{0} thing needs you", "{0} things need you") : std::string(Tr("Everything is ready"));
			const ui::TextBlock head = canvas.Text(Style({24, ui::Weight::SemiBold, 1.0f}), dot.Right() + 16, card.CentreY() - 13, headline, kText, 420, 1);
			// tr: the Setup check's summary: {0} checks ready of {1}
			const std::string counted = TrF("{0} of {1} ready", ready, count);
			const float countedW = m_fonts.Width(Style({20, ui::Weight::Medium, 1.0f}), counted);
			canvas.Text(Style({20, ui::Weight::Medium, 1.0f}), card.Right() - 28 - countedW, card.CentreY() - 11, counted, Secondary(), countedW + 1, 1);
			const float barX = dot.Right() + 16 + head.width + 28, barW = card.Right() - 28 - countedW - 24 - barX;
			if (barW > 40)
			{
				canvas.Rect({barX, card.CentreY() - 4, barW, 8}, 4, Wash(0.10f));
				canvas.Rect({barX, card.CentreY() - 4, barW * (count ? (float)ready / count : 1.0f), 8}, 4, tone);
			}
		}

		// the language, at the right: the PS5's own, until another is chosen
		{
			const ui::TextStyle style = Style({24, ui::Weight::Medium, 1.0f});
			const std::string name = m_settings.ui.language.empty() ? TrF("{0} · same as the PS5", ps5lang::NameOf(ps5lang::Current())) :
																	  std::string(ps5lang::NameOf(ps5lang::Current()));
			const float textWidth = std::min(m_fonts.Width(style, name), 520.0f);
			const float width = 28 + 30 + 14 + textWidth + 14 + 24 + 26;
			const Box pill{1920 - kSafeX - width, 132, width, 64};
			const Box drawn = pill.Scaled(1.0f + 0.03f * FocusMix(FocusKey("setup-language"), m_setupOnLanguage));
			Glass(canvas, drawn, drawn.h / 2, m_setupOnLanguage ? Surface2() : Surface());
			canvas.Draw(Icon::Globe, {drawn.x + 28, drawn.CentreY() - 15, 30, 30}, kText);
			canvas.Text(style, drawn.x + 28 + 30 + 14, drawn.CentreY() - 13, name, kText, textWidth + 1, 1);
			canvas.Draw(Icon::ChevronDown, {drawn.Right() - 26 - 24, drawn.CentreY() - 12, 24, 24}, Secondary());
			if (m_setupOnLanguage)
				Focus(drawn, drawn.h / 2);
		}
		canvas.PopAlpha();

		// the checks, in three groups (RunChecks' order): what needs you as full rows, then the optional, then
		// what is ready, each a slimmer row; a group's name above it. The list glides with the focus.
		canvas.PushAlpha(Enter(1));
		canvas.PushOffset(0, (1 - Enter(1)) * 24);
		constexpr float kListBottom = 1080 - 96, kSlim = 60, kGroupGap = 46;
		std::vector<float> tops(count);
		float at = 0;
		int lastGroup = -1;
		for (int i = 0; i < count; i++)
		{
			const int group = m_checks[i].state == 1 ? 0 : m_checks[i].state == 2 ? 1 : 2;
			if (group != lastGroup)
			{
				at += kGroupGap;
				lastGroup = group;
			}
			tops[i] = at;
			at += (group == 0 ? kRowHeight : kSlim) + kRowGap;
		}
		const float listHeight = at - kRowGap;
		const float view = kListBottom - kListTop;
		m_setupScroll.target = count ? std::clamp(tops[m_setupRow] - view * 0.4f, 0.0f, std::max(0.0f, listHeight - view)) : 0.0f;
		m_setupScroll.omega = m_settings.ui.reduceMotion ? 60.0f : kScrollOmega;
		m_setupScroll.Update(m_dt);
		const float listScroll = m_setupScroll.value;
		canvas.PushClip({0, kListTop - 12, kSafeX + kListWidth + 24, kListBottom - kListTop + 24});
		lastGroup = -1;
		for (int i = 0; i < count; i++)
		{
			const Check& check = m_checks[i];
			const int group = check.state == 1 ? 0 : check.state == 2 ? 1 : 2;
			const bool slim = group != 0;
			const Box row{kSafeX, kListTop + tops[i] - listScroll, kListWidth, slim ? kSlim : kRowHeight};
			if (group != lastGroup)
			{
				lastGroup = group;
				int inGroup = 0;
				for (const Check& c : m_checks)
					inGroup += (c.state == 1 ? 0 : c.state == 2 ? 1 : 2) == group;
				// tr: the Setup check's groups: what needs the player, what is optional, what is ready; {0} how many
				const std::string name = group == 0 ? TrF("Needs you · {0}", inGroup) : group == 1 ? TrF("Optional · {0}", inGroup) : TrF("Ready · {0}", inGroup);
				canvas.Text(Style(kOverlineStyle), row.x + 6, row.y - 32, name, group == 0 ? kWarn : Tertiary(), 600, 1);
			}
			const bool focused = i == m_setupRow && !m_setupOnLanguage;
			Glass(canvas, row, slim ? 18 : kRadiusCard, focused ? Surface2() : slim ? ui::WithAlpha(Surface(), 0.7f) : Surface(), focused ? 1.0f : 0.6f);
			if (focused && !m_settings.ui.highContrast)
				canvas.Rect(row, slim ? 18 : kRadiusCard, ui::SetAlpha(Accent(), LightGround() ? 0.07f : 0.10f));
			// its status
			const uint32_t colour = check.state == 0 ? kGood : check.state == 1 ? kWarn : Tertiary();
			const float iconSize = slim ? 34 : 44;
			const Box icon{row.x + 20, row.CentreY() - iconSize * 0.5f, iconSize, iconSize};
			canvas.Rect(icon, iconSize * 0.5f, check.state == 2 ? Wash(0.08f) : ui::SetAlpha(colour, 0.16f));
			canvas.Draw(check.state == 0 ? Icon::Check : check.state == 1 ? Icon::Warning : Icon::Dash, icon.Inset(slim ? 8 : 10), colour);
			// what Cross does, on the right (a ready row's, only while it has the focus)
			float right = row.Right() - 28;
			if (!check.action.empty() && (!slim || focused || group == 1))
			{
				const ui::TextBlock action = m_fonts.Layout(Style({20, ui::Weight::SemiBold, 1.0f}), check.action, 280, 1);
				right -= action.width;
				canvas.Text(action, right, row.CentreY() - action.height * 0.5f, focused ? kText : Secondary());
				if (focused)
				{
					canvas.Draw(Icon::Cross, {right - 36, row.CentreY() - 13, 26, 26}, kText);
					right -= 36;
				}
				right -= 24;
			}
			// what it is, and what was found: under it on a full row, after it on a slim one
			const float tx = icon.Right() + 20;
			if (slim)
			{
				const ui::TextBlock title = canvas.Text(Style({24, ui::Weight::SemiBold, 1.0f}), tx, row.CentreY() - 12, check.title, kText,
					std::max(100.0f, (right - tx) * 0.45f), 1);
				canvas.Text(Style({20, ui::Weight::Regular, 1.0f}), tx + title.width + 16, row.CentreY() - 10, check.detail, Secondary(),
					std::max(60.0f, right - tx - title.width - 16), 1);
			}
			else
			{
				canvas.Text(Style({24, ui::Weight::SemiBold, 1.2f}), tx, row.y + 11, check.title, kText, std::max(100.0f, right - tx), 1);
				canvas.Text(Style({20, ui::Weight::Regular, 1.25f}), tx, row.y + 45, check.detail, Secondary(), std::max(100.0f, right - tx), 1);
			}
			if (focused)
				Focus(row, slim ? 18 : kRadiusCard);
		}
		canvas.PopClip();
		canvas.PopOffset();
		canvas.PopAlpha();
		if (count == 0)
			return;

		// the focused check, beside the list: what it means, what to do, and the guide's page (the
		// language's has none)
		Check language{"language", Tr("Language")};
		language.aboutTitle = Tr("The menus' language");
		language.about = Tr("Playtendoh uses your PS5's language. Cross chooses another; you can change it any time in Settings > Language.");
		const Check& check = m_setupOnLanguage ? language : m_checks[m_setupRow];
		const float inner = kAsideWidth - 2 * kAsidePad;
		const ui::TextBlock heading = m_fonts.Layout(Style({32, ui::Weight::SemiBold, 1.2f}), check.aboutTitle, inner, 2);
		const ui::TextBlock about = m_fonts.Layout(Style({20, ui::Weight::Regular, 1.55f}), check.about, inner, 9);
		float chipsHeight = 0;
		{
			float cx = 0;
			int lines = check.chips.empty() ? 0 : 1;
			for (const std::string& chip : check.chips)
			{
				const float width = m_fonts.Width(Style({20, ui::Weight::SemiBold, 1.0f}), chip) + 32;
				if (cx > 0 && cx + width > inner)
				{
					cx = 0;
					lines++;
				}
				cx += width + 8;
			}
			chipsHeight = lines ? lines * 38 + (lines - 1) * 8 + 18 : 0;
		}
		const float qr = check.guide.empty() ? 0.0f : 150.0f;
		const float height = kAsidePad + 18 + 10 + heading.height + 14 + about.height + chipsHeight + (qr > 0 ? 28 + 2 + 26 + qr : 0.0f) + kAsidePad;
		const Box aside{kAsideX, kListTop + 10, kAsideWidth, height};
		canvas.PushAlpha(Enter(2));
		canvas.PushOffset((1 - Enter(2)) * 30, 0);
		canvas.Shadow(aside, kRadiusSheet, 24, 70, 0x40000000);
		Glass(canvas, aside, kRadiusSheet, m_settings.ui.highContrast ? kInk2 : ui::SetAlpha(kInk1, 0.80f));
		float y = aside.y + kAsidePad;
		const float ax = aside.x + kAsidePad;
		canvas.Text(Style(kOverlineStyle), ax, y, check.title, Secondary(), inner, 1);
		y += 18 + 10;
		canvas.Text(heading, ax, y, kText);
		y += heading.height + 14;
		canvas.Text(about, ax, y, Secondary());
		y += about.height;
		if (!check.chips.empty())
		{
			y += 18;
			float cx = ax;
			for (const std::string& chip : check.chips)
			{
				const float width = m_fonts.Width(Style({20, ui::Weight::SemiBold, 1.0f}), chip) + 32;
				if (cx > ax && cx + width > ax + inner)
				{
					cx = ax;
					y += 38 + 8;
				}
				Chip(canvas, cx, y, chip);
				cx += width + 8;
			}
			y += 38;
		}
		if (qr <= 0)
		{
			canvas.PopOffset();
			canvas.PopAlpha();
			return;
		}
		y += 28;
		canvas.Rect({ax, y, inner, 1.5f}, 0, kLine);
		y += 2 + 26;
		auto code = m_qrCodes.find(check.guide);
		if (code == m_qrCodes.end())
			code = m_qrCodes.emplace(check.guide, ui::QrCode(check.guide)).first;
		ui::DrawQr(canvas, code->second, {ax, y, qr, qr}, 12);
		const float tx = ax + qr + 24, tw = aside.Right() - kAsidePad - tx;
		const ui::TextBlock guideTitle = m_fonts.Layout(Style({24, ui::Weight::SemiBold, 1.3f}), Tr("The guide, on your phone"), tw, 2);
		// tr: {0} is what the QR code opens ("the HEN setup guide"), {1} the site
		const ui::TextBlock guideText =
			m_fonts.Layout(Style({20, ui::Weight::Regular, 1.5f}), TrF("Scan it for {0}: {1}", check.guideTitle, kSite), tw, 4);
		const float ty = y + (qr - guideTitle.height - 6 - guideText.height) * 0.5f;
		canvas.Text(guideTitle, tx, ty, kText);
		canvas.Text(guideText, tx, ty + guideTitle.height + 6, Secondary());
		canvas.PopOffset();
		canvas.PopAlpha();
	}

	// -- what the Setup check stands on: the sides, meeting at the seam -----------------

	void Shell::DrawBrandBackdrop(Canvas& canvas, float seam)
	{
		const Box screen{0, 0, 1920, 1080};
		// the banner's dark brown over a dark theme; a theme with its own motif, or a light one, its own inks
		const bool themed = ui::CurrentMotif() != ui::Motif::Side, light = ui::LightTheme();
		canvas.LinearGradient(screen, 0, themed || light ? kInk1 : 0xff160c08, kInk0, 0, 0, 0, 1080);
		// the Wii U's blue far behind the left, the 3DS's gold behind the right, as the banner has them, and
		// the DS's green rising from below the middle (the theme's colours for them)
		const uint32_t wiiu = themed || light ? kWiiu : 0xffdf9f3b;
		canvas.RadialGradient(screen, 0, ui::SetAlpha(wiiu, 0.30f), ui::SetAlpha(wiiu, 0), 0.18f * 1920, 0.40f * 1080, 605, 529);
		canvas.RadialGradient(screen, 0, ui::SetAlpha(kN3ds, 0.20f), ui::SetAlpha(kN3ds, 0), 0.88f * 1920, 0.60f * 1080, 605, 529);
		canvas.RadialGradient(screen, 0, ui::SetAlpha(kNds, 0.14f), ui::SetAlpha(kNds, 0), 0.5f * 1920, 1.05f * 1080, 700, 420);
		if (themed)
		{
			// a theme's own motif across the whole screen, no seam
			if (ui::CurrentMotif() == ui::Motif::Eden)
				DrawEden(canvas, 0.8f);
		}
		else
		{
			// bubbles on the one side of the seam, waves on the other
			canvas.PushClip({0, 0, seam, 1080});
			DrawBubbles(canvas, 0.6f);
			canvas.PopClip();
			canvas.PushClip({seam, 0, 1920 - seam, 1080});
			DrawWaves(canvas, 0.8f);
			canvas.PopClip();
			// the seam itself: a line of light, or of ink on a light theme, where light would not show
			const uint32_t line = light ? ui::SetAlpha(kText, 0.16f) : 0x38ffffff, clear = ui::SetAlpha(line, 0);
			canvas.LinearGradient({seam - 1, 0, 2, 540}, 0, clear, line, seam, 0, seam, 540);
			canvas.LinearGradient({seam - 1, 540, 2, 540}, 0, line, clear, seam, 540, seam, 1080);
		}
		if (!m_settings.ui.highContrast)
			canvas.Grain(screen, 0x0cffffff);
		if (!light) // the edges darkened, behind a dark theme's light text
			canvas.RadialGradient(screen, 0, 0x00000000, 0x8c000000, 960, 432, 1248, 1026, 0.55f);
	}
}
