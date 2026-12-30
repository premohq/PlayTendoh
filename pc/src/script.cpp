// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: a debug build (PLAYTENDEUX_DEBUG) played by a script, for looking at its screens and
// trying its mouse and keys: PLAYTENDEUX_SCRIPT names a file of words, each done some frames after the last:
//
//   up down left right cross circle square triangle l1 r1 l2 r2 options touchpad   a button of the pad;
//   touchpad+options                             or several at once (here a game's menu)
//   cross:90                                     held for so many frames
//   click:X,Y  right:X,Y  move:X,Y                 the mouse, in the launcher's 1920 x 1080 layout
//   down:X,Y  up:X,Y                               its button put down there, and let go
//   wheel:N  type:TEXT  key:enter|back|esc         the wheel's notches; typed on the keyboard (_ is a space)
//   pad:xbox|xbox360|ps5|switch|switch2|joycons|gamecube|steam|elite     a controller connected, none of it real
//   unplug  tilt:X,Y,Z                           the last one taken away; its gyro, in radians a second
//   size:W,H  minimize  restore                  the window, resized as by its edge
// PLAYTENDEUX_HIDDEN set: its window is never shown.
//   wait:FRAMES  shot  quit                        shot: a picture in devloop-shots (port/devloop/grab.h)
#include "app.h"

#include <cstdlib>

bool pcapp::Grabs()
{
#ifdef PLAYTENDEUX_DEBUG
	return std::getenv("PLAYTENDEUX_SCRIPT") != nullptr;
#else
	return false;
#endif
}

#ifdef PLAYTENDEUX_DEBUG

