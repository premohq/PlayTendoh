// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: the controllers. port/ps5/pad.cpp (the players, the shortcuts, turbo, the
// touchpad as a button) is the console's own; the calls it makes of the PS5 (scePad*, sceUserService*)
// are answered here with SDL3's gamepads, which know most controllers: DualSense and DualShock 4 (their
// touchpad, motion, light bar and rumble), Xbox pads, Switch Pro and Joy-Cons, 8BitDo's, the Steam Deck's
// and Steam Controller's, and the others SDL's mappings name (gamecontrollerdb.txt in the data folder adds
// to them). Each gamepad is a player, in the order they were plugged in until Settings changes it, up to four;
// with none, the keyboard is player 1's, and it works beside player 1's pad too.
//
// SDL names the face buttons by their place, so Cross is the bottom one on every pad (an Xbox pad's A, a
// Nintendo pad's B), and the hints show them as that pad has them (controllers.h). The one pressed last says
// which: a pad's prompts, or the keyboard's.
//
// A pad without a touchpad has its View (Back, -) button for the touchpad's click: in the launcher it is it, and
// in a game, held with Menu, L1, R1, Square or Triangle, it makes the shortcuts the touchpad's click does; alone
// it is the game's Select (Create). The Guide button (Home, the PS button) opens the in-game menu too, as far as
// the system leaves it to the app. Back buttons do what Settings > Controllers says (options.h).
//
// The keyboard is a pad of its own, its keys the player's (options.h): the arrows are the D-pad, W A S D the left
// stick, I J K L the right one, Enter Cross, Esc Circle, and so on. In a game Esc opens the menu.
#include "app.h"
#include "controllers.h"
#include "motion.h"
#include "options.h"
#include "../../port/ps5/log.h"
#include "../../port/ps5/pad.h"
#include "../../port/app/lang.h"
#include "../../port/app/paths.h"
#include "../../port/platform/platform.h"

#include <algorithm>
#include <atomic>
#include <array>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

extern "C"
{
	// as port/ps5/pad.cpp lays them out
	struct LoginUserIdList
	{
		int32_t userId[4];
	};
	struct PadControllerInformation
	{
		float touchPixelDensity;
		uint16_t touchResolutionX, touchResolutionY;
		uint8_t deadZoneLeft, deadZoneRight;
		uint8_t connectionType, connectedCount;
		int32_t connected;
		int32_t deviceClass;
		uint8_t reserved[8];
	};
	struct PadVibration
	{
		uint8_t largeMotor, smallMotor;
	};
	struct PadColor
	{
		uint8_t r, g, b, reserved;
	};
}

namespace
{
	constexpr int32_t kFirstPadUser = 1; // player 1, with a pad or the keyboard alone
	constexpr uint16_t kTouchWidth = 1920, kTouchHeight = 1070; // the DualSense's touchpad, as scePad reports it

	std::recursive_mutex s_mutex;
	// a gamepad open, and what it is
	struct Open
	{
		SDL_Gamepad* pad = nullptr;
		pcapp::Pad looks;
		bool touchpad = false, gyro = false;
		pcapp::Drift drift;
		uint64_t readAt = 0; // microseconds
	};
	// in the players' order: index + kFirstPadUser is each one's user
	std::vector<Open> s_pads;
	size_t s_lastPad = 0;			   // the one pressed last, whose prompts are shown
	bool s_keyboardLast = false;	   // or the keyboard, pressed after any pad
	std::atomic<bool> s_inGame{false}; // a game runs: Esc opens its menu
	std::atomic<bool> s_choosing{false}; // the Buttons screen waits for a button: each is itself
	bool s_started = false;
	pcapp::MouseTurn s_mouse;		   // player 1's gyro, where the pad has none
	uint64_t s_mouseReadAt = 0;

