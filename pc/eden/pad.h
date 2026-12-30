// SPDX-License-Identifier: GPL-3.0-or-later
// PlayTendeux for PC: the app's controllers as Eden's "virtual_gamepad", the engine it has every player's buttons,
// sticks and motion from, with their vibration back (after ProsperoEden's headless/pad.cpp and devices.h, whose
// players, buttons and single Joy-Cons these are). The mouse is the finger on the Switch's touch screen.
#pragma once

#include "host.h"

#include "input_common/drivers/touch_screen.h"
#include "input_common/drivers/virtual_amiibo.h"
#include "input_common/input_engine.h"

#include <array>
#include <atomic>
#include <memory>
#include <mutex>

namespace pceden
{
	constexpr int kPlayers = 4, kButtons = 12, kPadButtons = 13;
	// Each of the Switch's buttons (A, B, X, Y, L, R, ZL, ZR, +, -, the sticks' clicks), the controller's that presses it
	// (Cross, Circle, Square, Triangle, L1, R1, L2, R2, L3, R3, Options, Create, the touchpad's click)
	using Mapping = std::array<int, kButtons>;
	constexpr Mapping kDefaultMapping = {1, 0, 3, 2, 4, 5, 6, 7, 10, 12, 8, 9};
	bool Whole(const Mapping& mapping); // each a button, none twice

	// The handheld is a controller of its own to Eden, played on player 1's while it is the one in use
	inline std::atomic<bool> s_handheld{false};

	class Engine final : public InputCommon::InputEngine
	{
	public:
		Engine();
		void Button(int player, int button, bool pressed);
		void Stick(int player, int stick, float x, float y);
		// turns a second, and g
		void Motion(int player, u64 microseconds, const std::array<float, 3>& gyro, const std::array<float, 3>& accel);
		Common::Input::DriverResult SetVibration(const PadIdentifier& identifier, const Common::Input::VibrationStatus& vibration) override;
		bool IsVibrationEnabled(const PadIdentifier&) override { return true; }
		bool TakeRumble(int player, uint8_t& large, uint8_t& small_);

	private:
		struct Sides
		{
			Common::Input::VibrationStatus left{}, right{};
			bool changed = false;
		};
		std::mutex m_mutex;
		std::array<Sides, kPlayers> m_rumble{};
	};

	// How a player holds a single Joy-Con: not one (a whole controller), upright, or on its side as the game asks
	enum class Grip
	{
		Whole,
		UprightLeft,
		UprightRight,
		SidewaysLeft,
		SidewaysRight,
	};

	class Pads
	{
	public:
		explicit Pads(const EdenHost& host);
		~Pads();
		// Every few milliseconds, on one thread: the controllers read, their vibration given. Touch: the mouse too
		void Poll();
		unsigned Connected() const { return m_connected; }		// a bit a player
		unsigned TakeChanges() { return m_changes.exchange(0); } // those who came or went
		bool TakeMenuToggle() { return m_menu.exchange(false); }
		void SetMapping(const Mapping& mapping);
		Mapping GetMapping() const;
		void SetDeadzone(float deadzone) { m_deadzone = deadzone; }
		float Deadzone() const { return m_deadzone; }
		void SetGrip(int player, Grip grip) { m_grips[player] = grip; }
		InputCommon::VirtualAmiibo& Amiibo() { return *m_amiibo; }

	private:
		struct Player
		{
			int32_t user = -1;
			uint32_t buttons = 0;	  // as they were
			bool shortcut = false;	  // the touchpad's click is one's, not the game's button
			bool holds = false;		  // it has been down long enough to be a press held
			int down = 0, pulse = 0;  // polls it has been, and polls left of a tap's press
			uint64_t motion = 0;
		};
		void Read(int player);
		void Rest(int player);

		const EdenHost& m_host;
		std::shared_ptr<Engine> m_engine;
		std::shared_ptr<InputCommon::VirtualAmiibo> m_amiibo;
		std::shared_ptr<InputCommon::TouchScreen> m_touch;
		bool m_touching = false;
		int m_scan = 0;
		std::array<Player, kPlayers> m_players{};
		std::array<std::atomic<Grip>, kPlayers> m_grips{};
		std::atomic<unsigned> m_connected{0}, m_changes{0};
		std::atomic<bool> m_menu{false};
		std::atomic<float> m_deadzone{0.08f};
		mutable std::mutex m_mappingMutex;
		Mapping m_mapping = kDefaultMapping;
	};
}
