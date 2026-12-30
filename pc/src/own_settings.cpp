// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: Settings > Controllers, the page the PS5's app has no need of (platform.h's OwnPages): the
// controllers connected and whose they are, the prompts, the gyro, the back buttons and the keyboard's keys
// (options.h). Its words are the PC's own (pc/lang), which name a button as [L2].
#include "app.h"
#include "controllers.h"
#include "options.h"
#include "../../port/app/lang.h"
#include "../../port/platform/platform.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <iterator>

using ps5lang::Tr;
using ps5lang::TrC;
using ps5lang::TrF;
using ps5lang::TrMark;
using ps5lang::TrMarkC;

namespace pcapp
{
	namespace
	{
		std::atomic<int> s_choosing{-1}; // the Key waited for
		std::atomic<uint64_t> s_until{0};
		constexpr uint64_t kChooseMs = 8000;

		constexpr const char* kPrompts[] = {TrMark("Automatic"), "Xbox", "PlayStation", "Nintendo", "Steam", TrMark("Keyboard")};
		static_assert(std::size(kPrompts) == (size_t)Prompts::Count);
		constexpr const char* kGyro[] = {TrMark("Off"), TrMark("While [L2] is held"), TrMark("Always")};
		static_assert(std::size(kGyro) == (size_t)Gyro::Count);

		// The keyboard's page: each button by its place on a controller, with its prompt before it
		struct KeyRow
		{
			Key key;
			Input input; // Count: none
			const char* name;
		};
		constexpr KeyRow kKeyRows[] = {{Key::Cross, Input::Cross, TrMark("Bottom button")}, {Key::Circle, Input::Circle, TrMark("Right button")},
			{Key::Square, Input::Square, TrMark("Left button")}, {Key::Triangle, Input::Triangle, TrMark("Top button")},
			{Key::Up, Input::Up, TrMarkC("button", "D-pad up")}, {Key::Down, Input::Down, TrMarkC("button", "D-pad down")},
			{Key::Left, Input::Left, TrMarkC("button", "D-pad left")}, {Key::Right, Input::Right, TrMarkC("button", "D-pad right")},
			{Key::L1, Input::L1, TrMark("Left shoulder button")}, {Key::R1, Input::R1, TrMark("Right shoulder button")},
			{Key::L2, Input::L2, TrMark("Left trigger")}, {Key::R2, Input::R2, TrMark("Right trigger")},
			{Key::LeftUp, Input::Count, TrMarkC("button", "Left stick up")}, {Key::LeftDown, Input::Count, TrMarkC("button", "Left stick down")},
			{Key::LeftLeft, Input::Count, TrMarkC("button", "Left stick left")}, {Key::LeftRight, Input::Count, TrMarkC("button", "Left stick right")},
			{Key::L3, Input::L3, TrMarkC("button", "Left stick click")}, {Key::RightUp, Input::Count, TrMarkC("button", "Right stick up")},
			{Key::RightDown, Input::Count, TrMarkC("button", "Right stick down")}, {Key::RightLeft, Input::Count, TrMarkC("button", "Right stick left")},
			{Key::RightRight, Input::Count, TrMarkC("button", "Right stick right")}, {Key::R3, Input::R3, TrMarkC("button", "Right stick click")},
			{Key::Options, Input::Options, TrMark("Start button")}, {Key::Create, Input::Create, TrMark("Select button")},
			{Key::Touchpad, Input::Count, TrMark("Next system, touchpad")}, {Key::Menu, Input::Count, TrMark("In-game menu")}};
		static_assert(std::size(kKeyRows) == (size_t)Key::Count);

		// what a back button can do, in Extra's order
		std::vector<std::string> ExtraNames()
		{
			std::vector<std::string> names = {Tr("Nothing"), Tr("In-game menu"), Tr("Save state"), Tr("Load state"), Tr("Swap screens"), Tr("Corner screen")};
			for (const char* button : {"Cross", "Circle", "Square", "Triangle", "L1", "R1", "L2", "R2", "L3", "R3"})
				names.push_back(TrC("button", button));
			return names;
		}

		std::string Dots(const std::vector<std::string>& parts)
		{
			std::string line;
			for (const std::string& part : parts)
				if (!part.empty())
					line += (line.empty() ? "" : " · ") + part;
			return line;
		}

		int Number(const std::string& id) { return std::atoi(id.substr(id.rfind(':') + 1).c_str()); }

		void ApplyBackground() { SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, Settings().background ? "1" : "0"); }
	}

	void ApplyOptions() { ApplyBackground(); }

	bool ChoosingKey()
	{
		if (s_choosing >= 0 && SDL_GetTicks() > s_until)
			s_choosing = -1;
		return s_choosing >= 0;
	}

	void KeyChosen(int scancode)
	{
		const int key = s_choosing.exchange(-1);
		// Esc leaves it as it was; F11 is the window's
		if (key >= 0 && scancode != SDL_SCANCODE_ESCAPE && scancode != SDL_SCANCODE_F11)
			SetKey((Key)key, scancode);
	}
}

namespace platform
{
	using namespace pcapp;

