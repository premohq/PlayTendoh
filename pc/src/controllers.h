// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: what each kind of controller looks like (controllers.cpp): its buttons as the prompts of
// pc/ui/prompts.ttf, its picture with where each button is on it, and the same of each system's own controller.
#pragma once

#include "../../port/ps5/pad.h"

#include <cstdint>
#include <string>
#include <vector>

namespace pcapp
{
	// The prompts, in the font's order (tools/render-controllers.py's INPUTS)
	enum class Input : uint8_t
	{
		Cross, Circle, Square, Triangle, Options, Create, Touchpad, L1, R1, L2, R2, L3, R3, Up, Down, Left, Right, LeftStick, RightStick, Guide,
		DPad, Count,
	};
	// A button's prompt on a kind of controller; 0: that kind has no such button. The keyboard's are the player's
	// keys (KeyOf). In the launcher; ImGui's 16-bit characters have the same at U+E900 (the in-game menu)
	char32_t Prompt(ps5pad::Labels kind, Input input);
	// A key's prompt by SDL's scancode, for the letter the player's keyboard layout has on it; 0: none
	char32_t KeyPrompt(int scancode);
	std::string Utf8(char32_t character);

	// The controllers' pictures (pc/ui/controllers)
	enum class Look : uint8_t
	{
		DualSense, Xbox, SwitchPro, JoyCons, JoyConLeft, JoyConRight, Switch2Pro, JoyCons2, GameCube, Count,
	};
	struct Pad // a controller in hand (pad.cpp)
	{
		ps5pad::Labels labels = ps5pad::Labels::Keyboard;
		Look look = Look::Xbox;
		bool keyboard = true; // no controller: the keyboard, which has no picture
	};
	Pad PadInHand(int player);

	// The controllers connected, in the players' order (Settings > Controllers)
	struct PadState
	{
		std::string name;
		Pad looks;
		bool gyro = false, wireless = false, charging = false;
		int battery = -1;		  // percent; -1: it has none, or does not say
		bool extras[5] = {};	  // options.h's back buttons it has
	};
	std::vector<PadState> Pads();
	void MovePad(int from, int to); // the two players change controllers
	void ShakePad(int index);		// a short one, to say which it is
}
