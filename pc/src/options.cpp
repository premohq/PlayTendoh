// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: options.h's file, and the keys.
#include "options.h"
#include "../../port/app/paths.h"
#include "../../port/ps5/log.h"

#include <SDL3/SDL.h>

#include <rapidjson/document.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>

namespace pcapp
{
	namespace
	{
		struct KeyEntry
		{
			const char* name; // in the file
			int standard;
		};
		constexpr KeyEntry kKeys[] = {{"cross", SDL_SCANCODE_RETURN}, {"circle", SDL_SCANCODE_ESCAPE}, {"square", SDL_SCANCODE_C}, {"triangle", SDL_SCANCODE_V},
			{"l1", SDL_SCANCODE_Q}, {"r1", SDL_SCANCODE_E}, {"l2", SDL_SCANCODE_1}, {"r2", SDL_SCANCODE_3}, {"l3", SDL_SCANCODE_R}, {"r3", SDL_SCANCODE_F},
			{"options", SDL_SCANCODE_TAB}, {"create", SDL_SCANCODE_F2}, {"touchpad", SDL_SCANCODE_F3}, {"up", SDL_SCANCODE_UP}, {"down", SDL_SCANCODE_DOWN},
			{"left", SDL_SCANCODE_LEFT}, {"right", SDL_SCANCODE_RIGHT}, {"left_up", SDL_SCANCODE_W}, {"left_down", SDL_SCANCODE_S}, {"left_left", SDL_SCANCODE_A},
			{"left_right", SDL_SCANCODE_D}, {"right_up", SDL_SCANCODE_I}, {"right_down", SDL_SCANCODE_K}, {"right_left", SDL_SCANCODE_J},
			{"right_right", SDL_SCANCODE_L}, {"menu", SDL_SCANCODE_F1}};
		static_assert(std::size(kKeys) == (size_t)Key::Count);

		std::atomic<int> s_keys[std::size(kKeys)];
		std::atomic<uint32_t> s_changes{0};

		struct Entry
		{
			const char* name;
			std::atomic<int>* value;
			int least, most;
		};
		std::vector<Entry> Entries()
		{
			Options& o = Settings();
			std::vector<Entry> entries = {{"prompts", &o.prompts, 0, (int)Prompts::Count - 1}, {"deadzone", &o.deadzone, 0, 40}, {"rumble", &o.rumble, 0, 100},
				{"lights", &o.lights, 0, 1}, {"background", &o.background, 0, 1}, {"gyro", &o.gyro, 0, (int)Gyro::Count - 1},
				{"gyro_speed", &o.gyroSpeed, 10, 300}, {"gyro_invert", &o.gyroInvert, 0, 1}, {"mouse_motion", &o.mouseMotion, 0, 1}};
			static constexpr const char* kExtraNames[kExtras] = {"right_paddle1", "left_paddle1", "right_paddle2", "left_paddle2", "misc1"};
			for (int i = 0; i < kExtras; i++)
				entries.push_back({kExtraNames[i], &o.extras[i], 0, (int)Extra::Count - 1});
			return entries;
		}

		std::string File() { return ps5paths::Launcher() + "/pc.json"; }
	}

	Options& Settings()
	{
		static Options s_options;
		return s_options;
	}

	void LoadOptions()
	{
		for (size_t i = 0; i < std::size(kKeys); i++)
			s_keys[i] = kKeys[i].standard;
		std::ifstream in(File(), std::ios::binary);
		if (!in)
			return; // the first start
		std::stringstream text;
		text << in.rdbuf();
		rapidjson::Document read;
		read.Parse(text.str().c_str());
		if (!read.IsObject())
		{
			ps5log::Line("[options] {} cannot be read: the defaults", File());
			return;
		}
		auto number = [](const rapidjson::Value& from, const char* name, int least, int most, std::atomic<int>& value) {
			if (const auto found = from.FindMember(name); found != from.MemberEnd() && found->value.IsInt())
				value = std::clamp(found->value.GetInt(), least, most);
		};
		for (const Entry& entry : Entries())
			number(read, entry.name, entry.least, entry.most, *entry.value);
		if (const auto keys = read.FindMember("keys"); keys != read.MemberEnd() && keys->value.IsObject())
			for (size_t i = 0; i < std::size(kKeys); i++)
				number(keys->value, kKeys[i].name, 0, SDL_SCANCODE_COUNT - 1, s_keys[i]);
	}

	void SaveOptions()
	{
		rapidjson::StringBuffer out;
		rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(out);
		writer.StartObject();
		for (const Entry& entry : Entries())
			writer.Key(entry.name), writer.Int(*entry.value);
		writer.Key("keys");
		writer.StartObject(); // only the player's own: a new default reaches the rest
		for (size_t i = 0; i < std::size(kKeys); i++)
			if (s_keys[i] != kKeys[i].standard)
				writer.Key(kKeys[i].name), writer.Int(s_keys[i]);
		writer.EndObject();
		writer.EndObject();
		// whole or not at all
		const std::string file = File(), fresh = file + ".new";
		{
			std::ofstream to(fresh, std::ios::binary | std::ios::trunc);
			to.write(out.GetString(), (std::streamsize)out.GetSize());
			if (!to.flush())
			{
				ps5log::Line("[options] {} cannot be written", fresh);
				return;
			}
		}
		std::error_code ec;
		std::filesystem::rename(fresh, file, ec);
		if (ec)
			ps5log::Line("[options] {} cannot be replaced: {}", file, ec.message());
	}

	int KeyFor(Key key) { return s_keys[(size_t)key]; }
	int DefaultKey(Key key) { return kKeys[(size_t)key].standard; }

	void SetKey(Key key, int scancode)
	{
		const int was = s_keys[(size_t)key];
		for (std::atomic<int>& other : s_keys)
			if (other == scancode)
				other = was;
		s_keys[(size_t)key] = scancode;
		s_changes++;
		SaveOptions();
	}

	void ResetKeys()
	{
		for (size_t i = 0; i < std::size(kKeys); i++)
			s_keys[i] = kKeys[i].standard;
		s_changes++;
		SaveOptions();
	}

	uint32_t KeyChanges() { return s_changes; }
	void KeysRenamed() { s_changes++; }

	std::string KeyName(int scancode)
	{
		if (scancode <= 0)
			return {};
		const SDL_Keycode key = SDL_GetKeyFromScancode((SDL_Scancode)scancode, SDL_KMOD_NONE, false);
		if (key == SDLK_RETURN)
			return "Enter"; // as it is called on most keyboards
		if (key == SDLK_ESCAPE)
			return "Esc";
		const char* name = SDL_GetKeyName(key);
		return name && *name ? name : SDL_GetScancodeName((SDL_Scancode)scancode);
	}

	int KeyOf(Input input)
	{
		static constexpr std::pair<Input, Key> kSame[] = {{Input::Cross, Key::Cross}, {Input::Circle, Key::Circle}, {Input::Square, Key::Square},
			{Input::Triangle, Key::Triangle}, {Input::Options, Key::Options}, {Input::Create, Key::Create}, {Input::Touchpad, Key::Touchpad}, {Input::L1, Key::L1},
			{Input::R1, Key::R1}, {Input::L2, Key::L2}, {Input::R2, Key::R2}, {Input::L3, Key::L3}, {Input::R3, Key::R3}, {Input::Up, Key::Up},
			{Input::Down, Key::Down}, {Input::Left, Key::Left}, {Input::Right, Key::Right}, {Input::Guide, Key::Menu}};
		for (const auto& [prompt, key] : kSame)
			if (prompt == input)
				return KeyFor(key);
		return 0;
	}
}
