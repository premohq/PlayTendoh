// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: controllers.h's prompts and pictures. The font, the drawings and the photographs are made
// by tools/render-controllers.py; the places below are read off them (pc/ui/CREDITS.txt says whose they are).
#include "controllers.h"
#include "options.h"
#include "../../port/app/paths.h"
#include "../../port/platform/platform.h"
#include "../../port/ui/canvas.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <string_view>
#include <vector>

namespace pcapp
{
	namespace
	{
		constexpr int kKinds = 7;

		// what each kind lacks (the font has no glyph there)
		bool Has(ps5pad::Labels kind, Input input)
		{
			if (kind == ps5pad::Labels::PlayStation)
				return input != Input::Guide;
			if (kind == ps5pad::Labels::GameCube)
				return input != Input::Create && input != Input::Touchpad && input != Input::L1 && input != Input::L3 && input != Input::R3 && input != Input::Guide;
			return true;
		}

		// -- the pictures ---------------------------------------------------------------------------------

		// The controllers in hand: 1000 x 643 pictures of 1400 x 900 units, the places in units, by the names the
		// mappings keep an input by (azahar/controls.cpp's kInputNames, in its order)
		constexpr const char* kInputs[] = {"Cross", "Circle", "Square", "Triangle", "L1", "R1", "L2", "R2", "L3", "R3", "Create", "Options",
			"D-pad up", "D-pad down", "D-pad left", "D-pad right", "Left stick", "Right stick", "Touchpad click"};
		constexpr float kUnits = 1000.0f / 1400.0f;
		struct Spot
		{
			float x, y, radius; // 0: not on it
		};
		struct Drawing
		{
			const char* file;
			float part[4]; // the picture's pixels with the controller in them: left, top, width, height
			Spot spots[std::size(kInputs)];
		};
		constexpr Drawing kDrawings[] = {
			{"dualsense", {117, 63, 766, 516}, {{1035, 388, 32}, {1114, 308, 32}, {955, 308, 32}, {1035, 229, 32}, {372, 129, 34}, {1028, 129, 34}, {366, 101, 34}, {1034, 101, 34},
				{525, 457, 56}, {873, 457, 56}, {451, 187, 26}, {949, 187, 26}, {363, 239, 28}, {363, 377, 28}, {299, 308, 28}, {428, 308, 28},
				{525, 457, 72}, {873, 457, 72}, {700, 222, 60}}},
			{"xbox", {159, 80, 683, 483}, {{935, 367, 34}, {997, 305, 34}, {874, 305, 34}, {935, 244, 34}, {468, 166, 36}, {932, 166, 36}, {490, 140, 36}, {910, 140, 36},
				{462, 309, 44}, {821, 446, 44}, {632, 304, 26}, {766, 304, 26}, {575, 412, 26}, {575, 496, 26}, {533, 454, 26}, {617, 454, 26},
				{462, 309, 58}, {821, 446, 58}, {632, 304, 26}}},
			{"switch-pro", {159, 81, 682, 480}, {{941, 385, 36}, {1014, 323, 36}, {871, 323, 36}, {941, 262, 36}, {451, 167, 36}, {948, 167, 36}, {480, 140, 36}, {920, 140, 36},
				{449, 323, 46}, {820, 447, 46}, {587, 254, 24}, {813, 254, 24}, {559, 407, 26}, {559, 491, 26}, {517, 449, 26}, {601, 449, 26},
				{449, 323, 62}, {820, 447, 62}, {587, 254, 24}}},
			{"joycons", {150, 69, 698, 505}, {{945, 339, 28}, {997, 290, 28}, {895, 290, 28}, {945, 239, 28}, {457, 130, 32}, {944, 130, 32}, {385, 165, 32}, {1016, 165, 32},
				{457, 289, 42}, {946, 472, 42}, {523, 187, 24}, {880, 188, 24}, {456, 421, 28}, {456, 521, 28}, {405, 472, 28}, {508, 472, 28},
				{457, 289, 58}, {946, 472, 58}, {523, 187, 24}}},
			{"joycon-left", {248, 198, 504, 247}, {{721, 542, 28}, {771, 491, 28}, {672, 491, 28}, {721, 440, 28}, {546, 306, 34}, {810, 306, 34}, {}, {},
				{538, 491, 42}, {}, {}, {437, 425, 26}, {}, {}, {}, {}, {538, 491, 58}, {}, {}}},
			{"joycon-right", {248, 198, 504, 247}, {{860, 545, 28}, {909, 493, 28}, {809, 493, 28}, {860, 441, 28}, {587, 304, 34}, {850, 304, 34}, {}, {},
				{677, 493, 42}, {}, {}, {961, 428, 26}, {}, {}, {}, {}, {677, 493, 58}, {}, {}}},
			{"switch2-pro", {159, 77, 682, 488}, {{935, 386, 38}, {1009, 321, 38}, {862, 321, 38}, {935, 256, 38}, {452, 163, 36}, {948, 163, 36}, {490, 138, 36}, {910, 138, 36},
				{451, 321, 48}, {809, 452, 48}, {589, 250, 24}, {809, 250, 24}, {566, 410, 26}, {566, 494, 26}, {524, 452, 26}, {608, 452, 26},
				{451, 321, 64}, {809, 452, 64}, {589, 250, 24}}},
			{"joycons2", {187, 63, 622, 518}, {{935, 330, 28}, {986, 281, 28}, {884, 281, 28}, {935, 232, 28}, {450, 125, 32}, {950, 125, 32}, {385, 165, 32}, {1015, 165, 32},
				{461, 282, 42}, {935, 456, 42}, {523, 185, 24}, {874, 183, 24}, {462, 407, 28}, {462, 507, 28}, {410, 458, 28}, {514, 458, 28},
				{461, 282, 58}, {935, 456, 58}, {523, 185, 24}}},
			// SDL gives its Z as the right shoulder, and its L and R as the triggers they are
			{"gamecube", {156, 53, 690, 537}, {{983, 313, 56}, {1085, 289, 40}, {877, 365, 36}, {955, 214, 40}, {}, {1020, 178, 36}, {394, 150, 36}, {1016, 145, 36},
				{}, {}, {}, {699, 322, 28}, {547, 473, 26}, {547, 557, 26}, {505, 515, 26}, {589, 515, 26}, {414, 311, 72}, {852, 517, 72}, {}}},
		};
		static_assert(std::size(kDrawings) == (size_t)Look::Count);