	// What a controller is: its prompts by what it says it is, else by the letters SDL knows it has
	pcapp::Pad LooksOf(SDL_Gamepad* pad)
	{
		using ps5pad::Labels;
		using pcapp::Look;
		const Uint16 product = SDL_GetGamepadVendor(pad) == 0x057e ? SDL_GetGamepadProduct(pad) : 0; // Nintendo's
		switch (SDL_GetGamepadType(pad))
		{
		case SDL_GAMEPAD_TYPE_PS3:
		case SDL_GAMEPAD_TYPE_PS4:
		case SDL_GAMEPAD_TYPE_PS5: return {Labels::PlayStation, Look::DualSense, false};
		case SDL_GAMEPAD_TYPE_XBOX360: return {Labels::Xbox360, Look::Xbox, false};
		case SDL_GAMEPAD_TYPE_XBOXONE: return {Labels::Xbox, Look::Xbox, false};
		case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: return {Labels::Nintendo, product == 0x2069 ? Look::Switch2Pro : Look::SwitchPro, false};
		case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT: return {Labels::Nintendo, Look::JoyConLeft, false};
		case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT: return {Labels::Nintendo, Look::JoyConRight, false};
		case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return {Labels::Nintendo, product == 0x2068 ? Look::JoyCons2 : Look::JoyCons, false};
		case SDL_GAMEPAD_TYPE_GAMECUBE: return {Labels::GameCube, Look::GameCube, false};
		case SDL_GAMEPAD_TYPE_STEAM: return {Labels::Steam, Look::Xbox, false};
		default: break;
		}
		switch (SDL_GetGamepadButtonLabel(pad, SDL_GAMEPAD_BUTTON_SOUTH))
		{
		case SDL_GAMEPAD_BUTTON_LABEL_B: return {Labels::Nintendo, Look::SwitchPro, false};
		case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return {Labels::PlayStation, Look::DualSense, false};
		default: return {Labels::Xbox, Look::Xbox, false}; // what most pads for a PC are made as
		}
	}

	void Refresh()
	{
		if (!s_started)
		{
			s_started = true;
			// the community's mappings, for the pads SDL does not know itself (pc/controllerdb), then the player's own
			for (const std::string& file : {ps5paths::Assets() + "/gamecontrollerdb.txt", pcapp::DataFolder() + "/gamecontrollerdb.txt"})
				if (SDL_GetPathInfo(file.c_str(), nullptr))
					if (const int added = SDL_AddGamepadMappingsFromFile(file.c_str()); added >= 0)
						ps5log::Line("[pad] {} mappings from {}", added, file);
		}
		// the gamepads unplugged go; new ones join at the end
		std::erase_if(s_pads, [](const Open& open) {
			if (SDL_GamepadConnected(open.pad))
				return false;
			ps5log::Line("[pad] gone: {}", SDL_GetGamepadName(open.pad) ? SDL_GetGamepadName(open.pad) : "a controller");
			SDL_CloseGamepad(open.pad);
			return true;
		});
		int count = 0;
		SDL_JoystickID* ids = SDL_GetGamepads(&count);
		for (int i = 0; ids && i < count; i++)
		{
			const bool known = std::any_of(s_pads.begin(), s_pads.end(), [&](const Open& open) { return SDL_GetGamepadID(open.pad) == ids[i]; });
			if (known || s_pads.size() >= 4)
				continue;
			SDL_Gamepad* pad = SDL_OpenGamepad(ids[i]);
			if (!pad)
				continue;
			Open open;
			open.pad = pad;
			open.looks = LooksOf(pad);
			open.touchpad = SDL_GetNumGamepadTouchpads(pad) > 0;
			open.gyro = SDL_GamepadHasSensor(pad, SDL_SENSOR_GYRO);
			SDL_SetGamepadSensorEnabled(pad, SDL_SENSOR_GYRO, true);
			SDL_SetGamepadSensorEnabled(pad, SDL_SENSOR_ACCEL, true);
			ps5log::Line("[pad] found: {} ({}, {:04x}:{:04x}{}{})", SDL_GetGamepadName(pad) ? SDL_GetGamepadName(pad) : "a controller",
				SDL_GetGamepadStringForType(SDL_GetGamepadType(pad)) ? SDL_GetGamepadStringForType(SDL_GetGamepadType(pad)) : "standard",
				SDL_GetGamepadVendor(pad), SDL_GetGamepadProduct(pad), open.gyro ? ", gyro" : "", open.touchpad ? ", touchpad" : "");
			s_pads.push_back(std::move(open));
		}
		SDL_free(ids);
		// each one's own lights say which player it is, where it has them
		for (size_t i = 0; i < s_pads.size(); i++)
			if (SDL_GetGamepadPlayerIndex(s_pads[i].pad) != (int)i)
				SDL_SetGamepadPlayerIndex(s_pads[i].pad, (int)i);
	}

