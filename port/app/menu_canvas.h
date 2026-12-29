// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PS5-ECAM: the in-game menus' look, the Wii U's (ingame.cpp), the 3DS's (ingame3ds.cpp) and the Switch's
// (port/eden/ingame.cpp): the launcher's, drawn with ImGui on the launcher's 1920x1080 layout scaled to
// the screen. Its colours are the launcher's tokens (port/ui/tokens.json), its type Lexend
// (tools/render-menu-fonts.py's three weights), its focus the launcher's double ring. In a game there
// is no glass: panels are ink at 92 %, with no blur (4.2, rule 11).

#pragma once

#include "keyboard.h"
#include "loading_layout.h"
#include "menu_access.h"
#include "lang.h"
#include "paths.h"
#include "prerelease.h"
#include "../ui/text.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace ps5menu
{
	constexpr ImU32 Colour(uint32_t rgb, uint8_t alpha = 255)
	{
		return IM_COL32(rgb >> 16, (rgb >> 8) & 255, rgb & 255, alpha);
	}

	inline ImU32 Fade(ImU32 colour, float alpha)
	{
		const float a = ((colour >> IM_COL32_A_SHIFT) & 255) * std::clamp(alpha, 0.0f, 1.0f);
		return (colour & ~IM_COL32_A_MASK) | ((ImU32)(a + 0.5f) << IM_COL32_A_SHIFT);
	}

	// The characters the menus' fonts are made with: Latin-1 and the dashes,
	// quotes, bullet, ellipsis and angle quotes, then only those the language's words, its keyboard's
	// keys (app/keyboard.h) and the game's name have besides, so a menu in English costs what it always
	// did. Lexend has the Latin ones (tools/render-menu-fonts.py), the console's font the rest
	// (MenuFont). Kept: ImGui's atlases read them as they are built.
	inline const ImWchar* GlyphRanges(const std::string& title)
	{
		static std::vector<ImWchar> ranges;
		ranges = {0x0020, 0x00ff, 0x2010, 0x2027, 0x2039, 0x203a};
		std::u32string extra = ps5lang::MenuCharacters();
		extra += ps5keyboard::Characters(ps5lang::Current());
		extra += ui::Decode(title);
		extra += ui::Upper(extra, ps5lang::Current() == "tr"); // the badges' capitals
		std::sort(extra.begin(), extra.end());
		extra.erase(std::unique(extra.begin(), extra.end()), extra.end());
		for (char32_t c : extra)
			if (c > 0xff && c <= 0xffff && !(c >= 0x2010 && c <= 0x2027) && c != 0x2039 && c != 0x203a && c != 0x200b)
				ranges.insert(ranges.end(), {(ImWchar)c, (ImWchar)c});
		// Arabic is drawn in its joined forms (Canvas::Shaped): the presentation forms its letters take
		if (ui::HasRightToLeft(extra))
			ranges.insert(ranges.end(), {(ImWchar)0xfe70, (ImWchar)0xfefc});
		ranges.push_back(0);
		return ranges.data();
	}

	// The console's font for what Lexend lacks (a Russian menu's Cyrillic, a Japanese title's kanji),
	// as the launcher chose it (ps5lang::GetMenuFont), read once and kept: ImGui's atlases read it as
	// they are built. Empty when the menus need none.
	inline const std::vector<unsigned char>& MergeFont(int& face)
	{
		static std::vector<unsigned char> data;
		static bool read = false;
		const ps5lang::MenuFont& font = ps5lang::GetMenuFont();
		face = font.face;
		if (!read && !font.path.empty())
		{
			read = true;
			std::ifstream in(font.path, std::ios::binary);
			data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
		}
		return data;
	}

	// The three weights, as the menus' files name them (assets/ui/fonts)
	enum class Weight
	{
		Regular = 1,
		Medium = 2,
		SemiBold = 3
	};
	inline const char* WeightFile(Weight weight)
	{
		switch (weight)
		{
		case Weight::Medium: return "Lexend-Medium.ttf";
		case Weight::SemiBold: return "Lexend-SemiBold.ttf";
		default: return "Lexend-Regular.ttf";
		}
	}

	// A weight's file, read once and kept: ImGui's atlases read it as they are built. Empty when it
	// is missing, and the menus fall back on the console's own font.
	inline const std::vector<unsigned char>& FontFile(Weight weight)
	{
		static std::vector<unsigned char> files[4];
		static bool read[4] = {};
		const int i = std::clamp((int)weight, 1, 3);
		if (!read[i])
		{
			read[i] = true;
			std::ifstream in(ps5paths::Assets() + "/ui/fonts/" + WeightFile(weight), std::ios::binary);
			files[i].assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
		}
		return files[i];
	}

	// A side's colours: the launcher's tokens, with the Wii U's sky or the 3DS's sand as the accent.
	// The names before ink are those the menus have always used.
	struct Palette
	{
		ImU32 title, text, copy, accent, kicker, line;
		ImU32 panel, panelEdge, row, rowEdge, focus, focusEdge, dim;
		ImU32 ink, faint, accentInk, bad, good;
	};
	constexpr Palette Side(uint32_t accent, uint32_t accentInk)
	{
		return {Colour(0xf5f7fb), Colour(0xf5f7fb), Colour(0xf5f7fb, 0xb3), Colour(accent), Colour(accent), Colour(0xffffff, 0x17),
			Colour(0x0a0f1b, 0xeb), Colour(0xffffff, 0x1a), Colour(0xffffff, 0x0e), Colour(0xffffff, 0x1a), Colour(0xffffff, 0x16),
			Colour(0xffffff), Colour(0x03050a, 0x9e), Colour(0x05070d), Colour(0xf5f7fb, 0x75), Colour(accentInk), Colour(0xff7272),
			Colour(0x3dd6a3)};
	}
	// A side's dark palette from its colours as they are drawn (a light sheet's Buttons page, on the game)
	inline Palette SideOf(ImU32 accent, ImU32 accentInk)
	{
		Palette p = Side(0, 0);
		p.accent = p.kicker = accent;
		p.accentInk = accentInk;
		return p;
	}
	constexpr Palette kBlue = Side(0x5aa9ff, kBlueInk);
	constexpr Palette kGold = Side(0xf4b63f, kGoldInk);
	constexpr Palette kGreen = Side(0x7ed957, kGreenInk); // the DS side's melon green
	constexpr Palette kRed = Side(0xf2434f, kRedInk);   // the Switch side's (port/eden/ingame.h)

	// A palette as High contrast has it (Settings > Accessibility, app/menu_access.h): panels solid, text
	// and edges at full strength, the scrim behind a sheet darker
	inline Palette Contrasted(Palette p)
	{
		// each only made stronger (a light sheet's rows are near solid already)
		auto alpha = [](ImU32 colour, unsigned a) {
			a = std::max(a, (unsigned)((colour >> IM_COL32_A_SHIFT) & 255));
			return (colour & ~IM_COL32_A_MASK) | ((ImU32)a << IM_COL32_A_SHIFT);
		};
		p.copy = alpha(p.copy, 0xff);
		p.faint = alpha(p.faint, 0xd0);
		p.line = alpha(p.line, 0x55);
		p.panel = alpha(p.panel, 0xff);
		p.panelEdge = alpha(p.panelEdge, 0x70);
		p.row = alpha(p.row, 0x24);
		p.rowEdge = alpha(p.rowEdge, 0x70);
		p.focus = alpha(p.focus, 0x30);
		p.dim = alpha(p.dim, 0xe0);
		return p;
	}

	// A palette as a light launcher theme has it (app/menu_access.h): the sheet frosted white as the launcher's
	// Settings cards are, dark ink, the side's colour kept for fills and deepened where it is text (kicker)
	inline Palette Lit(Palette p)
	{
		const ImU32 accent = p.accent;
		auto deepen = [](ImU32 colour) {
			auto part = [&](int shift) { return (ImU32)(((colour >> shift) & 255) * 0.62f) << shift; };
			return part(IM_COL32_R_SHIFT) | part(IM_COL32_G_SHIFT) | part(IM_COL32_B_SHIFT) | (colour & IM_COL32_A_MASK);
		};
		p.title = Colour(0x0b1220);
		p.text = Colour(0x121b2d);
		p.copy = Colour(0x1c2638, 0xc0);
		p.faint = Colour(0x1c2638, 0x88);
		p.kicker = deepen(accent);
		p.line = Colour(0x0b1220, 0x16);
		p.panel = Colour(0xf2f5fb, 0xf4);
		p.panelEdge = Colour(0x0b1220, 0x18);
		p.row = Colour(0xffffff, 0xe6);
		p.rowEdge = Colour(0x0b1220, 0x14);
		p.focus = Colour(0x0b1220, 0x0a);
		p.focusEdge = Colour(0x0b1220, 0x30);
		p.bad = Colour(0xd0303c);
		p.good = Colour(0x128a5f);
		return p;
	}

	// Whether the menus are drawn light (CurrentAccess().light)
	inline bool LightSheet()
	{
		return CurrentAccess().light;
	}

	// The palette a menu is drawn with: the side's, lit for a light launcher theme, at high contrast, kept (a
	// Canvas holds it by reference); the side's palettes are the ones above, so few. themed false: never lit (the
	// loading screen, drawn on the game's dark colours)
	inline const Palette& Shown(const Palette& palette, bool themed = true)
	{
		const int mode = (themed && CurrentAccess().light ? 1 : 0) | (CurrentAccess().contrast ? 2 : 0);
		if (mode == 0)
			return palette;
		static const Palette* sides[8][4] = {};
		static Palette shown[8][4];
		for (int i = 0; i < 8; i++)
		{
			if (sides[i][mode] == &palette)
				return shown[i][mode];
			if (!sides[i][mode])
			{
				sides[i][mode] = &palette;
				Palette p = palette;
				if (mode & 1)
					p = Lit(p);
				if (mode & 2)
					p = Contrasted(p);
				shown[i][mode] = p;
				return shown[i][mode];
			}
		}
		return palette;
	}

	// The type styles the menus use, each a font made at its size
	// A pre-release's watermark (app/prerelease.h), every frame, over everything: its words in capitals, in the
	// badges' type (18 SemiBold, the launcher's overline) and text-2, on the scrim with a chip's corners, in the
	// screen's bottom-left corner, as the launcher draws it. No words (a release): nothing.
	inline void DrawWatermark(ImDrawList* draw, ImFont* font, float scale, const std::string& words)
	{
		if (!draw || !font || words.empty())
			return;
		const std::string text = ui::Upper(words, ps5lang::Current() == "tr");
		const ImVec2 size = font->CalcTextSizeA(18 * scale, FLT_MAX, 0.0f, text.c_str());
		const float height = ImGui::GetIO().DisplaySize.y, margin = ps5prerelease::kMargin * scale;
		const float padX = ps5prerelease::kPadX * scale, padY = ps5prerelease::kPadY * scale;
		const ImVec2 corner{margin, height - margin - size.y - 2 * padY};
		draw->AddRectFilled(corner, {corner.x + size.x + 2 * padX, height - margin}, Colour(0x03050a, 0x9e), 12 * scale);
		draw->AddText(font, 18 * scale, {corner.x + padX, corner.y + padY}, Colour(0xf5f7fb, 0xb3), text.c_str());
	}

	// Playtendeux's name as the launcher draws it (Shell::DrawWordmark, tools/render-presentation.py): Play, a white
	// shape tinted to the text's colour, and tendeux in its own colours (assets/ui/wordmark.png and
	// wordmark-colour.png, the same size). Each menu makes the two pictures its own way.
	struct Wordmark
	{
		ImTextureID play = nullptr, letters = nullptr;
	};
	inline constexpr float kWordmarkAspect = 1065.0f / 226.0f;
	inline constexpr int kWordmarkWidth = 533, kWordmarkHeight = 113; // the size each menu loads it at

	struct Fonts
	{
		ImFont* heading; // 32 SemiBold: the game's name, a sheet's title
		ImFont* body;	 // 26 Medium: a row's label
		ImFont* label;	 // 24 Regular: values, tiles, hints
		ImFont* caption; // 20 Regular: help and facts
		ImFont* chip;	 // 18 SemiBold: badges, in capitals
	};
	constexpr float kHeading = 32, kBody = 26, kLabel = 24, kCaption = 20, kChip = 18;

	struct Canvas
	{
		ImDrawList* draw;
		float scale;
		ImVec2 origin;
		const Palette& colours = kBlue;

		ImVec2 At(float x, float y) const { return {origin.x + x * scale, origin.y + y * scale}; }

		// What ImGui is given to draw. Arabic joined, with each form the font lacks as its plain letters,
		// and in the order it is drawn, a line at a time (the launcher's ShapeArabic and VisualOrder,
		// port/ui/text.h); zero-width spaces (Thai's break chances, which no font draws) left out. Text
		// with neither, every menu's but an Arabic or a Thai one, goes to ImGui as it is.
		static bool Plain(const std::string& text)
		{
			for (size_t i = 0; i < text.size(); i++)
			{
				const unsigned char b = (unsigned char)text[i];
				if ((b >= 0xd8 && b <= 0xdb) ||
					(b == 0xe2 && i + 2 < text.size() && (unsigned char)text[i + 1] == 0x80 && (unsigned char)text[i + 2] == 0x8b))
					return false;
			}
			return true;
		}

		static std::u32string Shaped(ImFont* font, std::u32string_view text)
		{
			if (!ui::HasRightToLeft(text))
				return std::u32string(text);
			std::u32string out;
			for (char32_t c : ui::ShapeArabic(text))
				if (c >= 0xfe70 && c <= 0xfeff && !font->FindGlyphNoFallback((ImWchar)c))
					out += ui::ArabicLetters(c);
				else
					out.push_back(c);
			return out;
		}

		static std::string Visual(std::u32string line, bool rtl)
		{
			line.erase(std::remove(line.begin(), line.end(), U'\u200b'), line.end());
			return ui::Encode(rtl || ui::HasRightToLeft(line) ? ui::VisualOrder(line, rtl) : line);
		}

		// Text's lines: broken a width wide as the launcher breaks them (BreakLines: between CJK
		// characters, at Thai's break chances, never inside a letter and its marks), or only at its new
		// lines when width is 0; logical, in reading order and shaped, and drawn, as ImGui is given them.
		// rtl: the text is Arabic's, its lines right-aligned. The menus draw the same words every frame,
		// so the lines are kept: only an open menu asks for them.
		struct Lines
		{
			std::vector<std::u32string> logical;
			std::vector<std::string> drawn;
			bool rtl = false;
		};
		Lines Break(ImFont* font, float size, const std::string& text, float width) const
		{
			struct Key
			{
				ImFont* font;
				float size, width;
				std::string text;
				bool operator==(const Key& other) const = default;
			};
			struct Hash
			{
				size_t operator()(const Key& key) const
				{
					return std::hash<std::string>()(key.text) ^ (std::hash<float>()(key.size * 4096 + key.width) << 1) ^ (size_t)key.font;
				}
			};
			static std::unordered_map<Key, Lines, Hash> kept;
			if (kept.size() > 512)
				kept.clear();
			auto [at, added] = kept.try_emplace(Key{font, Grown(size), width, text});
			Lines& lines = at->second;
			if (added)
			{
				const std::u32string shaped = Shaped(font, ui::Decode(text));
				const float unit = Grown(size) / font->FontSize;
				lines.rtl = ui::RightToLeftParagraph(shaped, ps5lang::RightToLeft());
				lines.logical = ui::BreakLines(shaped, width, [&](char32_t c) { return c == 0x200b ? 0.0f : font->GetCharAdvance((ImWchar)c) * unit; });
				for (const std::u32string& line : lines.logical)
					lines.drawn.push_back(Visual(line, lines.rtl));
			}
			return lines;
		}

		float Measure(ImFont* font, float size, const std::string& drawn) const
		{
			return font->CalcTextSizeA(Grown(size) * scale, FLT_MAX, 0.0f, drawn.c_str()).x / scale;
		}

		float Width(ImFont* font, float size, const std::string& text) const
		{
			if (Plain(text))
				return Measure(font, size, text);
			float widest = 0;
			for (const std::string& line : Break(font, size, text, 0).drawn)
				widest = std::max(widest, Measure(font, size, line));
			return widest;
		}

		// Its last word gone (a character, in a language written without spaces or in one long word),
		// for an ellipsis to take its place
		static void CutLast(std::u32string& t)
		{
			const size_t space = t.find_last_of(U" \u200b");
			if (!t.empty() && !ui::CutsAnywhere(t.back()) && space != std::u32string::npos && space > t.size() / 2)
				t.resize(space);
			else
			{
				if (!t.empty())
					t.pop_back();
				while (!t.empty() && ui::IsCombiningMark(t.back()))
					t.pop_back(); // never a mark without its letter
			}
			while (!t.empty() && (t.back() == ' ' || t.back() == ',' || t.back() == '.' || t.back() == ':' || t.back() == 0x3001 ||
									 t.back() == 0x3002 || t.back() == 0x060c || t.back() == 0x200b))
				t.pop_back();
		}

		void DrawLines(ImFont* font, float size, float x, float y, ImU32 colour, const std::vector<std::string>& drawn, bool rtl, float wrap) const
		{
			for (size_t i = 0; i < drawn.size(); i++)
			{
				const float at = rtl && wrap > 0 ? x + wrap - Measure(font, size, drawn[i]) : x;
				draw->AddText(font, Grown(size) * scale, At(at, y + Grown(size) * (float)i), colour, drawn[i].c_str());
			}
		}

		// A sheet: ink at 92 % with a one-pixel light edge, the launcher's sheet radius
		void Panel(float x, float y, float width, float height) const
		{
			draw->AddRectFilled(At(x, y), At(x + width, y + height), colours.panel, 28 * scale);
			draw->AddRect(At(x, y), At(x + width, y + height), colours.panelEdge, 28 * scale, 0, std::max(1.0f, scale));
		}

		// The focused element's double ring: ink inside, white outside, so it reads on any picture,
		// breathing a little (±6 % over 2.4 s) and glowing in the side's colour
		void Ring(float x, float y, float width, float height, float radius, float time) const
		{
			// still with Reduce motion, thicker with High contrast (app/menu_access.h)
			const Access& access = CurrentAccess();
			const float breath = access.still ? 1.0f : 0.94f + 0.06f * std::sin(time * 6.2831853f / 2.4f);
			const float thick = access.contrast ? 1.6f : 1.0f;
			for (int glow = 3; glow >= 1; glow--)
			{
				const float out = 4.0f + 5.0f * glow;
				draw->AddRect(At(x - out, y - out), At(x + width + out, y + height + out), Fade(colours.accent, 0.06f * breath),
					(radius + out) * scale, 0, 5 * scale);
			}
			draw->AddRect(At(x - 2, y - 2), At(x + width + 2, y + height + 2), Fade(colours.ink, 0.9f), (radius + 2) * scale, 0, 4 * thick * scale);
			draw->AddRect(At(x - 5.5f * thick, y - 5.5f * thick), At(x + width + 5.5f * thick, y + height + 5.5f * thick), Fade(colours.focusEdge, breath),
				(radius + 5.5f * thick) * scale, 0, 3.5f * thick * scale);
		}

		// A card: glass at rest; brighter glass in the ring when focused
		void Row(float x, float y, float width, float height, bool focused, float time = 0.0f) const
		{
			draw->AddRectFilled(At(x, y), At(x + width, y + height), focused ? colours.focus : colours.row, 20 * scale);
			if (focused)
				Ring(x, y, width, height, 20, time);
			else
				draw->AddRect(At(x, y), At(x + width, y + height), colours.rowEdge, 20 * scale, 0, std::max(1.0f, scale));
		}

		void Text(ImFont* font, float size, float x, float y, ImU32 colour, const std::string& text, float wrap = 0.0f) const
		{
			if (wrap <= 0 && Plain(text))
			{
				draw->AddText(font, Grown(size) * scale, At(x, y), colour, text.c_str());
				return;
			}
			const Lines lines = Break(font, size, text, std::max(0.0f, wrap));
			DrawLines(font, size, x, y, colour, lines.drawn, lines.rtl, wrap);
		}

		void TextRight(ImFont* font, float size, float right, float y, ImU32 colour, const std::string& text) const
		{
			Text(font, size, right - Width(font, size, text), y, colour, text);
		}

		void TextCentred(ImFont* font, float size, float centre, float y, ImU32 colour, const std::string& text) const
		{
			Text(font, size, centre - Width(font, size, text) / 2, y, colour, text);
		}

		// The size text fits a width at: its own, or down to a fifth smaller (a longer language's words)
		float FitSize(ImFont* font, float size, const std::string& text, float width) const
		{
			const float natural = Width(font, size, text);
			return natural <= width || natural <= 0 ? size : std::max(size * 0.8f, size * width / natural);
		}

		// Text in a width, as the launcher's: a little smaller when it needs to be, then cut with an
		// ellipsis, its middle where it would have been. Returns its width.
		enum class Align
		{
			Left,
			Centre,
			Right
		};
		float TextFit(ImFont* font, float size, float x, float y, ImU32 colour, const std::string& text, float width, Align align = Align::Left) const
		{
			const float fitted = FitSize(font, size, text, width);
			const std::string shown = Fit(font, fitted, text, width);
			const float w = Width(font, fitted, shown);
			const float at = align == Align::Centre ? x - w / 2 : align == Align::Right ? x - w : x;
			Text(font, fitted, at, y + (size - fitted) * 0.5f, colour, shown);
			return w;
		}

		// Text wrapped to a width on at most lines lines: a little smaller first, then cut
		void TextLines(ImFont* font, float size, float x, float y, ImU32 colour, const std::string& text, float width, int lines) const
		{
			lines = std::max(lines, 1);
			auto fits = [&](const Lines& broken, float s) {
				if ((int)broken.drawn.size() > lines)
					return false;
				for (const std::string& line : broken.drawn)
					if (Measure(font, s, line) > width + 0.5f)
						return false;
				return true;
			};
			float s = size;
			Lines broken = Break(font, s, text, width);
			while (s > size * 0.8f && !fits(broken, s))
				broken = Break(font, s -= 1, text, width);
			if (!fits(broken, s))
			{
				// still too long: the lines that fit, the last one's words going (characters, where
				// it has no spaces) until it and an ellipsis fit
				broken.drawn.resize(std::min<size_t>(lines, broken.drawn.size()));
				std::u32string last = broken.logical[broken.drawn.size() - 1];
				while (!last.empty() && Measure(font, s, Visual(last + U"…", broken.rtl)) > width)
					CutLast(last);
				broken.drawn.back() = Visual(last + U"…", broken.rtl);
			}
			DrawLines(font, s, x, y, colour, broken.drawn, broken.rtl, width);
		}

		// Text that never overflows: cut at a word where it can be, ending in an ellipsis
		std::string Fit(ImFont* font, float size, const std::string& text, float width) const
		{
			if (Width(font, size, text) <= width)
				return text;
			std::u32string cut = ui::Decode(text);
			while (!cut.empty() && Width(font, size, ui::Encode(cut + U"…")) > width)
				CutLast(cut);
			return ui::Encode(cut + U"…");
		}

		// Each character of UTF-8 text, as its own string (a letter spaced from the next)
		template<typename Each>
		static void Letters(const std::string& text, Each each)
		{
			for (size_t i = 0; i < text.size();)
			{
				const unsigned char lead = (unsigned char)text[i];
				size_t length = lead < 0x80 ? 1 : (lead >> 5) == 6 ? 2 : (lead >> 4) == 14 ? 3 : (lead >> 3) == 30 ? 4 : 1;
				length = std::min(length, text.size() - i);
				each(text.substr(i, length));
				i += length;
			}
		}

		// Capitals spaced out, as the launcher's overlines and badges have them. Returns the end.
		// Whether text is spaced a letter at a time: Latin, Greek and Cyrillic (Arabic's letters join,
		// Thai's marks sit on their letters, CJK has no capitals to space out)
		static bool Spaced(const std::string& text)
		{
			for (char32_t c : ui::Decode(text))
				if (c >= 0x0530 && !(c >= 0x1e00 && c <= 0x1fff) && !(c >= 0x2000 && c <= 0x206f))
					return false;
			return true;
		}

		float Tracked(ImFont* font, float size, float x, float y, ImU32 colour, const std::string& text, float tracking = 2.0f) const
		{
			if (!Spaced(text))
			{
				Text(font, size, x, y, colour, text);
				return x + Width(font, size, text);
			}
			Letters(text, [&](const std::string& letter) {
				draw->AddText(font, Grown(size) * scale, At(x, y), colour, letter.c_str());
				x += font->CalcTextSizeA(Grown(size) * scale, FLT_MAX, 0.0f, letter.c_str()).x / scale + tracking;
			});
			return x - tracking;
		}

		// A badge: a small rounded chip, its words in capitals (the language's: Cyrillic, Greek too); a
		// square of the colour first when dot. Returns where the next one goes.
		float Chip(ImFont* font, float x, float y, const std::string& words, ImU32 colour, ImU32 fill, bool dot = false) const
		{
			const std::string text = ui::Upper(words, ps5lang::Current() == "tr");
			float width = 24 + (dot ? 22 : 0);
			if (Spaced(text))
				Letters(text, [&](const std::string& letter) { width += font->CalcTextSizeA(Grown(kChip) * scale, FLT_MAX, 0.0f, letter.c_str()).x / scale + 1.5f; });
			else
				width += Width(font, kChip, text) + 1.5f;
			draw->AddRectFilled(At(x, y), At(x + width, y + 34), fill, 10 * scale);
			float textX = x + 12;
			if (dot)
			{
				draw->AddRectFilled(At(x + 12, y + 10), At(x + 26, y + 24), colour, 4 * scale);
				textX += 22;
			}
			Tracked(font, kChip, textX, y + 7, colour, text, 1.5f);
			return x + width + 10;
		}

		// A chevron centred at x, y: right (a category, or a setting's next value), down (an open
		// category) or left (a setting's previous value)
		enum class Point
		{
			Right,
			Down,
			Left
		};
		void Chevron(float x, float y, ImU32 colour, Point point = Point::Right) const
		{
			const float r = 6.0f;
			const float thick = 2.2f * scale;
			if (point == Point::Down)
			{
				draw->AddLine(At(x - r, y - r / 2), At(x, y + r / 2), colour, thick);
				draw->AddLine(At(x, y + r / 2), At(x + r, y - r / 2), colour, thick);
				return;
			}
			const float side = point == Point::Left ? -1.0f : 1.0f;
			draw->AddLine(At(x - side * r / 2, y - r), At(x + side * r / 2, y), colour, thick);
			draw->AddLine(At(x + side * r / 2, y), At(x - side * r / 2, y + r), colour, thick);
		}

		// A DualSense button's mark, in the launcher's line style, centred at x, y
		void Button(float x, float y, const char* button, ImU32 colour) const
		{
			const float thick = 2.2f * scale;
			const ImVec2 centre = At(x, y);
			const float r = 9 * scale;
			if (std::strcmp(button, "cross") == 0)
			{
				draw->AddLine({centre.x - r * 0.8f, centre.y - r * 0.8f}, {centre.x + r * 0.8f, centre.y + r * 0.8f}, colour, thick);
				draw->AddLine({centre.x - r * 0.8f, centre.y + r * 0.8f}, {centre.x + r * 0.8f, centre.y - r * 0.8f}, colour, thick);
			}
			else if (std::strcmp(button, "circle") == 0)
				draw->AddCircle(centre, r, colour, 0, thick);
			else if (std::strcmp(button, "leftright") == 0)
			{
				for (const float side : {-1.0f, 1.0f})
				{
					const ImVec2 tip{centre.x + side * (r + 3 * scale), centre.y};
					draw->AddLine(tip, {tip.x - side * 6 * scale, centre.y - 6 * scale}, colour, thick);
					draw->AddLine(tip, {tip.x - side * 6 * scale, centre.y + 6 * scale}, colour, thick);
				}
			}
			else if (std::strcmp(button, "touchpad") == 0)
				draw->AddRect({centre.x - r - 3 * scale, centre.y - r + 3 * scale}, {centre.x + r + 3 * scale, centre.y + r - 3 * scale}, colour,
					3 * scale, 0, thick);
			else if (std::strcmp(button, "triangle") == 0)
				draw->AddTriangle({centre.x, centre.y - r}, {centre.x + r, centre.y + r * 0.75f}, {centre.x - r, centre.y + r * 0.75f}, colour, thick);
			else if (std::strcmp(button, "square") == 0)
				draw->AddRect({centre.x - r * 0.8f, centre.y - r * 0.8f}, {centre.x + r * 0.8f, centre.y + r * 0.8f}, colour, 2 * scale, 0, thick);
			else if (std::strcmp(button, "options") == 0)
				for (const float line : {-1.0f, 0.0f, 1.0f}) // the Options button's three lines
					draw->AddLine({centre.x - r * 0.7f, centre.y + line * 5 * scale}, {centre.x + r * 0.7f, centre.y + line * 5 * scale}, colour, thick);
		}

		// A controller hint, as the launcher's: the button's mark and what it does. Returns where the
		// next one goes.
		float Hint(ImFont* font, float x, float y, const char* button, const std::string& label, float size = kLabel - 2) const
		{
			Button(x + 11, y + 14, button, colours.copy);
			Text(font, size, x + 30, y + 1 + (kLabel - 2 - size) * 0.5f, colours.copy, label);
			return x + 30 + Width(font, size, label) + 32 * size / (kLabel - 2);
		}

		// The size hints take to fit in a width together (a longer language's words), a quarter
		// smaller at the most
		float HintsSize(ImFont* font, const std::vector<std::pair<const char*, std::string>>& hints, float width) const
		{
			float total = 0;
			for (const auto& hint : hints)
				total += 30 + Width(font, kLabel - 2, hint.second) + 32;
			return total <= width ? kLabel - 2 : std::max((kLabel - 2) * 0.75f, (kLabel - 2) * width / total);
		}

		// A quick action's picture, drawn in lines around x, y: resume, save, load, screens, gap, swap,
		// packs, amiibo
		void Icon(const std::string& name, float x, float y, ImU32 colour) const
		{
			const float s = scale, thick = 2.4f * s;
			const ImVec2 c = At(x, y);
			if (name == "resume")
				draw->AddTriangleFilled({c.x - 7 * s, c.y - 10 * s}, {c.x - 7 * s, c.y + 10 * s}, {c.x + 10 * s, c.y}, colour);
			else if (name == "save")
			{
				// a disk: its body with a cut corner, the label and the shutter
				const ImVec2 body[] = {{c.x - 12 * s, c.y - 12 * s}, {c.x + 7 * s, c.y - 12 * s}, {c.x + 12 * s, c.y - 7 * s},
					{c.x + 12 * s, c.y + 12 * s}, {c.x - 12 * s, c.y + 12 * s}};
				draw->AddPolyline(body, 5, colour, ImDrawFlags_Closed, thick);
				draw->AddRect({c.x - 6 * s, c.y - 12 * s}, {c.x + 5 * s, c.y - 5 * s}, colour, 0, 0, thick);
				draw->AddRect({c.x - 7 * s, c.y + 2 * s}, {c.x + 7 * s, c.y + 12 * s}, colour, 0, 0, thick);
			}
			else if (name == "load")
			{
				// an arrow down into a tray
				draw->AddLine({c.x, c.y - 13 * s}, {c.x, c.y + 4 * s}, colour, thick);
				draw->AddLine({c.x - 7 * s, c.y - 3 * s}, {c.x, c.y + 4 * s}, colour, thick);
				draw->AddLine({c.x + 7 * s, c.y - 3 * s}, {c.x, c.y + 4 * s}, colour, thick);
				const ImVec2 tray[] = {{c.x - 12 * s, c.y + 3 * s}, {c.x - 12 * s, c.y + 12 * s}, {c.x + 12 * s, c.y + 12 * s}, {c.x + 12 * s, c.y + 3 * s}};
				draw->AddPolyline(tray, 4, colour, 0, thick);
			}
			else if (name == "reset")
			{
				// a circling arrow: most of a ring, its head at the top
				draw->PathArcTo(c, 11 * s, -1.2f, 4.4f, 24);
				draw->PathStroke(colour, 0, thick);
				const ImVec2 tip{c.x + 11 * s * 0.362f, c.y - 11 * s * 0.932f};
				draw->AddTriangleFilled({tip.x - 7 * s, tip.y - 5 * s}, {tip.x + 4 * s, tip.y - 1 * s}, {tip.x - 4 * s, tip.y + 7 * s}, colour);
			}
			else if (name == "screens")
			{
				// the 3DS's two screens, the top one wider
				draw->AddRect({c.x - 12 * s, c.y - 13 * s}, {c.x + 12 * s, c.y - 1 * s}, colour, 2 * s, 0, thick);
				draw->AddRect({c.x - 8 * s, c.y + 3 * s}, {c.x + 8 * s, c.y + 13 * s}, colour, 2 * s, 0, thick);
			}
			else if (name == "gap")
			{
				// two screens side by side, held apart, as a book's pages
				draw->AddRect({c.x - 14 * s, c.y - 10 * s}, {c.x - 4 * s, c.y + 10 * s}, colour, 2 * s, 0, thick);
				draw->AddRect({c.x + 4 * s, c.y - 10 * s}, {c.x + 14 * s, c.y + 10 * s}, colour, 2 * s, 0, thick);
			}
			else if (name == "swap")
			{
				// a TV and a GamePad, arrows between them
				draw->AddRect({c.x - 14 * s, c.y - 12 * s}, {c.x + 2 * s, c.y - 1 * s}, colour, 2 * s, 0, thick);
				draw->AddRect({c.x - 2 * s, c.y + 3 * s}, {c.x + 14 * s, c.y + 12 * s}, colour, 3 * s, 0, thick);
				draw->AddLine({c.x + 7 * s, c.y - 10 * s}, {c.x + 12 * s, c.y - 5 * s}, colour, thick);
				draw->AddLine({c.x + 12 * s, c.y - 5 * s}, {c.x + 12 * s, c.y - 10 * s}, colour, thick);
				draw->AddLine({c.x - 7 * s, c.y + 10 * s}, {c.x - 12 * s, c.y + 5 * s}, colour, thick);
				draw->AddLine({c.x - 12 * s, c.y + 5 * s}, {c.x - 12 * s, c.y + 10 * s}, colour, thick);
			}
			else if (name == "packs")
			{
				// three layers, the top one over the others
				for (const float layer : {6.0f, 0.0f, -6.0f})
				{
					const ImVec2 diamond[] = {{c.x, c.y + layer * s - 7 * s}, {c.x + 13 * s, c.y + layer * s}, {c.x, c.y + layer * s + 7 * s},
						{c.x - 13 * s, c.y + layer * s}};
					draw->AddConvexPolyFilled(diamond, 4, colours.ink);
					draw->AddPolyline(diamond, 4, colour, ImDrawFlags_Closed, thick);
				}
			}
			else if (name == "amiibo")
			{
				// a figure's head on its round base
				draw->AddCircle({c.x, c.y - 6 * s}, 6 * s, colour, 0, thick);
				draw->AddLine({c.x - 5 * s, c.y + 4 * s}, {c.x + 5 * s, c.y + 4 * s}, colour, thick);
				ImVec2 base[24];
				for (int i = 0; i < 24; i++)
				{
					const float angle = i * 6.2831853f / 24;
					base[i] = {c.x + 13 * s * std::cos(angle), c.y + 9 * s + 4.5f * s * std::sin(angle)};
				}
				draw->AddPolyline(base, 24, colour, ImDrawFlags_Closed, thick);
			}
		}

		// Hold to confirm: a ring that fills from the top over the hold
		// Playtendeux's name, Play in the text's colour (white on a dark ground, ink on a light one); its width
		float Wordmark(const ps5menu::Wordmark& mark, float x, float centreY, float height, ImU32 text) const
		{
			if (!mark.play)
				return 0;
			const float width = height * kWordmarkAspect;
			const ImVec2 a = At(x, centreY - height / 2), b = At(x + width, centreY + height / 2);
			draw->AddImage(mark.play, a, b, {0, 0}, {1, 1}, text);
			if (mark.letters)
				draw->AddImage(mark.letters, a, b);
			return width;
		}

		void HoldRing(float x, float y, float radius, float progress, ImU32 colour) const
		{
			draw->AddCircle(At(x, y), radius * scale, Fade(colour, 0.25f), 0, 3 * scale);
			if (progress <= 0)
				return;
			draw->PathArcTo(At(x, y), radius * scale, -1.5707963f, -1.5707963f + 6.2831853f * std::min(progress, 1.0f), 32);
			draw->PathStroke(colour, 0, 3 * scale);
		}
	};

	// The touchpad's cursor
	inline void DrawCursor(ImDrawList* draw, ImVec2 at, bool pressed, float scale)
	{
		const float radius = 12.0f * scale;
		if (pressed)
			draw->AddCircleFilled(at, radius, IM_COL32(255, 255, 255, 170));
		draw->AddCircle(at, radius + 2.0f * scale, IM_COL32(0, 0, 0, 200), 0, 3.0f * scale);
		draw->AddCircle(at, radius, IM_COL32(255, 255, 255, 255), 0, 2.5f * scale);
	}
}