		// The systems' own controllers: pixels of pc/ui/systems' pictures, by the emulated button's name in the
		// launcher's lists. up: the picture is turned, and this is its way up as long as from the middle to an arm's
		// end (a D-pad's or a stick's directions)
		struct Button
		{
			const char* name;
			float x, y, radius;
			float upX = 0, upY = 0;
		};
		struct Controller
		{
			const char* system;
			const char* file;
			std::vector<Button> buttons;
		};
		const std::vector<Controller>& Controllers()
		{
			static const std::vector<Controller> controllers = [] {
				std::vector<Controller> all = {
					{"nes", "nes", {{"D-pad", 110, 208, 18, 0, -43}, {"Select", 254, 239, 26}, {"Start", 338, 239, 26}, {"B", 449, 239, 34}, {"A", 532, 239, 34}}},
					{"fds", "fds", {{"D-pad", 147, 118, 17, 13, -33}, {"Select", 252, 188, 24}, {"Start", 322, 219, 24}, {"B", 416, 257, 33}, {"A", 488, 285, 33}}},
					{"snes", "snes", {{"D-pad", 135, 180, 17, 0, -38}, {"Select", 260, 200, 26}, {"Start", 330, 200, 26}, {"X", 504, 132, 28}, {"Y", 442, 180, 28},
						{"A", 565, 178, 28}, {"B", 503, 227, 28}, {"L", 140, 44, 24}, {"R", 500, 44, 24}}},
					// ParaLLEl's own layout: its A is the pad's bottom button and its B the left one, whatever the letters say
					{"n64", "n64", {{"D-pad", 92, 160, 13, 0, -26}, {"Start", 239, 174, 22}, {"B", 362, 204, 22}, {"Y", 329, 170, 22}, {"L", 85, 66, 24},
						{"R", 395, 66, 24}, {"Circle pad", 241, 265, 46, 0, -28}}},
					{"gb", "gb", {{"D-pad", 53, 325, 12, 0, -23}, {"Select", 94, 395, 19}, {"Start", 140, 397, 19}, {"B", 183, 342, 21}, {"A", 226, 325, 21}}},
					{"gbc", "gbc", {{"D-pad", 61, 319, 12, 0, -23}, {"Select", 121, 396, 17}, {"Start", 163, 396, 17}, {"B", 190, 327, 21}, {"A", 239, 311, 21}}},
					{"gba", "gba", {{"D-pad", 123, 95, 13, 12, -25}, {"Start", 119, 173, 15}, {"Select", 103, 202, 15}, {"B", 502, 238, 26}, {"A", 565, 240, 26},
						{"L", 140, 12, 20}, {"R", 622, 172, 20}}},
					{"vb", "vb", {{"D-pad", 166, 85, 12, 5, -21}, {"Select", 209, 122, 18}, {"Start", 236, 145, 18}, {"B", 343, 174, 19}, {"A", 382, 167, 19}}},
					{"gw", "gw", {{"D-pad", 92, 325, 13, 4, -21}}},
					{"ds", "ds", {{"D-pad", 133, 199, 11, 12, -16}, {"X", 393, 318, 17}, {"Y", 357, 320, 17}, {"A", 395, 341, 17}, {"B", 358, 344, 17},
						{"Start", 297, 361, 12}, {"Select", 277, 375, 12}}},
					{"3ds", "3ds", {{"Circle pad", 101, 256, 30, 5, -20}, {"D-pad", 67, 325, 11, 6, -20}, {"X", 394, 314, 17}, {"Y", 362, 328, 17}, {"A", 407, 338, 17},
						{"B", 376, 353, 17}, {"Select", 126, 379, 17}, {"Home", 188, 394, 17}, {"Start", 250, 412, 17}}},
					{"gamecube", "gamecube", {{"D-pad", 172, 168, 12, 6, -23}, {"Start", 307, 127, 18}, {"A", 429, 156, 34}, {"B", 366, 161, 24}, {"X", 481, 165, 25},
						{"Y", 447, 112, 26}, {"Z", 516, 120, 24}, {"Left stick", 175, 46, 44, 0, -30}, {"C-stick", 307, 220, 44, 0, -30}}},
					{"wii", "wii", {{"D-pad", 470, 59, 10, 5, -18}, {"A", 450, 108, 19}, {"-", 402, 156, 12}, {"Home", 427, 166, 12}, {"+", 453, 171, 12}, {"1", 391, 252, 15},
						{"2", 379, 282, 15}, {"Nunchuk stick", 215, 14, 24, 0, -14}, {"Nunchuk C", 278, 60, 16}, {"Nunchuk Z", 270, 106, 18}}},
					{"wiiu", "wiiu", {{"Left stick", 56, 77, 34, 0, -26}, {"Right stick", 584, 77, 34, 0, -26}, {"D-pad", 84, 150, 13, 0, -22}, {"X", 558, 123, 17},
						{"Y", 533, 149, 17}, {"A", 584, 149, 17}, {"B", 558, 174, 17}, {"+", 530, 215, 14}, {"-", 530, 248, 14}, {"Home", 319, 301, 19}, {"L", 60, 12, 22}, {"R", 580, 12, 22}}},
					{"wiiu-pro", "wiiu-pro", {{"Left stick", 138, 65, 46, 0, -28}, {"Right stick", 501, 65, 46, 0, -28}, {"D-pad", 203, 159, 15, 0, -30}, {"-", 269, 96, 20}, {"Home", 320, 98, 20},
						{"+", 371, 96, 20}, {"X", 435, 124, 25}, {"Y", 391, 157, 25}, {"A", 479, 157, 25}, {"B", 434, 194, 25}, {"L", 118, 14, 24}, {"R", 522, 14, 24}}},
					{"switch", "switch", {{"Left stick", 53, 70, 27, 2, -20}, {"Right stick", 576, 219, 27, 2, -20}, {"D-pad", 47, 143, 13, 3, -20}, {"-", 83, 32, 13}, {"+", 563, 95, 13},
						{"X", 588, 121, 14}, {"Y", 564, 139, 14}, {"A", 608, 145, 14}, {"B", 583, 162, 14}, {"L", 50, 8, 18}, {"R", 612, 82, 18}}},
				};
				// the systems played with another's controller
				auto same = [&](const char* system, const char* as) {
					for (const Controller& controller : std::vector<Controller>(all))
						if (std::string_view(controller.system) == as)
							all.push_back({system, controller.file, controller.buttons});
				};
				same("vs", "nes");
				same("satellaview", "snes");
				same("sgb", "snes");
				same("n64dd", "n64");
				return all;
			}();
			return controllers;
		}