	Open* PadOf(int32_t handle)
	{
		const int index = handle - kFirstPadUser;
		return index >= 0 && index < (int)s_pads.size() ? &s_pads[index] : nullptr;
	}

	uint8_t Axis(Sint16 value) { return (uint8_t)std::clamp((value + 32768) / 256, 0, 255); }
	uint8_t Trigger(Sint16 value) { return (uint8_t)std::clamp(value / 128, 0, 255); }

	constexpr SDL_GamepadButton kExtraButtons[pcapp::kExtras] = {SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1, SDL_GAMEPAD_BUTTON_LEFT_PADDLE1,
		SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2, SDL_GAMEPAD_BUTTON_LEFT_PADDLE2, SDL_GAMEPAD_BUTTON_MISC1};

	// a motor's (0 to 255) as SDL has it, as strong as the player likes
	Uint16 Strength(int motor) { return (Uint16)(motor * 257 * pcapp::Settings().rumble / 100); }

	// The back buttons' work, as the buttons that do it
	uint32_t ExtraButtons(int work)
	{
		using namespace ps5pad;
		using pcapp::Extra;
		switch ((Extra)work)
		{
		case Extra::Menu: return kTouchPad | kOptions;
		case Extra::SaveState: return kTouchPad | kSquare;
		case Extra::LoadState: return kTouchPad | kTriangle;
		case Extra::SwapScreens: return kTouchPad | kL1;
		case Extra::CornerScreen: return kTouchPad | kR1;
		case Extra::Cross: return kCross;
		case Extra::Circle: return kCircle;
		case Extra::Square: return kSquare;
		case Extra::Triangle: return kTriangle;
		case Extra::L1: return kL1;
		case Extra::R1: return kR1;
		case Extra::L2: return kL2;
		case Extra::R2: return kR2;
		case Extra::L3: return kL3;
		case Extra::R3: return kR3;
		default: return 0;
		}
	}