	bool HasRow(const std::string& id)
	{
		// pc/parity.json's rows that are not on a PC, each with why, and those that do nothing there yet; tools/pc-check.py
		// holds the two together
		static constexpr const char* kNot[] = {"accountperuser", "highframerate", "nx-120hz", "wiiu-output", "nx-output", "nx-giveback", "nx-memorywait", "nx-memoryreserve",
			"nx-readthrough", "framepacing", "framegeneration", "framegeneration-3ds", "nx-framegeneration", "onefolder-move", "onefolder-back", "onefolder-shared", "remote", "retro-backend", "retro-library"};
		return std::none_of(std::begin(kNot), std::end(kNot), [&](const char* row) { return id == row; });
	}

	std::vector<OwnPage> OwnPages()
	{
		return {{"controllers", Tr("Controllers"), Tr("Prompts, gyro, back buttons and the keyboard's keys.")}};
	}

	std::vector<OwnSetting> OwnSettings(const std::string& page)
	{
		using Kind = OwnSetting::Kind;
		std::vector<OwnSetting> rows;
		if (page != "controllers")
			return rows;
		const Options& options = Settings();
		std::string group;
		auto add = [&](Kind kind, const std::string& id, const std::string& label, const std::string& description, const std::string& help) -> OwnSetting& {
			OwnSetting row;
			row.kind = kind;
			row.id = "own:" + id;
			row.label = label;
			row.description = description;
			row.help = help.empty() ? description : help;
			row.group = group;
			rows.push_back(std::move(row));
			return rows.back();
		};
		auto choice = [&](const std::string& id, const std::string& label, std::vector<std::string> names, int index, const std::string& description,
						  const std::string& help) {
			OwnSetting& row = add(Kind::Choice, id, label, description, help);
			row.index = std::clamp(index, 0, (int)names.size() - 1);
			row.value = names[row.index];
			row.options = std::move(names);
		};
		auto toggle = [&](const std::string& id, const std::string& label, bool on, const std::string& description, const std::string& help) {
			OwnSetting& row = add(Kind::Toggle, id, label, description, help);
			row.index = on;
			row.value = on ? Tr("On") : Tr("Off");
		};
		auto slider = [&](const std::string& id, const std::string& label, int value, int least, int most, int step, const std::string& description,
						  const std::string& help) {
			OwnSetting& row = add(Kind::Slider, id, label, description, help);
			row.index = value, row.least = least, row.most = most, row.step = step;
			row.value = ps5lang::Percent(value);
		};
		auto link = [&](const std::string& opens, const std::string& label, const std::string& value, const std::string& description) {
			OwnSetting& row = add(Kind::Link, opens, label, description, "");
			row.value = value;
			row.opens = opens;
		};
		auto translated = [](const auto& names) {
			std::vector<std::string> all;
			for (const char* name : names)
				all.push_back(Tr(name));
			return all;
		};

		// the controllers, each with whose it is
		const std::vector<PadState> pads = Pads();
		std::vector<std::string> players;
		for (size_t i = 0; i < pads.size(); i++)
			players.push_back(TrF("Player {0}", i + 1));
		bool gyro = false, extras[kExtras] = {};
		ps5pad::Labels extraOf[kExtras] = {};
		for (size_t i = 0; i < pads.size(); i++)
		{
			const PadState& pad = pads[i];
			gyro |= pad.gyro;
			for (int k = 0; k < kExtras; k++)
				if (pad.extras[k] && !extras[k])
					extras[k] = true, extraOf[k] = pad.looks.labels;
			const std::string about = Dots({pad.wireless ? Tr("Wireless") : Tr("Wired"),
				pad.battery >= 0 ? (pad.charging ? TrF("Battery {0}, charging", ps5lang::Percent(pad.battery)) : TrF("Battery {0}", ps5lang::Percent(pad.battery))) : std::string(),
				pad.gyro ? Tr("Gyro") : ""});
			const std::string name = pad.name.empty() ? std::string(Tr("Controller")) : pad.name;
			if (pads.size() > 1)
				choice("pad:" + std::to_string(i), name, players, (int)i, about, Tr("Which player this controller is. It shakes when you change it, and the two players swap."));
			else
			{
				OwnSetting& row = add(Kind::Action, "pad:0", name, about, Tr("Your controller. Press it here and it shakes."));
				row.value = players[0];
			}
		}
		if (pads.empty())
		{
			OwnSetting& row = add(Kind::Action, "none", Tr("No controller connected"), Tr("Connect one by USB or Bluetooth. The keyboard and mouse work too."),
				Tr("Xbox, PlayStation, Nintendo, Steam, 8BitDo and most other controllers work as soon as they are connected."));
			row.value = "";
		}
		choice("prompts", Tr("Button prompts"), translated(kPrompts), options.prompts, Tr("Which buttons the app shows."),
			Tr("Automatic shows the buttons of whichever controller or keyboard you pressed last."));
		link("own-gyro", Tr("Gyro"), Tr(kGyro[options.gyro]), Tr("Aim by turning the controller, or with the mouse."));
		if (std::any_of(std::begin(extras), std::end(extras), [](bool has) { return has; }))
			link("own-extras", Tr("Back buttons"), "", Tr("What the extra buttons on your controller do."));
		link("own-keys", Tr("Keyboard"), "", Tr("The key for each button."));
		slider("deadzone", Tr("Stick deadzone"), options.deadzone, 0, 40, 1, Tr("How far a stick moves before it counts."),
			Tr("Raise it if a stick drifts on its own. For every system; some have a deadzone of their own as well."));
		slider("rumble", Tr("Vibration strength"), options.rumble, 0, 100, 5, Tr("How strongly controllers shake."), "");
		toggle("lights", Tr("Controller lights"), options.lights, Tr("Lights the controller in the system's colour."), "");
		toggle("background", Tr("Play in the background"), options.background, Tr("Controllers keep working while another window is in front."), "");

		group = "own-gyro";
		choice("gyro", Tr("Gyro aiming"), translated(kGyro), options.gyro,
			gyro ? Tr("Turning the controller moves the right stick.") : Tr("No controller with a gyro is connected."),
			Tr("Turning the controller moves the right stick, in every game that aims with it. Games with motion controls of their own need nothing here."));
		slider("gyrospeed", Tr("Gyro speed"), options.gyroSpeed, 10, 300, 10, Tr("How far a turn moves the stick."), "");
		toggle("gyroinvert", Tr("Invert up and down"), options.gyroInvert, Tr("Tilting up looks down."), "");
		toggle("mousemotion", Tr("Mouse as motion"), options.mouseMotion, Tr("Hold the right mouse button in a game and move the mouse to turn the controller."),
			Tr("For the keyboard and for controllers without a gyro: games with motion controls can be played too."));

		group = "own-extras";
		for (int i = 0; i < kExtras; i++)
		{
			static constexpr const char* kNames[] = {TrMark("Upper right back button"), TrMark("Upper left back button"), TrMark("Lower right back button"),
				TrMark("Lower left back button")};
			if (!extras[i])
				continue;
			const std::string name = i < 4 ? Tr(kNames[i]) : extraOf[i] == ps5pad::Labels::PlayStation ? Tr("Microphone button") :
				extraOf[i] == ps5pad::Labels::Nintendo ? Tr("Capture button") : Tr("Share button");
			choice("extra:" + std::to_string(i), name, ExtraNames(), options.extras[i], Tr("What it does in games and menus."),
				Tr("A shortcut, or a second place for another button. Load state needs holding for a moment."));
		}

		group = "own-keys";
		// the prompts of the player's controller beside the names, or an Xbox pad's, which most know from a PC
		const ps5pad::Labels shown = pads.empty() ? ps5pad::Labels::Xbox : pads[0].looks.labels;
		for (const KeyRow& row : kKeyRows)
		{
			const int code = KeyFor(row.key);
			const char32_t prompt = row.input == Input::Count ? 0 : Prompt(shown, row.input);
			const bool named = std::string_view(row.name).find("stick") != std::string_view::npos || std::string_view(row.name).starts_with("D-pad");
			OwnSetting& made = add(Kind::Action, "key:" + std::to_string((int)row.key),
				(prompt ? Utf8(prompt) + "  " : std::string()) + (named ? TrC("button", row.name) : Tr(row.name)),
				Tr("Choose it, then press the key. Esc keeps the one it has."), Tr("A key another button has goes to this one, and the two swap."));
			made.value = ChoosingKey() && s_choosing == (int)row.key ? std::string(Tr("Press a key")) : !code ? std::string(Tr("Not set")) : KeyName(code);
		}
		add(Kind::Action, "keysreset", Tr("Reset to defaults"), Tr("Every button back on its own key."), "");
		return rows;
	}

