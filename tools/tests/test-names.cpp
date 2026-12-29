// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// The games' names in the menus' language (port/app/gameinfo.cpp's LocalName and LocalDiscName) from the table the
// app ships, and the language a Switch game's own names are taken in. Arguments: port/app/gametdb, port/lang.
#include "app/gameinfo.h"
#include "app/lang.h"
#include "ps5/log.h"
#include "retro/registry.h"

#include <cstdio>
#include <set>
#include <string>

namespace ps5log
{
	void Write(std::string_view) {}
}
extern "C" int32_t sceSystemServiceParamGetInt(int32_t, int32_t*) { return -1; }

static int s_failed = 0;

static void Check(bool ok, const std::string& what)
{
	std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what.c_str());
	s_failed += !ok;
}

static void Is(const std::string& got, const std::string& wanted, const std::string& what)
{
	Check(got == wanted, what + (got == wanted ? std::string() : ": \"" + got + "\", not \"" + wanted + "\""));
}

int main(int argc, char* argv[])
{
	if (argc != 3)
		return 2;
	ps5gameinfo::SetFolder(argv[1]);
	ps5lang::SetFolder(argv[2]);
	using ps5gameinfo::LocalDiscName;
	using ps5gameinfo::LocalName;

	const std::string zelda = "Legend of Zelda, The - A Link to the Past (USA)";
	ps5lang::Load("en-US");
	Is(LocalName("snes", zelda), "", "English: the file's name");
	Is(LocalDiscName("RMCE01", "Mario Kart Wii (USA)", "Mario Kart Wii"), "", "English: the disc's");

	ps5lang::Load("ja");
	Is(LocalName("snes", zelda), "ゼルダの伝説 神々のトライフォース", "Japanese: a classic, its file as the preservation sets name it");
	Is(LocalName("snes", "The Legend of Zelda - A Link to the Past"), "ゼルダの伝説 神々のトライフォース", "and as a player writes it");
	Is(LocalName("fds", "Super Mario Bros. 2 (Japan)"), "スーパーマリオブラザーズ2", "the Disk System's Super Mario Bros. 2");
	Is(LocalName("nes", "Super Mario Bros. 2 (USA)"), "スーパーマリオUSA", "and the NES's, another game");
	Is(LocalName("fds", "Metroid (Japan)"), "メトロイド", "a Disk System game the NES has too");
	Check(!LocalName("gbc", "Tetris (World)").empty(), "a Game Boy game in the Game Boy Color's list");
	Is(LocalName("snes", "A Game Nobody Made (USA)"), "", "a game the table lacks: the file's name");
	Is(LocalName("snes", "Zelda, my first run"), "", "a name of the player's own stays");
	Is(LocalName("snes", ""), "", "no name");
	Is(LocalName("", zelda), "", "a side with no table");
	Is(LocalDiscName("RMCE01", "Mario Kart Wii (USA) (En,Fr,Es)", "Mario Kart Wii"), "マリオカートWii", "an American disc");
	Is(LocalDiscName("RMCP01", "Mario Kart Wii", "Mario Kart Wii"), "マリオカートWii", "and a European one");
	Is(LocalDiscName("RMCE01", "CTGP Revolution", "Mario Kart Wii"), "", "a hack with the game's ID keeps its name");
	Is(LocalDiscName("RMCE01", "", "Mario Kart Wii"), "", "a disc with no name");
	Is(LocalDiscName("RMC", "Mario Kart Wii", "Mario Kart Wii"), "", "no disc's ID");

	const std::string red = "Pokemon - Red Version (USA, Europe) (SGB Enhanced)";
	ps5lang::Load("fr");
	const std::string french = LocalName("gb", red);
	Check(french.find("Rouge") != std::string::npos, "French: " + french);
	Is(LocalName("gba", "Pokemon - Emerald Version (USA, Europe)"), "Pokémon Émeraude", "a French name a few letters from the English one");
	ps5lang::Load("fr-CA");
	Is(LocalName("gb", red), french, "Canadian French: France's");
	ps5lang::Load("tr");
	Is(LocalName("gb", red), "", "a language the table has no names in: the file's name");

	// each side's own table, and the Switch's names in every language it numbers
	const std::set<std::string> systems = {"nes", "fds", "snes", "n64", "gb", "gbc", "gba", "vb", "mini", "gw"};
	for (int side = ps5retro::kFirst; side < ps5retro::kFirst + (int)ps5retro::kSystems.size(); side++)
	{
		const std::string key(ps5retro::Of(side).key), names = ps5retro::Names(side);
		const bool disc = key == "gamecube" || key == "wii";
		Check(disc ? names.empty() : systems.count(names) == 1, key + ": " + (disc ? "by its discs' IDs" : names));
	}
	std::set<int> numbers;
	for (const char* code : {"en-US", "en-GB", "ja", "fr", "de", "es-419", "es", "it", "nl", "fr-CA", "pt-PT", "ru", "ko", "zh-Hant", "zh-Hans", "pt-BR"})
	{
		ps5lang::Load(code);
		if (ps5lang::Current() == code)
			numbers.insert(ps5lang::SwitchLanguage());
		else
			std::printf("SKIP  %s: not a language of the menus\n", code);
	}
	Check(numbers.count(0) && numbers.count(2) && numbers.count(9) && numbers.count(14) && *numbers.rbegin() == 15, "the Switch's languages");
	ps5lang::Load("pl");
	Check(ps5lang::SwitchLanguage() == 0, "one the Switch has not: American English");
	std::printf("%d failed\n", s_failed);
	return s_failed ? 1 : 0;
}