	void FromPad(Open& open, ps5pad::Data& out)
	{
		using namespace ps5pad;
		SDL_Gamepad* const pad = open.pad;
		const pcapp::Options& options = pcapp::Settings();
		struct Pair
		{
			SDL_GamepadButton sdl;
			uint32_t ps5;
		};
		// SDL names the face buttons by their place (south is Cross on a DualSense, A on an Xbox pad)
		static constexpr Pair kButtons[] = {{SDL_GAMEPAD_BUTTON_SOUTH, kCross}, {SDL_GAMEPAD_BUTTON_EAST, kCircle},
			{SDL_GAMEPAD_BUTTON_WEST, kSquare}, {SDL_GAMEPAD_BUTTON_NORTH, kTriangle}, {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, kL1},
			{SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, kR1}, {SDL_GAMEPAD_BUTTON_LEFT_STICK, kL3}, {SDL_GAMEPAD_BUTTON_RIGHT_STICK, kR3},
			{SDL_GAMEPAD_BUTTON_START, kOptions}, {SDL_GAMEPAD_BUTTON_BACK, kCreate}, {SDL_GAMEPAD_BUTTON_DPAD_UP, kUp},
			{SDL_GAMEPAD_BUTTON_DPAD_DOWN, kDown}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, kLeft}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, kRight},
			{SDL_GAMEPAD_BUTTON_TOUCHPAD, kTouchPad}};
		for (const Pair& pair : kButtons)
			if (SDL_GetGamepadButton(pad, pair.sdl))
				out.buttons |= pair.ps5;
		if (!open.touchpad && !s_choosing)
		{
			// View for the touchpad's click; a GameCube pad has no such button, and its Z does it with Start
			constexpr uint32_t kShortcuts = kOptions | kL1 | kR1 | kSquare | kTriangle;
			if (out.buttons & kCreate && (!s_inGame || out.buttons & kShortcuts))
				out.buttons = (out.buttons & ~kCreate) | kTouchPad;
			else if (open.looks.labels == Labels::GameCube && (out.buttons & (kR1 | kOptions)) == (kR1 | kOptions))
				out.buttons = (out.buttons & ~kR1) | kTouchPad;
		}
		if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_GUIDE))
			out.buttons |= kTouchPad | kOptions;
		for (int i = 0; i < pcapp::kExtras && !s_choosing; i++)
			if (SDL_GetGamepadButton(pad, kExtraButtons[i]))
				out.buttons |= ExtraButtons(options.extras[i]);
		out.leftX = Axis(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX));
		out.leftY = Axis(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY));
		out.rightX = Axis(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX));
		out.rightY = Axis(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY));
		pcapp::Deadzone(out.leftX, out.leftY, options.deadzone);
		pcapp::Deadzone(out.rightX, out.rightY, options.deadzone);
		out.l2 = Trigger(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
		out.r2 = Trigger(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
		// a button for a trigger's work, and the other way round
		if (out.buttons & kL2)
			out.l2 = 255;
		if (out.buttons & kR2)
			out.r2 = 255;
		if (out.l2 > 30)
			out.buttons |= kL2;
		if (out.r2 > 30)
			out.buttons |= kR2;
		if (out.buttons || std::max({std::abs(out.leftX - 128), std::abs(out.leftY - 128), std::abs(out.rightX - 128), std::abs(out.rightY - 128)}) > 60)
		{
			s_keyboardLast = false;
			s_lastPad = (size_t)(&open - s_pads.data());
		}
		// motion: SDL's gyro in radians a second and acceleration in m/s², the PS5's in g
		const uint64_t now = platform::Microseconds();
		const float seconds = open.readAt ? (now - open.readAt) / 1e6f : 0;
		open.readAt = now;
		float gyro[3]{}, accel[3]{};
		if (SDL_GetGamepadSensorData(pad, SDL_SENSOR_ACCEL, accel, 3))
			for (float& axis : accel)
				axis /= SDL_STANDARD_GRAVITY;
		if (open.gyro && SDL_GetGamepadSensorData(pad, SDL_SENSOR_GYRO, gyro, 3))
			open.drift.Correct(gyro, accel, seconds);
		std::memcpy(out.angularVelocity, gyro, sizeof(gyro));
		std::memcpy(out.acceleration, accel, sizeof(accel));
		out.orientation[3] = 1.0f;
		// the touchpad's fingers, in its pixels
		for (int finger = 0; finger < 2 && open.touchpad; finger++)
		{
			bool down = false;
			float x = 0, y = 0, pressure = 0;
			if (SDL_GetGamepadTouchpadFinger(pad, 0, finger, &down, &x, &y, &pressure) && down)
			{
				auto& touch = out.touch[out.touchCount++];
				touch.x = (uint16_t)std::clamp(x * kTouchWidth, 0.0f, kTouchWidth - 1.0f);
				touch.y = (uint16_t)std::clamp(y * kTouchHeight, 0.0f, kTouchHeight - 1.0f);
				touch.id = (uint8_t)finger;
			}
		}
	}

	// In a game, and for player 1 where the pad has no gyro: the mouse turned, while its right button is held; and
	// for every player's pad, a turn as the right stick
	void Turn(ps5pad::Data& out, bool gyro, bool first)
	{
		using pcapp::Gyro;
		const pcapp::Options& options = pcapp::Settings();
		if (!s_inGame)
			return;
		if (!gyro && first && options.mouseMotion)
		{
			const uint64_t now = platform::Microseconds();
			const float seconds = s_mouseReadAt ? (now - s_mouseReadAt) / 1e6f : 0;
			s_mouseReadAt = now;
			float across = 0, along = 0;
			pcapp::TakeTurn(across, along);
			s_mouse.Move(across, along);
			s_mouse.Read(pcapp::Turning(), seconds, out.angularVelocity, out.acceleration);
			gyro = true;
		}
		const Gyro way = (Gyro)options.gyro.load();
		if (gyro && (way == Gyro::Always || (way == Gyro::WhileL2 && out.buttons & ps5pad::kL2)))
			pcapp::TurnToStick(out.angularVelocity, options.gyroSpeed, options.gyroInvert, out.rightX, out.rightY);
	}
}

