// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: the controllers. port/ps5/pad.cpp (the players, the shortcuts, turbo, the
// touchpad as a button) is the console's own; the calls it makes of the PS5 (scePad*, sceUserService*)
// are answered here with SDL3's gamepads, which know most controllers: DualSense and DualShock 4 (their
// touchpad, motion, light bar and rumble), Xbox pads, Switch Pro and Joy-Cons, 8BitDo's, the Steam Deck's
// and Steam Controller's, and the others SDL's mappings name (gamecontrollerdb.txt in the data folder adds
// to them). Each gamepad is a player, in the order they were plugged in, up to four; with none, the
// keyboard is player 1's, and it works beside player 1's pad too.
//
// SDL names the face buttons by their place, so Cross is the bottom one on every pad (an Xbox pad's A, a
// Nintendo pad's B), and the hints name them as that pad does (ps5pad::LabelOf). A pad without a touchpad
// opens the in-game menu (the touchpad and Options together on a DualSense) with its Guide or Home
// button, or with Back and Start together.
//
// The keyboard: the arrows are the D-pad, W A S D the left stick, I J K L the right one; Enter, Space or Z
// is Cross, Esc, Backspace or X Circle, C Square, V Triangle; Q and E are L1 and R1, 1 and 3 L2 and R2,
// Tab Options, F2 Create, F3 the touchpad. In a game, Esc and F1 open its menu.
#include "app.h"
#include "../../port/ps5/pad.h"
#include "../../port/app/paths.h"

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
	constexpr int32_t kKeyboardUser = 1; // the keyboard's "user", while no gamepad is
	constexpr int32_t kFirstPadUser = 2;
	constexpr uint16_t kTouchWidth = 1920, kTouchHeight = 1070; // the DualSense's touchpad, as scePad reports it

	std::recursive_mutex s_mutex;
	// the gamepads open, in the order they came: index + kFirstPadUser is each one's user
	std::vector<SDL_Gamepad*> s_pads;
	bool s_keyboardLast = false;   // the keyboard was pressed after any pad (the hints name its keys)
	std::atomic<bool> s_inGame{false}; // a game runs: Esc opens its menu
	bool s_mappingsRead = false;

	void Refresh()
	{
		// the player's own mappings, for a pad SDL does not know: SDL's format, in the data folder
		if (!s_mappingsRead)
		{
			s_mappingsRead = true;
			const std::string file = pcapp::DataFolder() + "/gamecontrollerdb.txt";
			if (SDL_GetPathInfo(file.c_str(), nullptr))
				SDL_AddGamepadMappingsFromFile(file.c_str());
		}
		// the gamepads unplugged go; new ones join at the end
		std::erase_if(s_pads, [](SDL_Gamepad* pad) {
			if (SDL_GamepadConnected(pad))
				return false;
			SDL_CloseGamepad(pad);
			return true;
		});
		int count = 0;
		SDL_JoystickID* ids = SDL_GetGamepads(&count);
		for (int i = 0; ids && i < count; i++)
		{
			const bool open = std::any_of(s_pads.begin(), s_pads.end(), [&](SDL_Gamepad* pad) { return SDL_GetGamepadID(pad) == ids[i]; });
			if (!open && s_pads.size() < 4)
				if (SDL_Gamepad* pad = SDL_OpenGamepad(ids[i]))
				{
					SDL_SetGamepadSensorEnabled(pad, SDL_SENSOR_GYRO, true);
					SDL_SetGamepadSensorEnabled(pad, SDL_SENSOR_ACCEL, true);
					s_pads.push_back(pad);
				}
		}
		SDL_free(ids);
	}

	SDL_Gamepad* PadOf(int32_t handle)
	{
		const int index = handle - kFirstPadUser;
		return index >= 0 && index < (int)s_pads.size() ? s_pads[index] : nullptr;
	}

	uint8_t Axis(Sint16 value) { return (uint8_t)std::clamp((value + 32768) / 256, 0, 255); }
	uint8_t Trigger(Sint16 value) { return (uint8_t)std::clamp(value / 128, 0, 255); }

	void FromPad(SDL_Gamepad* pad, ps5pad::Data& out)
	{
		using namespace ps5pad;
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
		// the in-game menu on a pad without a touchpad: Guide (Home, the PS button), or Back and Start together,
		// as the DualSense's touchpad and Options
		const bool chord = (out.buttons & (kCreate | kOptions)) == (kCreate | kOptions);
		if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_GUIDE) || (chord && SDL_GetNumGamepadTouchpads(pad) == 0))
			out.buttons = (out.buttons & ~kCreate) | kTouchPad | kOptions;
		if (out.buttons)
			s_keyboardLast = false;
		out.leftX = Axis(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX));
		out.leftY = Axis(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY));
		out.rightX = Axis(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX));
		out.rightY = Axis(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY));
		out.l2 = Trigger(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
		out.r2 = Trigger(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
		if (out.l2 > 30)
			out.buttons |= kL2;
		if (out.r2 > 30)
			out.buttons |= kR2;
		// motion: SDL's gyro in radians a second and acceleration in m/s², the PS5's in g
		float gyro[3]{}, accel[3]{};
		if (SDL_GetGamepadSensorData(pad, SDL_SENSOR_GYRO, gyro, 3))
			std::memcpy(out.angularVelocity, gyro, sizeof(gyro));
		if (SDL_GetGamepadSensorData(pad, SDL_SENSOR_ACCEL, accel, 3))
			for (int i = 0; i < 3; i++)
				out.acceleration[i] = accel[i] / SDL_STANDARD_GRAVITY;
		out.orientation[3] = 1.0f;
		// the touchpad's fingers, in its pixels
		for (int finger = 0; finger < 2 && SDL_GetNumGamepadTouchpads(pad) > 0; finger++)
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
}

namespace pcapp
{
	uint32_t KeyboardButtons(uint8_t sticks[4], uint8_t triggers[2])
	{
		using namespace ps5pad;
		const bool* keys = SDL_GetKeyboardState(nullptr);
		struct Key
		{
			SDL_Scancode key;
			uint32_t button;
		};
		static constexpr Key kKeys[] = {{SDL_SCANCODE_UP, kUp}, {SDL_SCANCODE_DOWN, kDown}, {SDL_SCANCODE_LEFT, kLeft}, {SDL_SCANCODE_RIGHT, kRight},
			{SDL_SCANCODE_RETURN, kCross}, {SDL_SCANCODE_KP_ENTER, kCross}, {SDL_SCANCODE_SPACE, kCross}, {SDL_SCANCODE_Z, kCross},
			{SDL_SCANCODE_BACKSPACE, kCircle}, {SDL_SCANCODE_X, kCircle}, {SDL_SCANCODE_C, kSquare}, {SDL_SCANCODE_V, kTriangle},
			{SDL_SCANCODE_Q, kL1}, {SDL_SCANCODE_E, kR1}, {SDL_SCANCODE_1, kL2}, {SDL_SCANCODE_3, kR2}, {SDL_SCANCODE_TAB, kOptions},
			{SDL_SCANCODE_F2, kCreate}, {SDL_SCANCODE_F3, kTouchPad}, {SDL_SCANCODE_R, kL3}, {SDL_SCANCODE_F, kR3}};
		uint32_t buttons = 0;
#ifdef PLAYTENDEUX_DEBUG
		buttons = s_scriptButtons;
#endif
		// typing in the launcher's keyboard (pointer.cpp): the arrows go over its keys, and the rest
		// type (window.cpp). What was held as it closed (Enter, for one) is not a press of the menu behind it
		static bool s_wasTyping = false;
		if (Typing() || s_wasTyping)
		{
			bool any = keys[SDL_SCANCODE_ESCAPE];
			for (const Key& key : kKeys)
				any |= keys[key.key];
			s_wasTyping = Typing() || any;
			for (int i = 0; i < 4; i++)
				if (Typing() && keys[kKeys[i].key])
					buttons |= kKeys[i].button;
			sticks[0] = sticks[1] = sticks[2] = sticks[3] = 128;
			triggers[0] = triggers[1] = 0;
			if (buttons)
				s_keyboardLast = true;
			return buttons;
		}
		for (const Key& key : kKeys)
			if (keys[key.key])
				buttons |= key.button;
		// Esc: back in the launcher, the menu in a game; F1 the menu anywhere
		if (keys[SDL_SCANCODE_F1] || (keys[SDL_SCANCODE_ESCAPE] && s_inGame))
			buttons |= kTouchPad | kOptions;
		else if (keys[SDL_SCANCODE_ESCAPE])
			buttons |= kCircle;
		sticks[0] = keys[SDL_SCANCODE_A] ? 0 : keys[SDL_SCANCODE_D] ? 255 : 128;
		sticks[1] = keys[SDL_SCANCODE_W] ? 0 : keys[SDL_SCANCODE_S] ? 255 : 128;
		sticks[2] = keys[SDL_SCANCODE_J] ? 0 : keys[SDL_SCANCODE_L] ? 255 : 128;
		sticks[3] = keys[SDL_SCANCODE_I] ? 0 : keys[SDL_SCANCODE_K] ? 255 : 128;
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
		// each button as an Xbox pad, a Nintendo pad (by place) and the keyboard have it, and as the PC's own
		// words name it (pc/lang)
		struct Name
		{
			uint32_t button;
			const char* word;
			const char* names[3];
		};
		constexpr Name kNames[] = {{kCross, "Cross", {"A", "B", "Enter"}}, {kCircle, "Circle", {"B", "A", "Esc"}}, {kSquare, "Square", {"X", "Y", "C"}},
			{kTriangle, "Triangle", {"Y", "X", "V"}}, {kOptions, "Options", {"Menu", "+", "Tab"}}, {kTouchPad, "Touchpad", {"View", "-", "F3"}},
			{kL1, "L1", {"LB", "L", "Q"}}, {kR1, "R1", {"RB", "R", "E"}}, {kL2, "L2", {"LT", "ZL", "1"}}, {kR2, "R2", {"RT", "ZR", "3"}},
			{kL3, "L3", {"LS", "LS", "R"}}, {kR3, "R3", {"RS", "RS", "F"}}};
	}

	Labels ButtonLabels()
	{
		std::lock_guard<std::recursive_mutex> lock(s_mutex);
		if (s_keyboardLast || s_pads.empty())
			return Labels::Keyboard;
		switch (SDL_GetGamepadButtonLabel(s_pads[0], SDL_GAMEPAD_BUTTON_SOUTH))
		{
		case SDL_GAMEPAD_BUTTON_LABEL_A: return Labels::Xbox;
		case SDL_GAMEPAD_BUTTON_LABEL_B: return Labels::Nintendo;
		default: return Labels::PlayStation;
		}
	}

	const char* LabelOf(uint32_t button)
	{
		const int set = (int)ButtonLabels();
		for (const auto& name : kNames)
			if (name.button == button)
				return set ? name.names[set - 1] : "";
		return "";
	}
}

namespace pcapp
{
	std::vector<std::vector<std::pair<std::string, std::string>>> ButtonNames()
	{
		std::vector<std::vector<std::pair<std::string, std::string>>> sets(4);
		const std::string porpoise = ps5paths::DesktopShown(ps5paths::OnConsole("/data/porpoise"));
		for (int set = 0; set < 4; set++)
		{
			for (const auto& name : ps5pad::kNames)
			{
				const std::string word = name.word;
				const std::string shown = set ? name.names[set - 1] : word.size() == 2 || word == "Options" ? word : "@" + word;
				sets[set].push_back({"[" + word + "]", shown});
				if (word == "Touchpad")
					sets[set].push_back({"[touchpad]", shown});
			}
			// the in-game menu's own
			sets[set].push_back({"[menu]", set == 0 ? "Touchpad + Options" : set == 1 ? "View + Menu" : set == 2 ? "- and +" : "Esc"});
			sets[set].push_back({"[porpoise]", porpoise});
		}
		return sets;
	}
}

extern "C"
{
	int32_t sceUserServiceInitialize(void*) { return 0; }

	int32_t sceUserServiceGetLoginUserIdList(LoginUserIdList* list)
	{
		std::lock_guard<std::recursive_mutex> lock(s_mutex);
		Refresh();
		std::fill(std::begin(list->userId), std::end(list->userId), -1);
		if (s_pads.empty())
			list->userId[0] = kKeyboardUser;
		for (size_t i = 0; i < s_pads.size() && i < 4; i++)
			list->userId[i] = kFirstPadUser + (int32_t)i;
		return 0;
	}

	int32_t sceUserServiceGetForegroundUser(int32_t* user)
	{
		std::lock_guard<std::recursive_mutex> lock(s_mutex);
		Refresh();
		*user = s_pads.empty() ? kKeyboardUser : kFirstPadUser;
		return 0;
	}

	int32_t sceUserServiceGetInitialUser(int32_t* user) { return sceUserServiceGetForegroundUser(user); }

	int32_t sceUserServiceGetUserName(int32_t user, char* name, size_t size)
	{
		std::string who;
		if (user == kKeyboardUser)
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
		if (handle == kKeyboardUser)
		{
			uint8_t sticks[4], triggers[2];
			data->buttons = pcapp::KeyboardButtons(sticks, triggers);
			data->leftX = sticks[0], data->leftY = sticks[1], data->rightX = sticks[2], data->rightY = sticks[3];
			data->l2 = triggers[0], data->r2 = triggers[1];
			data->orientation[3] = 1.0f;
			data->connected = 1;
			data->connectedCount = 1;
			return 0;
		}
		SDL_Gamepad* pad = PadOf(handle);
		if (!pad || !SDL_GamepadConnected(pad))
			return -1;
		FromPad(pad, *data);
		// the keyboard works beside player 1's gamepad too
		if (handle == kFirstPadUser)
		{
			uint8_t sticks[4], triggers[2];
			data->buttons |= pcapp::KeyboardButtons(sticks, triggers);
		}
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
		if (SDL_Gamepad* pad = PadOf(handle))
			SDL_RumbleGamepad(pad, (Uint16)(vibration->largeMotor * 257), (Uint16)(vibration->smallMotor * 257), 1000);
		return 0;
	}

	int32_t scePadSetLightBar(int32_t handle, const PadColor* color)
	{
		std::lock_guard<std::recursive_mutex> lock(s_mutex);
		if (SDL_Gamepad* pad = PadOf(handle))
			SDL_SetGamepadLED(pad, color->r, color->g, color->b);
		return 0;
	}

	int32_t scePadSetMotionSensorState(int32_t, bool) { return 0; }
	int32_t scePadSetVibrationMode(int32_t, int32_t) { return 0; }
}