		constexpr std::string_view kWays[] = {" up", " down", " left", " right"};
		// "Left stick up" into "Left stick" and 0 (kWays); -1: no direction ("Left stick click" is the stick)
		std::pair<std::string, int> Direction(std::string name)
		{
			if (const size_t more = name.find(','); more != std::string::npos) // "D-pad up, by stick"
				name.resize(more);
			for (int way = 0; way < 4; way++)
				if (name.ends_with(kWays[way]))
					return {name.substr(0, name.size() - kWays[way].size()), way};
			if (name.ends_with(" click") && name != "Touchpad click")
				name.resize(name.size() - 6);
			return {name, -1};
		}

		// a place, and with a stick's direction the dot that says which
		void Mark(std::vector<platform::PictureMark>& marks, float x, float y, float radius, bool held = false, float dotX = 0, float dotY = 0)
		{
			marks.push_back({x, y, radius, held, false});
			if (dotX || dotY)
				marks.push_back({x + dotX, y + dotY, radius * 0.24f, held, true});
		}

		const Spot* SpotOf(const Drawing& drawing, std::string_view name)
		{
			for (size_t i = 0; i < std::size(kInputs); i++)
				if (name == kInputs[i])
					return drawing.spots[i].radius > 0 ? &drawing.spots[i] : nullptr;
			return nullptr;
		}