namespace pcapp
{
	uint32_t KeyboardButtons(uint8_t sticks[4], uint8_t triggers[2])
	{
		using namespace ps5pad;
		const bool* keys = SDL_GetKeyboardState(nullptr);
		static constexpr std::pair<Key, uint32_t> kButtons[] = {{Key::Up, kUp}, {Key::Down, kDown}, {Key::Left, kLeft}, {Key::Right, kRight}, {Key::Cross, kCross},
			{Key::Circle, kCircle}, {Key::Square, kSquare}, {Key::Triangle, kTriangle}, {Key::L1, kL1}, {Key::R1, kR1}, {Key::L2, kL2}, {Key::R2, kR2},
			{Key::L3, kL3}, {Key::R3, kR3}, {Key::Options, kOptions}, {Key::Create, kCreate}, {Key::Touchpad, kTouchPad}, {Key::Menu, kTouchPad | kOptions}};
		// what those keys go by too, while no button has them of its own
		static constexpr std::pair<SDL_Scancode, uint32_t> kToo[] = {{SDL_SCANCODE_KP_ENTER, kCross}, {SDL_SCANCODE_SPACE, kCross}, {SDL_SCANCODE_Z, kCross},
			{SDL_SCANCODE_BACKSPACE, kCircle}, {SDL_SCANCODE_X, kCircle}, {SDL_SCANCODE_RETURN, kCross}};
		auto held = [&](Key key) {
			const int code = KeyFor(key);
			return code > 0 && code < SDL_SCANCODE_COUNT && keys[code];
		};
		auto own = [&](int code) {
			for (int key = 0; key < (int)Key::Count; key++)
				if (KeyFor((Key)key) == code)
					return true;
			return false;
		};
		uint32_t buttons = 0;
#ifdef PLAYTENDEUX_DEBUG
		buttons = s_scriptButtons;
#endif
		sticks[0] = sticks[1] = sticks[2] = sticks[3] = 128;
		triggers[0] = triggers[1] = 0;
		// typing in the launcher's keyboard (pointer.cpp): the arrows go over its keys, and the rest type
		// (window.cpp); so with a key being chosen for a button (own_settings.cpp). What was held as either closed
		// (Enter, for one) is not a press of the menu behind it
		static bool s_wasTyping = false;
		if (Typing() || ChoosingKey() || s_wasTyping)
		{
			int count = 0;
			SDL_GetKeyboardState(&count);
			s_wasTyping = Typing() || ChoosingKey() || std::any_of(keys, keys + count, [](bool down) { return down; });
			static constexpr std::pair<SDL_Scancode, uint32_t> kArrows[] = {{SDL_SCANCODE_UP, kUp}, {SDL_SCANCODE_DOWN, kDown}, {SDL_SCANCODE_LEFT, kLeft},
				{SDL_SCANCODE_RIGHT, kRight}};
			for (const auto& [code, button] : kArrows)
				if (Typing() && keys[code])
					buttons |= button;
			if (buttons)
				s_keyboardLast = true;
			return buttons;
		}
		const bool escape = keys[SDL_SCANCODE_ESCAPE];
		for (const auto& [key, button] : kButtons)
			if (held(key) && !(s_inGame && KeyFor(key) == SDL_SCANCODE_ESCAPE)) // Esc: a game's menu
				buttons |= button;
		for (const auto& [code, button] : kToo)
			if (keys[code] && !own(code))
				buttons |= button;
		if (escape && s_inGame)
			buttons |= kTouchPad | kOptions;
		else if (escape && !own(SDL_SCANCODE_ESCAPE))
			buttons |= kCircle;
		sticks[0] = held(Key::LeftLeft) ? 0 : held(Key::LeftRight) ? 255 : 128;
		sticks[1] = held(Key::LeftUp) ? 0 : held(Key::LeftDown) ? 255 : 128;
		sticks[2] = held(Key::RightLeft) ? 0 : held(Key::RightRight) ? 255 : 128;
		sticks[3] = held(Key::RightUp) ? 0 : held(Key::RightDown) ? 255 : 128;
		triggers[0] = buttons & kL2 ? 255 : 0;
		triggers[1] = buttons & kR2 ? 255 : 0;
		if (buttons || sticks[0] != 128 || sticks[1] != 128 || sticks[2] != 128 || sticks[3] != 128)
			s_keyboardLast = true;
		return buttons;
	}

	void SetInGame(bool inGame) { s_inGame = inGame; }
}

