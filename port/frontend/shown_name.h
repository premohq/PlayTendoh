// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: a classic's name as the launcher shows it. A cartridge's game is named by its file, which the
// preservation sets end with its region, languages and revision in brackets, and begin with the name's
// first word rather than its article: "Legend of Zelda, The - A Link to the Past (USA) (Rev 1)". The launcher
// has "The Legend of Zelda - A Link to the Past" and, smaller beside it, "USA · Rev 1". Only what is shown:
// the cheats, the covers, the reports and the order go on by the file's name.
#pragma once
#include <string>
#include <string_view>

namespace ps5shown
{
	struct Name
	{
		std::string name, tags;
	};

	inline Name Of(std::string_view file)
	{
		const auto trimmed = [](std::string_view text) {
			const size_t first = text.find_first_not_of(" _"), last = text.find_last_not_of(" _");
			return first == std::string_view::npos ? std::string_view() : text.substr(first, last - first + 1);
		};
		Name shown;
		std::string_view rest = trimmed(file);
		while (!rest.empty() && (rest.back() == ')' || rest.back() == ']'))
		{
			const size_t open = rest.rfind(rest.back() == ')' ? '(' : '[');
			if (open == std::string_view::npos || trimmed(rest.substr(0, open)).empty())
				break; // a bracket of the name's own
			const std::string_view tag = trimmed(rest.substr(open + 1, rest.size() - open - 2));
			if (!tag.empty() && tag != "!") // [!]: a good dump, nothing to a player
			{
				std::string words;
				for (size_t i = 0; i < tag.size(); i++)
				{
					words += tag[i];
					if (tag[i] == ',' && i + 1 < tag.size() && tag[i + 1] != ' ')
						words += ' '; // En,Fr,De
				}
				shown.tags = shown.tags.empty() ? words : words + " · " + shown.tags;
			}
			rest = trimmed(rest.substr(0, open));
		}
		shown.name = rest;
		// the article back where it is said: at the name's end, or before its second part
		for (const char* article : {"The", "A", "An"})
		{
			const std::string after = std::string(", ") + article;
			const size_t at = shown.name.find(after);
			if (at == std::string::npos || at == 0)
				continue;
			const size_t end = at + after.size();
			if (end != shown.name.size() && shown.name.compare(end, 3, " - ") != 0)
				continue;
			shown.name = std::string(article) + " " + shown.name.substr(0, at) + shown.name.substr(end);
			break;
		}
		return shown;
	}
}