		// a drawing with an input ringed
		platform::ControllerPicture Drawn(const Drawing& drawing, const std::string& input)
		{
			platform::ControllerPicture picture;
			picture.file = std::string("controllers/") + drawing.file + ".png";
			picture.lines = true;
			std::copy(std::begin(drawing.part), std::end(drawing.part), picture.part);
			const auto [name, way] = Direction(input);
			const bool stick = way >= 0 && name != "D-pad";
			if (const Spot* on = SpotOf(drawing, stick || way < 0 ? name : input))
			{
				const float reach = stick ? on->radius * 0.62f * kUnits : 0;
				Mark(picture.marks, on->x * kUnits, on->y * kUnits, on->radius * kUnits, false, way == 2 ? -reach : way == 3 ? reach : 0,
					way == 0 ? -reach : way == 1 ? reach : 0);
			}
			return picture;
		}
	}

	char32_t KeyPrompt(int scancode)
	{
		if (scancode <= 0 || scancode >= 0x100)
			return 0;
		// a letter by what the player's layout has on that key (a French keyboard's A is where Q is)
		const SDL_Keycode key = SDL_GetKeyFromScancode((SDL_Scancode)scancode, SDL_KMOD_NONE, false);
		if (key >= 'a' && key <= 'z')
			scancode = SDL_SCANCODE_A + (int)(key - 'a');
		// the keys the font has (tools/render-controllers.py's KEYS); a mark only where that key types it
		static constexpr std::pair<int, SDL_Keycode> kMarks[] = {{45, '-'}, {46, '='}, {47, '['}, {48, ']'}, {49, '\\'}, {51, ';'}, {52, '\''}, {53, '`'},
			{54, ','}, {55, '.'}, {56, '/'}};
		const bool drawn = (scancode >= 4 && scancode <= 44) || (scancode >= 57 && scancode <= 83) || scancode == 87 || scancode == 88 ||
			(scancode >= 224 && scancode <= 231) ||
			std::any_of(std::begin(kMarks), std::end(kMarks), [&](const auto& mark) { return mark.first == scancode && mark.second == key; });
		return drawn ? 0xf0400 + (char32_t)scancode : 0;
	}

	char32_t Prompt(ps5pad::Labels kind, Input input)
	{
		if (kind == ps5pad::Labels::Keyboard && input != Input::LeftStick && input != Input::RightStick && input != Input::DPad && input != Input::Guide)
			return KeyPrompt(KeyOf(input));
		return Has(kind, input) && (int)kind < kKinds ? 0xf0000 + (char32_t)kind * 32 + (char32_t)input : 0;
	}

	std::string Utf8(char32_t c)
	{
		std::string out;
		if (c < 0x80)
			out += (char)c;
		else if (c < 0x800)
			out += {(char)(0xc0 | c >> 6), (char)(0x80 | (c & 0x3f))};
		else if (c < 0x10000)
			out += {(char)(0xe0 | c >> 12), (char)(0x80 | (c >> 6 & 0x3f)), (char)(0x80 | (c & 0x3f))};
		else
			out += {(char)(0xf0 | c >> 18), (char)(0x80 | (c >> 12 & 0x3f)), (char)(0x80 | (c >> 6 & 0x3f)), (char)(0x80 | (c & 0x3f))};
		return out;
	}
}