namespace ps5pad
{
	namespace
	{
		// each button as the PC's own words name it (pc/lang), its prompt (controllers.h), and its name in letters
		// where there is none: Xbox, Nintendo (by place), Steam, GameCube, Xbox 360. The keyboard's are its keys
		struct Name
		{
			uint32_t button;
			const char* word;
			pcapp::Input input;
			const char* names[5];
		};
		using pcapp::Input;
		constexpr Name kNames[] = {{kCross, "Cross", Input::Cross, {"A", "B", "A", "A", "A"}}, {kCircle, "Circle", Input::Circle, {"B", "A", "B", "X", "B"}},
			{kSquare, "Square", Input::Square, {"X", "Y", "X", "B", "X"}}, {kTriangle, "Triangle", Input::Triangle, {"Y", "X", "Y", "Y", "Y"}},
			{kOptions, "Options", Input::Options, {"Menu", "+", "Menu", "Start", "Start"}}, {kTouchPad, "Touchpad", Input::Touchpad, {"View", "-", "View", "Z + Start", "Back"}},
			{kL1, "L1", Input::L1, {"LB", "L", "L1", "", "LB"}}, {kR1, "R1", Input::R1, {"RB", "R", "R1", "Z", "RB"}}, {kL2, "L2", Input::L2, {"LT", "ZL", "L2", "L", "LT"}},
			{kR2, "R2", Input::R2, {"RT", "ZR", "R2", "R", "RT"}}, {kL3, "L3", Input::L3, {"LS", "LS", "L3", "", "LS"}}, {kR3, "R3", Input::R3, {"RS", "RS", "R3", "", "RS"}},
			{kCreate, "Create", Input::Create, {"View", "-", "View", "", "Back"}}};

		std::string NameIn(const Name& name, Labels kind)
		{
			switch (kind)
			{
			case Labels::Xbox: return name.names[0];
			case Labels::Nintendo: return name.names[1];
			case Labels::Steam: return name.names[2];
			case Labels::GameCube: return name.names[3];
			case Labels::Xbox360: return name.names[4];
			case Labels::Keyboard: return pcapp::KeyName(pcapp::KeyOf(name.input));
			default: return {};
			}
		}
		// in a sentence: the prompt itself, else its name
		std::string Shown(const Name& name, Labels kind)
		{
			const char32_t prompt = pcapp::Prompt(kind, name.input);
			return prompt ? pcapp::Utf8(prompt) : NameIn(name, kind);
		}
	}

	Labels ButtonLabels()
	{
		using pcapp::Prompts;
		switch ((Prompts)pcapp::Settings().prompts.load())
		{
		case Prompts::Xbox: return Labels::Xbox;
		case Prompts::PlayStation: return Labels::PlayStation;
		case Prompts::Nintendo: return Labels::Nintendo;
		case Prompts::Steam: return Labels::Steam;
		case Prompts::Keyboard: return Labels::Keyboard;
		default: break;
		}
		std::lock_guard<std::recursive_mutex> lock(s_mutex);
		if (s_keyboardLast || s_pads.empty())
			return Labels::Keyboard;
		return s_pads[std::min(s_lastPad, s_pads.size() - 1)].looks.labels;
	}

	const char* LabelOf(uint32_t button)
	{
		static thread_local std::string s_name; // until the next is asked for
		s_name.clear();
		for (const Name& name : kNames)
			if (name.button == button)
				s_name = NameIn(name, ButtonLabels());
		return s_name.c_str();
	}
}

namespace pcapp
{
	namespace
	{
		using Names = std::vector<std::pair<std::string, std::string>>;
		Names NamesOf(ps5pad::Labels kind)
		{
			using ps5pad::Labels;
			const bool playStation = kind == Labels::PlayStation;
			Names set;
			for (const ps5pad::Name& name : ps5pad::kNames)
			{
				const std::string word = name.word;
				const std::string shown = !playStation ? ps5pad::Shown(name, kind) : word.size() == 2 || word == "Options" || word == "Create" ? word : "@" + word;
				set.push_back({"[" + word + "]", shown});
				if (word == "Touchpad")
					set.push_back({"[touchpad]", shown});
			}
			// what opens the in-game menu
			auto both = [&](const char* one, const char* other) {
				std::string text;
				for (const char* word : {one, other})
					for (const ps5pad::Name& name : ps5pad::kNames)
						if (std::string_view(name.word) == word)
							text += (text.empty() ? "" : " + ") + ps5pad::Shown(name, kind);
				return text;
			};
			const char32_t escape = KeyPrompt(SDL_SCANCODE_ESCAPE);
			set.push_back({"[menu]", playStation ? "Touchpad + Options" : kind == Labels::Keyboard ? (escape ? Utf8(escape) : std::string("Esc")) :
					kind == Labels::GameCube ? both("R1", "Options") : both("Touchpad", "Options")});
			set.push_back({"[porpoise]", ps5paths::DesktopShown(ps5paths::OnConsole("/data/porpoise"))});
			return set;
		}
	}

