// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: a debug build (PLAYTENDEUX_DEBUG) played by a script, for looking at its screens and
// trying its mouse and keys: PLAYTENDEUX_SCRIPT names a file of words, each done some frames after the last:
//
//   up down left right cross circle square triangle l1 r1 l2 r2 options touchpad   a button of the pad
//   click:X,Y  right:X,Y  move:X,Y                 the mouse, in the launcher's 1920 x 1080 layout
//   down:X,Y  up:X,Y                               its button put down there, and let go
//   wheel:N  type:TEXT  key:enter|back|esc         the wheel's notches; typed on the keyboard (_ is a space)
//   wait:FRAMES  shot  quit                        shot: a picture in devloop-shots (port/devloop/grab.h)
#include "app.h"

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
		SDL_Delay(14); // about 60 frames a second, whatever the monitor does (host.cpp)
		if (wait-- > 0)
		{
			if (wait == 6)
				s_scriptButtons = 0;
			return;
		}
		if (at >= words.size())
			return;
		const std::string word = words[at++];
		const std::string name = word.substr(0, word.find(':')), value = word.find(':') == std::string::npos ? "" : word.substr(word.find(':') + 1);
		wait = 14;
		float x = 0, y = 0;
		const bool placed = std::sscanf(value.c_str(), "%f,%f", &x, &y) == 2;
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
			event.key.scancode = value == "enter" ? SDL_SCANCODE_RETURN : value == "back" ? SDL_SCANCODE_BACKSPACE : SDL_SCANCODE_ESCAPE;
			SDL_PushEvent(&event);
		}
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
			for (const auto& [button, mask] : kButtons)
				if (name == button)
					s_scriptButtons = mask;
	}
}

#endif