#include "../../port/ps5/pad.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace pcapp
{
	uint32_t s_scriptButtons = 0; // held by the script now (pad.cpp)

	namespace
	{
		// A controller made of SDL's virtual joystick, with the numbers of a real one, for which SDL knows it. The
		// script's buttons are the last one's while there is one
		struct Made
		{
			SDL_JoystickID id = 0;
			SDL_Joystick* joystick = nullptr;
		};
		std::vector<Made> s_made;

		void Connect(const std::string& kind)
		{
			struct Kind
			{
				const char* word;
				const char* name;
				Uint16 vendor, product;
				SDL_GamepadType type;
				bool gyro, paddles;
			};
			static constexpr Kind kKinds[] = {{"xbox", "Xbox Wireless Controller", 0x045e, 0x0b12, SDL_GAMEPAD_TYPE_XBOXONE, false, false},
				{"elite", "Xbox Elite Series 2 Controller", 0x045e, 0x0b00, SDL_GAMEPAD_TYPE_XBOXONE, false, true},
				{"xbox360", "Xbox 360 Controller", 0x045e, 0x028e, SDL_GAMEPAD_TYPE_XBOX360, false, false},
				{"ps5", "DualSense Wireless Controller", 0x054c, 0x0ce6, SDL_GAMEPAD_TYPE_PS5, true, false},
				{"switch", "Nintendo Switch Pro Controller", 0x057e, 0x2009, SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO, true, false},
				{"switch2", "Nintendo Switch 2 Pro Controller", 0x057e, 0x2069, SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO, true, false},
				{"joycons", "Nintendo Switch Joy-Con (L/R)", 0x057e, 0x2008, SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR, true, false},
				{"gamecube", "Nintendo GameCube Controller", 0x057e, 0x0337, SDL_GAMEPAD_TYPE_GAMECUBE, false, false},
				{"steam", "Steam Controller", 0x28de, 0x1142, SDL_GAMEPAD_TYPE_STEAM, true, true}};
			for (const Kind& made : kKinds)
			{
				if (kind != made.word)
					continue;
				SDL_VirtualJoystickDesc desc;
				SDL_INIT_INTERFACE(&desc);
				desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
				desc.vendor_id = made.vendor, desc.product_id = made.product;
				desc.name = made.name;
				desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
				desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
				desc.axis_mask = (1u << SDL_GAMEPAD_AXIS_COUNT) - 1;
				desc.button_mask = (1u << (SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1)) - 1;
				if (made.paddles)
					desc.button_mask |= 1u << SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1 | 1u << SDL_GAMEPAD_BUTTON_LEFT_PADDLE1 | 1u << SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2 |
						1u << SDL_GAMEPAD_BUTTON_LEFT_PADDLE2 | 1u << SDL_GAMEPAD_BUTTON_MISC1;
				static const SDL_VirtualJoystickSensorDesc kSensors[] = {{SDL_SENSOR_GYRO, 250}, {SDL_SENSOR_ACCEL, 250}};
				if (made.gyro)
					desc.sensors = kSensors, desc.nsensors = 2;
				const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
				SDL_Joystick* joystick = id ? SDL_OpenJoystick(id) : nullptr;
				std::fprintf(stderr, "[script] %s: %s\n", made.word, joystick ? SDL_GetGamepadStringForType(SDL_GetGamepadTypeForID(id)) : SDL_GetError());
				if (joystick)
				{
					s_made.push_back({id, joystick});
					for (const int trigger : {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER})
						SDL_SetJoystickVirtualAxis(joystick, trigger, SDL_JOYSTICK_AXIS_MIN);
				}
			}
		}

		// the pad's button held as the script's, by SDL's own names
		void Hold(uint32_t mask)
		{
			using namespace ps5pad;
			static constexpr std::pair<uint32_t, int> kSame[] = {{kCross, SDL_GAMEPAD_BUTTON_SOUTH}, {kCircle, SDL_GAMEPAD_BUTTON_EAST}, {kSquare, SDL_GAMEPAD_BUTTON_WEST},
				{kTriangle, SDL_GAMEPAD_BUTTON_NORTH}, {kL1, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER}, {kR1, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
				{kL3, SDL_GAMEPAD_BUTTON_LEFT_STICK}, {kR3, SDL_GAMEPAD_BUTTON_RIGHT_STICK}, {kOptions, SDL_GAMEPAD_BUTTON_START},
				{kTouchPad, SDL_GAMEPAD_BUTTON_BACK}, {kUp, SDL_GAMEPAD_BUTTON_DPAD_UP}, {kDown, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
				{kLeft, SDL_GAMEPAD_BUTTON_DPAD_LEFT}, {kRight, SDL_GAMEPAD_BUTTON_DPAD_RIGHT}};
			SDL_Joystick* const joystick = s_made.back().joystick;
			for (const auto& [bit, button] : kSame)
				SDL_SetJoystickVirtualButton(joystick, button, mask & bit);
			SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, mask & kL2 ? SDL_JOYSTICK_AXIS_MAX : SDL_JOYSTICK_AXIS_MIN);
			SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, mask & kR2 ? SDL_JOYSTICK_AXIS_MAX : SDL_JOYSTICK_AXIS_MIN);
		}

		void Mouse(Uint32 type, float x, float y, Uint8 button)
		{
			int width = 0, height = 0;
			SDL_GetWindowSize(Window(), &width, &height);
			const float scale = std::min(width / 1920.0f, height / 1080.0f);
			SDL_Event event{};
			event.type = type;
			x = x * scale + (width - 1920 * scale) / 2, y = y * scale + (height - 1080 * scale) / 2;
			if (type == SDL_EVENT_MOUSE_MOTION)
				event.motion.x = x, event.motion.y = y;
			else
				event.button.x = x, event.button.y = y, event.button.button = button;
			SDL_PushEvent(&event);
		}
	}

	void Script()
	{
		static std::vector<std::string> words = [] {
			std::vector<std::string> read;
			if (const char* file = std::getenv("PLAYTENDEUX_SCRIPT"))
			{
				std::ifstream in(file);
				for (std::string word; in >> word;)
					read.push_back(word);
			}
			return read;
		}();
		static size_t at = 0;
		static int wait = 30;
		if (words.empty())
			return;
		// about 60 frames a second, whatever the monitor does (host.cpp): what is left of one, none after a slow one
		static uint64_t s_last = 0;
		if (const uint64_t spent = SDL_GetTicks() - s_last; spent < 16)
			SDL_Delay((uint32_t)(16 - spent));
		s_last = SDL_GetTicks();
		if (wait-- > 0)
		{
			if (wait == 6)
			{
				s_scriptButtons = 0;
				if (!s_made.empty())
					Hold(0);
			}
			return;
		}
		if (at >= words.size())
			return;
		const std::string word = words[at++];
		const std::string name = word.substr(0, word.find(':')), value = word.find(':') == std::string::npos ? "" : word.substr(word.find(':') + 1);
		wait = 14;
		float x = 0, y = 0;
		const bool placed = name != "tilt" && name != "size" && std::sscanf(value.c_str(), "%f,%f", &x, &y) == 2;
		static const std::pair<const char*, uint32_t> kButtons[] = {{"up", ps5pad::kUp}, {"down", ps5pad::kDown}, {"left", ps5pad::kLeft},
			{"right", ps5pad::kRight}, {"cross", ps5pad::kCross}, {"circle", ps5pad::kCircle}, {"square", ps5pad::kSquare},
			{"triangle", ps5pad::kTriangle}, {"l1", ps5pad::kL1}, {"r1", ps5pad::kR1}, {"l2", ps5pad::kL2}, {"r2", ps5pad::kR2},
			{"options", ps5pad::kOptions}, {"touchpad", ps5pad::kTouchPad}, {"r3", ps5pad::kR3}};
		if (placed)
		{
			Mouse(SDL_EVENT_MOUSE_MOTION, x, y, 0);
			if (name == "click" || name == "down")
				Mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y, SDL_BUTTON_LEFT);
			if (name == "right")
				Mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y, SDL_BUTTON_RIGHT);
			if (name == "click" || name == "up")
				Mouse(SDL_EVENT_MOUSE_BUTTON_UP, x, y, SDL_BUTTON_LEFT);
		}
		else if (name == "wheel")
		{
			SDL_Event event{};
			event.type = SDL_EVENT_MOUSE_WHEEL;
			event.wheel.y = (float)std::atof(value.c_str());
			SDL_PushEvent(&event);
		}
		else if (name == "type")
		{
			static std::string typed; // SDL keeps the pointer until the event is read
			typed = value;
			std::replace(typed.begin(), typed.end(), '_', ' ');
			SDL_Event event{};
			event.type = SDL_EVENT_TEXT_INPUT;
			event.text.text = typed.c_str();
			SDL_PushEvent(&event);
		}
		else if (name == "key")
		{
			SDL_Event event{};
			event.type = SDL_EVENT_KEY_DOWN;
			event.key.scancode = value == "enter" ? SDL_SCANCODE_RETURN : value == "back" ? SDL_SCANCODE_BACKSPACE : value == "esc" ? SDL_SCANCODE_ESCAPE :
				SDL_GetScancodeFromName(value.c_str());
			SDL_PushEvent(&event);
		}
		else if (name == "pad")
		{
			Connect(value);
			wait = 150; // until the launcher looks for controllers again
		}
		else if (name == "unplug" && !s_made.empty())
		{
			SDL_CloseJoystick(s_made.back().joystick);
			SDL_DetachVirtualJoystick(s_made.back().id);
			s_made.pop_back();
			wait = 150;
		}
		else if (name == "tilt" && !s_made.empty())
		{
			float turn[3] = {};
			std::sscanf(value.c_str(), "%f,%f,%f", &turn[0], &turn[1], &turn[2]);
			SDL_SendJoystickVirtualSensorData(s_made.back().joystick, SDL_SENSOR_GYRO, SDL_GetTicksNS(), turn, 3);
		}
		else if (name == "size" && std::sscanf(value.c_str(), "%f,%f", &x, &y) == 2)
			SDL_SetWindowSize(Window(), (int)x, (int)y);
		else if (name == "minimize")
			SDL_MinimizeWindow(Window());
		else if (name == "restore")
			SDL_RestoreWindow(Window());
		else if (name == "wait")
			wait = std::atoi(value.c_str());
		else if (name == "shot")
		{
			std::ofstream(ProgramFolder() + "/devloop-shot");
			wait = 30;
		}
		else if (name == "quit")
		{
			SDL_Event event{};
			event.type = SDL_EVENT_QUIT;
			SDL_PushEvent(&event);
		}
		else
		{
			uint32_t pressed = 0;
			if (!value.empty())
				wait = std::atoi(value.c_str()) + 7;
			for (const auto& [button, mask] : kButtons)
				if (("+" + name + "+").find("+" + std::string(button) + "+") != std::string::npos)
					pressed |= mask;
			if (s_made.empty())
				s_scriptButtons = pressed;
			else
				Hold(pressed);
		}
	}
}

#endif