	std::vector<Names> ButtonNames()
	{
		std::vector<Names> sets;
		for (int kind = 0; kind <= (int)ps5pad::Labels::Xbox360; kind++)
			sets.push_back(NamesOf((ps5pad::Labels)kind));
		return sets;
	}

	void NameButtons()
	{
		static int s_keyboard = (int)ps5pad::Labels::Keyboard;
		static uint32_t s_seen = KeyChanges();
		if (const uint32_t changes = KeyChanges(); changes != s_seen)
		{
			s_seen = changes;
			s_keyboard = ps5lang::AddButtonNames(NamesOf(ps5pad::Labels::Keyboard));
		}
		const ps5pad::Labels kind = ps5pad::ButtonLabels();
		ps5lang::SetButtons(kind == ps5pad::Labels::Keyboard ? s_keyboard : (int)kind);
	}

	Pad PadInHand(int player)
	{
		std::lock_guard<std::recursive_mutex> lock(s_mutex);
		const Open* open = PadOf(ps5pad::UserId(player));
		return open ? open->looks : Pad{};
	}

	std::vector<PadState> Pads()
	{
		std::lock_guard<std::recursive_mutex> lock(s_mutex);
		std::vector<PadState> pads;
		for (const Open& open : s_pads)
		{
			PadState pad;
			pad.name = SDL_GetGamepadName(open.pad) ? SDL_GetGamepadName(open.pad) : "";
			pad.looks = open.looks;
			pad.gyro = open.gyro;
			pad.wireless = SDL_GetGamepadConnectionState(open.pad) == SDL_JOYSTICK_CONNECTION_WIRELESS;
			const SDL_PowerState power = SDL_GetGamepadPowerInfo(open.pad, &pad.battery);
			pad.charging = power == SDL_POWERSTATE_CHARGING || power == SDL_POWERSTATE_CHARGED;
			if (power == SDL_POWERSTATE_UNKNOWN || power == SDL_POWERSTATE_ERROR || power == SDL_POWERSTATE_NO_BATTERY)
				pad.battery = -1;
			for (int i = 0; i < kExtras; i++)
				pad.extras[i] = SDL_GamepadHasButton(open.pad, kExtraButtons[i]);
			pads.push_back(std::move(pad));
		}
		return pads;
	}

	void MovePad(int from, int to)
	{
		std::lock_guard<std::recursive_mutex> lock(s_mutex);
		if (from < 0 || from >= (int)s_pads.size() || to < 0 || to >= (int)s_pads.size())
			return;
		std::swap(s_pads[from], s_pads[to]);
		if (s_lastPad == (size_t)from)
			s_lastPad = to;
		else if (s_lastPad == (size_t)to)
			s_lastPad = from;
		for (const int at : {from, to})
			SDL_SetGamepadPlayerIndex(s_pads[at].pad, at);
	}

	void ShakePad(int index)
	{
		std::lock_guard<std::recursive_mutex> lock(s_mutex);
		if (index >= 0 && index < (int)s_pads.size())
			SDL_RumbleGamepad(s_pads[index].pad, Strength(200), Strength(200), 250);
	}

	bool InGame() { return s_inGame; }
}

namespace platform
{
	void ChoosingButton(bool waiting) { s_choosing = waiting; }
}