	void ChangeOwn(const std::string& id, int index)
	{
		Options& options = Settings();
		const std::string name = id.substr(4); // after "own:"
		if (name.starts_with("pad:"))
		{
			const int pad = Number(name);
			if (Pads().size() > 1)
				MovePad(pad, index);
			ShakePad(Pads().size() > 1 ? index : pad);
			return;
		}
		if (name.starts_with("key:"))
		{
			s_until = SDL_GetTicks() + kChooseMs;
			s_choosing = Number(name);
			return;
		}
		if (name == "keysreset")
		{
			ResetKeys();
			return;
		}
		if (name.starts_with("extra:"))
		{
			if (const int extra = Number(name); extra >= 0 && extra < kExtras)
				options.extras[extra] = std::clamp(index, 0, (int)Extra::Count - 1);
		}
		else
		{
			const std::pair<const char*, std::atomic<int>*> kValues[] = {{"prompts", &options.prompts}, {"deadzone", &options.deadzone}, {"rumble", &options.rumble},
				{"lights", &options.lights}, {"background", &options.background}, {"gyro", &options.gyro}, {"gyrospeed", &options.gyroSpeed},
				{"gyroinvert", &options.gyroInvert}, {"mousemotion", &options.mouseMotion}};
			for (const auto& [value, at] : kValues)
				if (name == value)
					*at = index;
			if (name == "rumble")
				ShakePad(0);
			if (name == "background")
				ApplyBackground();
		}
		SaveOptions();
	}
}
