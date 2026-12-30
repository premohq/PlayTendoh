// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: the settings a PC has and the PS5 has not, kept in pc.json beside the app's own
// (ps5cemu.json, which every platform's launcher reads and writes): the controllers' and the keys'. Read from
// any thread; the launcher changes them (own_settings.cpp).
#pragma once

#include "controllers.h"

#include <atomic>
#include <cstdint>
#include <string>

namespace pcapp
{
	enum class Prompts : int { Automatic, Xbox, PlayStation, Nintendo, Steam, Keyboard, Count };
	enum class Gyro : int { Off, WhileL2, Always, Count };

	// What a back button (or a Share button) does: nothing, a shortcut of the in-game menu's, or another button
	enum class Extra : int { Nothing, Menu, SaveState, LoadState, SwapScreens, CornerScreen, Cross, Circle, Square, Triangle, L1, R1, L2, R2, L3, R3, Count };
	constexpr int kExtras = 5; // SDL's right and left paddles, upper then lower, and MISC1

	struct Options
	{
		std::atomic<int> prompts{0};	   // Prompts
		std::atomic<int> deadzone{5};	   // the sticks', percent, before any emulator's own
		std::atomic<int> rumble{100};	   // the motors' strength, percent
		std::atomic<int> lights{1};		   // a controller's light in the launcher's colour
		std::atomic<int> background{0};	   // controllers read while another window is in front
		std::atomic<int> gyro{0};		   // Gyro: turning the controller moves the right stick
		std::atomic<int> gyroSpeed{100};   // percent
		std::atomic<int> gyroInvert{0};	   // up is down
		std::atomic<int> mouseMotion{1};   // the mouse turns a controller without a gyro, while its right button is held
		std::atomic<int> extras[kExtras]{};
	};
	Options& Settings();
	void LoadOptions(); // once, before the window
	void SaveOptions();
	void ApplyOptions(); // what SDL is told of them (own_settings.cpp)

	// The keyboard as a controller: a key for each of a pad's buttons and stick directions
	enum class Key : uint8_t
	{
		Cross, Circle, Square, Triangle, L1, R1, L2, R2, L3, R3, Options, Create, Touchpad, Up, Down, Left, Right, LeftUp, LeftDown, LeftLeft, LeftRight,
		RightUp, RightDown, RightLeft, RightRight, Menu, Count,
	};
	int KeyFor(Key key);			   // SDL's scancode; 0: none
	int DefaultKey(Key key);
	void SetKey(Key key, int scancode); // the button that had it takes this one's, so they swap
	void ResetKeys();
	std::string KeyName(int scancode); // as the player's keyboard has it
	int KeyOf(Input input);			   // the key a prompt shows
	uint32_t KeyChanges();			   // grows with each change, for what names the keys
	void KeysRenamed();				   // the keyboard's layout changed: the same keys, other letters
}