extern "C"
{
	int32_t sceUserServiceInitialize(void*) { return 0; }

	int32_t sceUserServiceGetLoginUserIdList(LoginUserIdList* list)
	{
		std::lock_guard<std::recursive_mutex> lock(s_mutex);
		Refresh();
		std::fill(std::begin(list->userId), std::end(list->userId), -1);
		// player 1 whether with a pad or the keyboard alone, so that a pad plugged in or out leaves them who they are
		for (size_t i = 0; i < std::max<size_t>(s_pads.size(), 1) && i < 4; i++)
			list->userId[i] = kFirstPadUser + (int32_t)i;
		return 0;
	}

	int32_t sceUserServiceGetForegroundUser(int32_t* user)
	{
		std::lock_guard<std::recursive_mutex> lock(s_mutex);
		Refresh();
		*user = kFirstPadUser;
		return 0;
	}

	int32_t sceUserServiceGetInitialUser(int32_t* user) { return sceUserServiceGetForegroundUser(user); }

	int32_t sceUserServiceGetUserName(int32_t user, char* name, size_t size)
	{
		std::string who;
		if (user == kFirstPadUser)
		{
			const char* login = SDL_getenv("USER") ? SDL_getenv("USER") : SDL_getenv("USERNAME");
			who = login ? login : "Player";
		}
		else
			who = "Player " + std::to_string(user - kFirstPadUser + 1);
		if (!name || size == 0)
			return -1;
		std::snprintf(name, size, "%s", who.c_str());
		return 0;
	}

	int32_t scePadInit() { return 0; }
	int32_t scePadOpen(int32_t user, int32_t, int32_t, const void*) { return user; }
	int32_t scePadGetHandle(int32_t user, int32_t, int32_t) { return user; }
	int32_t scePadClose(int32_t) { return 0; }

	int32_t scePadReadState(int32_t handle, ps5pad::Data* data)
	{
		*data = {};
		std::lock_guard<std::recursive_mutex> lock(s_mutex);
		if (handle == kFirstPadUser && s_pads.empty())
		{
			uint8_t sticks[4], triggers[2];
			data->buttons = pcapp::KeyboardButtons(sticks, triggers);
			data->leftX = sticks[0], data->leftY = sticks[1], data->rightX = sticks[2], data->rightY = sticks[3];
			data->l2 = triggers[0], data->r2 = triggers[1];
			data->orientation[3] = 1.0f;
			data->acceleration[1] = 1.0f; // held level
			Turn(*data, false, true);
			data->timestampUs = platform::Microseconds();
			data->connected = 1;
			data->connectedCount = 1;
			return 0;
		}
		Open* open = PadOf(handle);
		if (!open || !SDL_GamepadConnected(open->pad))
			return -1;
		FromPad(*open, *data);
		// the keyboard works beside player 1's gamepad too
		if (handle == kFirstPadUser)
		{
			uint8_t sticks[4], triggers[2];
			data->buttons |= pcapp::KeyboardButtons(sticks, triggers);
			uint8_t* const own[] = {&data->leftX, &data->leftY, &data->rightX, &data->rightY};
			for (int i = 0; i < 4; i++)
				if (sticks[i] != 128)
					*own[i] = sticks[i];
			data->l2 = std::max(data->l2, triggers[0]), data->r2 = std::max(data->r2, triggers[1]);
		}
		Turn(*data, open->gyro, handle == kFirstPadUser);
		data->timestampUs = platform::Microseconds();
		data->connected = 1;
		data->connectedCount = 1;
		return 0;
	}

	int32_t scePadGetControllerInformation(int32_t, PadControllerInformation* information)
	{
		*information = {};
		information->touchResolutionX = kTouchWidth;
		information->touchResolutionY = kTouchHeight;
		information->connected = 1;
		return 0;
	}

	int32_t scePadSetVibration(int32_t handle, const PadVibration* vibration)
	{
		std::lock_guard<std::recursive_mutex> lock(s_mutex);
		if (Open* open = PadOf(handle))
			SDL_RumbleGamepad(open->pad, Strength(vibration->largeMotor), Strength(vibration->smallMotor), 1000);
		return 0;
	}

	int32_t scePadSetLightBar(int32_t handle, const PadColor* color)
	{
		std::lock_guard<std::recursive_mutex> lock(s_mutex);
		const bool on = pcapp::Settings().lights;
		if (Open* open = PadOf(handle))
			SDL_SetGamepadLED(open->pad, on ? color->r : 0, on ? color->g : 0, on ? color->b : 0);
		return 0;
	}

	int32_t scePadSetMotionSensorState(int32_t, bool) { return 0; }
	int32_t scePadSetVibrationMode(int32_t, int32_t) { return 0; }
}
