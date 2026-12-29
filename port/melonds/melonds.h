// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PS5-ECAM: melonDS's core on the PS5, as Azahar's is (port/azahar/azahar.h): a DS game from the
// DS side, with the DS side's settings (nds: its screens, border, sound, controls and the ds... ones)
// and the game's own over them, on melonDS's software renderer, its two screens shown on VideoOut
// (screens.h), the DualSense as the DS, the sound through AudioOut, and the handhelds' in-game menu
// (ps5ingame3ds) over it. The launcher includes this header, so it names no melonDS type.
//
// Its data is under Root():
//   saves/<game file>.sav     the game's save, as melonDS keeps it (a .sav beside the game is taken
//                             the first time)
//   states/<game file>.ml1-5  save states, melonDS's own format
//   cheats/<game file>.mch    cheats, melonDS's own format (or the .mch beside the game)
//   bios/                     a DS's own bios7.bin, bios9.bin and firmware.bin, when there; without
//                             them melonDS's own replacements run the game (FreeBIOS). A DSi's own
//                             files (kDsiFiles), which DSi games need: they play as a DSi

#pragma once

#include "../app/emulator.h"
#include "../app/paths.h"
#include "../frontend/settings.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ps5melonds
{
	inline std::string Root() { return ps5paths::MelonDs(); }

	// Whether this build has melonDS's core.
	bool Available();

	// melonDS's core with the DS side's settings (the game's own over them), the screens on
	// VideoOut, then the game. False, with a reason, when it cannot start.
	bool LaunchGame(const ps5emu::Game& game, const ps5settings::N3ds& settings, std::string& error);
	// Runs while the game does. Returns when the player asks for the library.
	void RunGame();
	// Before LaunchGame: whether the game goes on from the state its last quit saved (Resume where you
	// left off, ps5saves::ResumeState). Either way, quitting to the library saves one
	void SetResume(bool resume);
	// The next game starts with none of its cheats (app/safe_start.h)
	void SetSafe(bool safe);
	// Whether the last LaunchGame took VideoOut: after a failure from there on, only a fresh process
	// can show the launcher again.
	bool CoreTouched();
	// Whether a DS's own BIOS and firmware are in Root()/bios (the Setup check's)
	bool OwnBiosFound();

	// A DSi's own files, which a game made for the DSi alone needs (melonDS plays it only as a DSi), in the
	// DS's BIOS folder (ps5paths::NdsBios()), named as RetroArch's melonDS names them (melonDS's own frontend
	// has no names for them), at the sizes melonDS takes (0: any)
	struct DsiFile
	{
		const char* name;
		uint64_t size;
	};
	inline constexpr DsiFile kDsiBios9{"dsi_bios9.bin", 0x10000};		// its ARM9 BIOS
	inline constexpr DsiFile kDsiBios7{"dsi_bios7.bin", 0x10000};		// its ARM7 BIOS, which holds the NAND's key
	inline constexpr DsiFile kDsiFirmware{"dsi_firmware.bin", 0x20000}; // its firmware
	inline constexpr DsiFile kDsiNand{"dsi_nand.bin", 0};				// its NAND, with the footer its dump tools add
	inline constexpr DsiFile kDsiFiles[] = {kDsiBios9, kDsiBios7, kDsiFirmware, kDsiNand};
	// Those of kDsiFiles that are not in the BIOS folder at their size (the Setup check's), by name
	std::vector<std::string> DsiFilesMissing();
}
