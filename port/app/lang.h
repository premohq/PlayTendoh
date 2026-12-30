// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PS5-ECAM: the languages. Every word the launcher and the in-game menus
// show is English in the code, and is looked up in the language's string table: assets/lang/<code>.po,
// gettext's format, made from the code and checked by tools/lang.py. The table is read as the app
// starts, in the PS5's own language unless Settings > Language names another, and again
// whenever that setting changes. A string a table lacks stays English, so nothing is ever blank.
//
//   Tr("Settings")                        a word or a sentence, in the language
//   TrC("border", "Shell")                when the English means more than one thing: what it is here
//   TrF("Installed: {0}", version)        with something in it; {0}, {1} go where the language puts them
//   TrP(count, "{0} game", "{0} games")   a number, in the language's plural forms ({0} is the number)
//   TrMark("Top above bottom")            a name in a table, for Tr to look up where it is shown
//
// Tables stay loaded once read, so what Tr returned stays valid when the language changes.

#pragma once

#include <fmt/format.h>

#include <cstdint>
#include <cstring>
#include <exception>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace ps5lang
{
	struct Language
	{
		const char* code; // as its table is named: "de", "pt-BR", "zh-Hans"
		const char* name; // in its own words: "Deutsch"
		int system;		  // the PS5's number for it (sceSystemServiceParamGetInt's language)
	};
	// Every language the PS5 offers, in the order Settings lists them
	const std::vector<Language>& Languages();
	// A language's own name ("Deutsch"); the code itself when it is not one of them
	const char* NameOf(const std::string& code);

	// The PS5's language, as a code ("en-GB" when it cannot be read)
	std::string SystemLanguage();
	// The language a setting asks for: its code, or the PS5's when it is empty or unknown
	std::string Resolve(const std::string& setting);
	// Reads the language's table (and the table it builds on: fr-CA's is fr's). False, with English
	// in its place, when there is none.
	bool Load(const std::string& setting);
	// Where the tables are: the app's assets/lang (the preview's port/lang)
	void SetFolder(std::string folder);
	const std::string& Current(); // the code in use
	// The language in use as Nintendo's consoles number theirs, for a game's own name in it (a Wii U
	// game's meta.xml, a 3DS game's SMDH, a DS game's banner): 0 Japanese, 1 English, 2 French,
	// 3 German, 4 Italian, 5 Spanish, 6 Chinese, 7 Korean, 8 Dutch, 9 Portuguese, 10 Russian,
	// 11 Traditional Chinese; English for a language they never had. Safe from any thread.
	int NintendoLanguage();
	// The same as the Switch numbers the names in a game's control data: 0 American English, 1 British English,
	// 2 Japanese, 3 French, 4 German, 5 Latin American Spanish, 6 Spanish, 7 Italian, 8 Dutch, 9 Canadian French,
	// 10 Portuguese, 11 Russian, 12 Korean, 13 Traditional Chinese, 14 Simplified Chinese, 15 Brazilian Portuguese
	int SwitchLanguage();
	bool RightToLeft();			  // Arabic's

	const char* Tr(const char* english);
	std::string Tr(const std::string& english);
	const char* TrC(const char* context, const char* english);
	std::string TrC(const char* context, const std::string& english);
	// Whether the app runs on a PS5. Its words name the PS5 and the DualSense there; on a computer and on the
	// Switch 2 (docs/DESKTOP.md, docs/SWITCH2.md) the same sentence names "this system" and "your controller",
	// written beside the PS5's so both are translated: kOnPs5 ? Tr("... the PS5 ...") : Tr("... this system ...")
#if defined(PLAYTENDEUX_DESKTOP) || defined(PLAYTENDEUX_SWITCH2)
	constexpr bool kOnPs5 = false;
#else
	constexpr bool kOnPs5 = true;
#endif

	// A platform's own words: its app's assets/lang/platform/<language>.po (a PC's are pc/lang), by the English
	// written here, laid over the language's table. They name a button of the controller as [Cross], [Options]
	// or [touchpad], which is shown as the one in hand has it: names, a set for each kind of controller, and
	// which of them is in hand (at any time, from any thread). "@Cross": as this language calls the DualSense's.
	// The PS5's app packages none, and has nothing of it
	void SetButtonNames(std::vector<std::vector<std::pair<std::string, std::string>>> names); // before Load
	void SetButtons(int set);
	// One set more, for a keyboard whose keys the player changed, on the launcher's thread: its number. The strings
	// already given out stay as they are; past some sixty the oldest of these gives its place
	int AddButtonNames(const std::vector<std::pair<std::string, std::string>>& names);

	constexpr const char* TrMark(const char* english) { return english; }
	constexpr const char* TrMarkC(const char*, const char* english) { return english; }

	// A sentence with a folder in it as Windows writes one, what the sentence adds to it too ("{0}/keys")
	inline void OwnSlashes([[maybe_unused]] std::string& text, [[maybe_unused]] std::string_view folder)
	{
#if defined(PLAYTENDEUX_DESKTOP) && defined(_WIN32)
		if (folder.size() < 3 || folder[1] != ':' || (folder[2] != '/' && folder[2] != '\\'))
			return;
		for (size_t at = text.find(folder); at != std::string::npos; at = text.find(folder, at))
			for (const size_t end = at + folder.size(); at < text.size() && (at < end || !std::strchr(" ,;:()\"\n", text[at])); at++)
				if (text[at] == '/')
					text[at] = '\\';
#endif
	}

	namespace detail
	{
		template<typename Arg>
		void OwnSlashesOf(std::string& text, const Arg& value)
		{
			if constexpr (std::is_convertible_v<const Arg&, std::string_view>)
				OwnSlashes(text, value);
		}

		const char* Plural(long long count, const char* context, const char* one, const char* other);

		// Formatted here, with the fmt of the code that asks (Azahar's tree has its own, whose types
		// cannot cross into lang.cpp's): a table's mistake (a brace too many) costs the line nothing,
		// the English is formatted instead
		template<typename... Args>
		std::string Format(const char* pattern, const char* english, const Args&... args)
		{
			try
			{
				std::string text = fmt::vformat(pattern, fmt::make_format_args(args...));
				(OwnSlashesOf(text, args), ...);
				return text;
			}
			catch (const std::exception&)
			{
			}
			try
			{
				return fmt::vformat(english, fmt::make_format_args(args...));
			}
			catch (const std::exception&)
			{
				return english;
			}
		}
	}

	template<typename... Args>
	std::string TrF(const char* english, const Args&... args)
	{
		return detail::Format(Tr(english), english, args...);
	}

	template<typename... Args>
	std::string TrFC(const char* context, const char* english, const Args&... args)
	{
		return detail::Format(TrC(context, english), english, args...);
	}

	template<typename... Args>
	std::string TrP(long long count, const char* one, const char* other, const Args&... args)
	{
		return detail::Format(detail::Plural(count, nullptr, one, other), count == 1 ? one : other, count, args...);
	}

	// Items as the language lists them: "Action, Adventure" ("アクション、アドベンチャー")
	std::string List(const std::vector<std::string>& items);
	// Numbers as the language writes them: a percentage ("50 %", "%50"), a decimal ("0,4"), seconds
	std::string Percent(long long value);
	std::string Decimal(double value, int decimals);
	std::string Seconds(double value, int decimals);
	// Dates as the language writes them: a game's release (a full date, or a month and year), and
	// when a save state was made (a short date and the time)
	std::string Date(int year, int month, int day);
	std::string MonthAndYear(int year, int month);
	std::string ShortDateTime(int month, int day, int hour, int minute);

	// The characters of what the in-game menus say, in the language in use (their fonts are made
	// with these only: 7.7)
	std::u32string MenuCharacters();

	// The font the in-game menus take what Lexend lacks from (a CJK title's, a Russian menu's): one
	// of the console's, which the launcher chose as it handed over to the game. Empty: none needed.
	struct MenuFont
	{
		std::string path;
		int face = 0; // in a collection (.ttc)
	};
	void SetMenuFont(const MenuFont& font);
	const MenuFont& GetMenuFont();
}