namespace platform
{
	const std::string* ButtonPrompts()
	{
		using pcapp::Input;
		// in ui::Icon's order (Cross to R2), then R3
		static constexpr Input kIcons[] = {Input::Cross, Input::Circle, Input::Square, Input::Triangle, Input::Options, Input::Touchpad, Input::L1, Input::R1,
			Input::L2, Input::R2, Input::R3};
		static_assert((int)ui::Icon::Cross == 0 && (int)ui::Icon::R2 == 9);
		static std::string s_prompts[std::size(kIcons)];
		const ps5pad::Labels kind = ps5pad::ButtonLabels();
		if (kind == ps5pad::Labels::PlayStation)
			return nullptr; // the UI kit's own shapes, as on the console
		for (size_t i = 0; i < std::size(kIcons); i++)
		{
			const char32_t prompt = pcapp::Prompt(kind, kIcons[i]);
			s_prompts[i] = prompt ? pcapp::Utf8(prompt) : std::string();
		}
		return s_prompts;
	}

	ControllerPicture HandPicture(int player, const std::string& input)
	{
		using namespace pcapp;
		const Pad pad = PadInHand(player);
		if (pad.keyboard)
			return {};
		const Drawing& drawing = kDrawings[(size_t)pad.look];
		ControllerPicture picture = Drawn(drawing, input);
		// what is pressed now, lit: the picture is the controller's test too
		ps5pad::Data data{};
		if (ps5pad::Read(player, data))
		{
			static constexpr std::pair<uint32_t, const char*> kHeld[] = {{ps5pad::kCross, "Cross"}, {ps5pad::kCircle, "Circle"}, {ps5pad::kSquare, "Square"},
				{ps5pad::kTriangle, "Triangle"}, {ps5pad::kL1, "L1"}, {ps5pad::kR1, "R1"}, {ps5pad::kL2, "L2"}, {ps5pad::kR2, "R2"}, {ps5pad::kL3, "L3"},
				{ps5pad::kR3, "R3"}, {ps5pad::kCreate, "Create"}, {ps5pad::kOptions, "Options"}, {ps5pad::kUp, "D-pad up"}, {ps5pad::kDown, "D-pad down"},
				{ps5pad::kLeft, "D-pad left"}, {ps5pad::kRight, "D-pad right"}, {ps5pad::kTouchPad, "Touchpad click"}};
			for (const auto& [bit, name] : kHeld)
				if (const Spot* on = data.buttons & bit ? SpotOf(drawing, name) : nullptr)
					Mark(picture.marks, on->x * kUnits, on->y * kUnits, on->radius * kUnits, true);
			auto stick = [&](const char* name, uint8_t x, uint8_t y) {
				const float dx = (x - 128) / 127.0f, dy = (y - 128) / 127.0f;
				if (const Spot* on = std::hypot(dx, dy) > 0.12f ? SpotOf(drawing, name) : nullptr)
					picture.marks.push_back({(on->x + dx * on->radius) * kUnits, (on->y + dy * on->radius) * kUnits, 14, true, true});
			};
			stick("Left stick", data.leftX, data.leftY);
			stick("Right stick", data.rightX, data.rightY);
		}
		return picture;
	}

	ControllerPicture SystemPicture(const std::string& system, const std::string& button)
	{
		using namespace pcapp;
		ControllerPicture picture;
		if (system == "switch2")
		{
			// no photograph of its own that is free to use: the drawing of its Joy-Con 2, whose buttons are by place there
			static constexpr std::pair<const char*, const char*> kSame[] = {{"A", "Circle"}, {"B", "Cross"}, {"X", "Triangle"}, {"Y", "Square"}, {"L", "L1"}, {"R", "R1"},
				{"ZL", "L2"}, {"ZR", "R2"}, {"+ (Start)", "Options"}, {"- (Select)", "Create"}, {"Left stick click", "L3"}, {"Right stick click", "R3"}};
			std::string place = button;
			for (const auto& [name, input] : kSame)
				if (button == name)
					place = input;
			return Drawn(kDrawings[(size_t)Look::JoyCons2], place);
		}
		for (const Controller& controller : Controllers())
		{
			if (system != controller.system)
				continue;
			picture.file = std::string("systems/") + controller.file + ".png";
			auto [name, way] = Direction(button);
			if (name == "+ (Start)" || name == "- (Select)")
				name.resize(1);
			for (const Button& on : controller.buttons)
			{
				if (name != on.name)
					continue;
				// up, and a quarter turn from it for the others
				const float x = way == 0 ? on.upX : way == 1 ? -on.upX : way == 2 ? on.upY : way == 3 ? -on.upY : 0;
				const float y = way == 0 ? on.upY : way == 1 ? -on.upY : way == 2 ? -on.upX : way == 3 ? on.upX : 0;
				if (name == "D-pad")
					Mark(picture.marks, on.x + x, on.y + y, on.radius);
				else
					Mark(picture.marks, on.x, on.y, on.radius, false, x * 0.7f, y * 0.7f);
			}
		}
		return picture;
	}
}
