// SPDX-License-Identifier: GPL-3.0-or-later
// PlayTendeux for PC: Eden's controllers (pad.h), after ProsperoEden's headless/pad.cpp.
#include "pad.h"

#include "eden/ingame.h"
#include "ps5/pad.h"

#include "common/input.h"
#include "input_common/input_poller.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace pceden
{
	namespace
	{
		// Eden's numbers for its virtual gamepad's buttons (virtual_gamepad.h's, then the right Joy-Con's SL and SR:
		// hid_core/frontend/emulated_controller.cpp)
		enum : int
		{
			kA, kB, kX, kY, kLeftClick, kRightClick, kL, kR, kZL, kZR, kPlus, kMinus, kLeft, kUp, kRight, kDown, kLeftSL, kLeftSR, kHome, kCapture,
			kRightSL, kRightSR, kEdenButtons
		};
		// in Mapping's order
		constexpr int kGame[kButtons] = {kA, kB, kX, kY, kL, kR, kZL, kZR, kPlus, kMinus, kLeftClick, kRightClick};
		constexpr int kGamePlus = 8, kGameMinus = 9, kPadL2 = 6, kPadR2 = 7, kPadCreate = 11, kPadTouchpad = 12;
		constexpr uint32_t kPad[kPadButtons] = {ps5pad::kCross, ps5pad::kCircle, ps5pad::kSquare, ps5pad::kTriangle, ps5pad::kL1, ps5pad::kR1, ps5pad::kL2,
			ps5pad::kR2, ps5pad::kL3, ps5pad::kR3, ps5pad::kOptions, ps5pad::kCreate, ps5pad::kTouchPad};
		constexpr uint32_t kArrows = ps5pad::kUp | ps5pad::kRight | ps5pad::kDown | ps5pad::kLeft;

		constexpr int kHandheldPort = 8, kPorts = 10;
		constexpr int kScanPolls = 60; // who is there, four times a second
		// The touchpad's click is a button of the game's and half of the menu's shortcut: a tap presses the button as it
		// is let go, for a tenth of a second, and one this long holds it
		constexpr int kTapPolls = 25, kHoldPolls = 60;

		PadIdentifier Port(int port) { return {.guid = Common::UUID{}, .port = (std::size_t)port, .pad = 0}; }

		int Presses(const Mapping& mapping, int pad)
		{
			const auto at = std::find(mapping.begin(), mapping.end(), pad);
			return at == mapping.end() ? -1 : (int)(at - mapping.begin());
		}
	}

	bool Whole(const Mapping& mapping)
	{
		unsigned seen = 0;
		for (const int pad : mapping)
		{
			if (pad < 0 || pad >= kPadButtons || (seen & (1u << pad)))
				return false;
			seen |= 1u << pad;
		}
		return true;
	}

	Engine::Engine() : InputEngine("virtual_gamepad")
	{
		for (int port = 0; port < kPorts; port++)
			PreSetController(Port(port));
	}

	void Engine::Button(int player, int button, bool pressed)
	{
		SetButton(Port(player), button, pressed);
		if (player == 0 && s_handheld)
			SetButton(Port(kHandheldPort), button, pressed);
	}

	void Engine::Stick(int player, int stick, float x, float y)
	{
		for (const int port : {player, kHandheldPort})
		{
			if (port == kHandheldPort && (player != 0 || !s_handheld))
				break;
			SetAxis(Port(port), stick * 2, x);
			SetAxis(Port(port), stick * 2 + 1, y);
		}
	}

	void Engine::Motion(int player, u64 microseconds, const std::array<float, 3>& gyro, const std::array<float, 3>& accel)
	{
		const BasicMotion motion{.gyro_x = gyro[0], .gyro_y = gyro[1], .gyro_z = gyro[2],
			.accel_x = accel[0], .accel_y = accel[1], .accel_z = accel[2], .delta_timestamp = microseconds};
		SetMotion(Port(player), 0, motion);
		if (player == 0 && s_handheld)
			SetMotion(Port(kHandheldPort), 0, motion);
	}

	Common::Input::DriverResult Engine::SetVibration(const PadIdentifier& identifier, const Common::Input::VibrationStatus& vibration)
	{
		const std::size_t player = identifier.port == kHandheldPort ? 0 : identifier.port;
		if (player >= kPlayers)
			return Common::Input::DriverResult::InvalidParameters;
		std::lock_guard lock(m_mutex);
		(identifier.pad == 2 ? m_rumble[player].right : m_rumble[player].left) = vibration;
		m_rumble[player].changed = true;
		return Common::Input::DriverResult::Success;
	}

	bool Engine::TakeRumble(int player, uint8_t& large, uint8_t& small_)
	{
		std::lock_guard lock(m_mutex);
		Sides& sides = m_rumble[player];
		if (!sides.changed)
			return false;
		sides.changed = false;
		// the curve of Eden's own SDL driver, which lifts the middle of the range, where a hand feels it least
		const auto level = [](float amplitude, Common::Input::VibrationAmplificationType type) {
			amplitude = std::clamp(amplitude, 0.0f, 1.0f);
			const float power = type == Common::Input::VibrationAmplificationType::Linear ? 0.5f : 0.35f;
			return (uint8_t)std::lround((amplitude + std::pow(amplitude, power)) * 0.5f * 255.0f);
		};
		large = std::max(level(sides.left.low_amplitude, sides.left.type), level(sides.right.low_amplitude, sides.right.type));
		small_ = std::max(level(sides.left.high_amplitude, sides.left.type), level(sides.right.high_amplitude, sides.right.type));
		return true;
	}

	Pads::Pads(const EdenHost& host)
		: m_host(host), m_engine(std::make_shared<Engine>()), m_amiibo(std::make_shared<InputCommon::VirtualAmiibo>("virtual_amiibo")),
		  m_touch(std::make_shared<InputCommon::TouchScreen>("touch"))
	{
		const auto add = [](const char* name, const std::shared_ptr<InputCommon::InputEngine>& engine) {
			Common::Input::RegisterInputFactory(name, std::make_shared<InputCommon::InputFactory>(engine));
			Common::Input::RegisterOutputFactory(name, std::make_shared<InputCommon::OutputFactory>(engine));
		};
		add("virtual_gamepad", m_engine);
		add("virtual_amiibo", m_amiibo);
		add("touch", m_touch);
		Poll(); // who is there as the game starts
	}

	Pads::~Pads()
	{
		for (const Player& player : m_players)
			if (player.user >= 0)
				m_host.padShake(player.user, 0, 0);
		for (const char* name : {"virtual_gamepad", "virtual_amiibo", "touch"})
		{
			Common::Input::UnregisterInputFactory(name);
			Common::Input::UnregisterOutputFactory(name);
		}
	}

	void Pads::SetMapping(const Mapping& mapping)
	{
		std::lock_guard lock(m_mappingMutex);
		m_mapping = Whole(mapping) ? mapping : kDefaultMapping;
	}
	Mapping Pads::GetMapping() const
	{
		std::lock_guard lock(m_mappingMutex);
		return m_mapping;
	}

	void Pads::Rest(int player)
	{
		for (int button = 0; button < kEdenButtons; button++)
			m_engine->Button(player, button, false);
		m_engine->Stick(player, 0, 0, 0);
		m_engine->Stick(player, 1, 0, 0);
		m_engine->Motion(player, 0, {}, {0, 0, -1}); // level and still
	}

	void Pads::Poll()
	{
		if (m_scan-- == 0)
		{
			m_scan = kScanPolls;
			int32_t users[4] = {-1, -1, -1, -1};
			m_host.users(users);
			unsigned connected = 0;
			for (int player = 0; player < kPlayers; player++)
			{
				if (users[player] >= 0)
					connected |= 1u << player;
				if (m_players[player].user == users[player])
					continue;
				if (m_players[player].user >= 0)
					Rest(player);
				m_players[player] = {.user = users[player]};
			}
			if (const unsigned before = m_connected.exchange(connected); before != connected)
				m_changes |= before ^ connected;
		}
		for (int player = 0; player < kPlayers; player++)
		{
			if (m_players[player].user < 0)
				continue;
			if (uint8_t large, small_; m_engine->TakeRumble(player, large, small_))
				m_host.padShake(m_players[player].user, large, small_);
			Read(player);
		}

		float x = 0, y = 0;
		const bool touching = !ps5ingamenx::MenuOpen() && m_host.touch(&x, &y);
		if (touching && !m_touching)
			m_touch->TouchPressed(x, y, 0);
		else if (touching)
			m_touch->TouchMoved(x, y, 0);
		else if (m_touching)
			m_touch->TouchReleased(0);
		m_touching = touching;
	}

	void Pads::Read(int index)
	{
		Player& player = m_players[index];
		ps5pad::Data data{};
		const bool there = m_host.padRead(player.user, &data) == 0 && data.connected && !(data.buttons & ps5pad::kIntercepted);
		if (!there)
		{
			data = {};
			data.leftX = data.leftY = data.rightX = data.rightY = 128;
			player.pulse = 0;
			player.holds = false;
		}
		const uint32_t pressed = data.buttons;
		const bool click = pressed & ps5pad::kTouchPad, clicked = player.buttons & ps5pad::kTouchPad;
		if (click && !clicked)
			player.shortcut = false, player.down = 0, player.pulse = 0;

		// the touchpad's click + Options: the in-game menu, whose controller player 1's then is
		constexpr uint32_t kMenu = ps5pad::kTouchPad | ps5pad::kOptions;
		if ((pressed & kMenu) == kMenu)
		{
			if ((player.buttons & kMenu) != kMenu)
				m_menu = true;
			data.buttons &= ~kMenu;
			player.shortcut = true;
			player.holds = false;
		}
		if (index == 0 ? ps5ingamenx::Controller(data.buttons | (pressed & ps5pad::kTouchPad), data.leftX, data.leftY) : ps5ingamenx::MenuOpen())
		{
			const uint64_t when = data.timestampUs;
			data = {};
			data.leftX = data.leftY = data.rightX = data.rightY = 128;
			data.timestampUs = when;
			player.shortcut = true;
			player.holds = false;
			player.pulse = 0;
		}
		if (!click && clicked)
		{
			if (!player.shortcut && !player.holds)
				player.pulse = kTapPolls + 1;
			player.holds = false;
		}
		player.buttons = pressed;
		if (click && !player.shortcut && !player.holds && ++player.down >= kHoldPolls)
			player.holds = true;
		if (player.pulse > 0)
			player.pulse--;

		const Mapping mapping = GetMapping();
		const uint32_t buttons = data.buttons;
		const int byTouchpad = Presses(mapping, kPadTouchpad);
		const bool createFree = Presses(mapping, kPadCreate) < 0;
		const bool leftTrigger = data.l2 >= 128, rightTrigger = data.r2 >= 128;
		const auto held = [&](int game) {
			const int pad = mapping[game];
			if (pad == kPadTouchpad)
				return player.holds || player.pulse > 0 || (createFree && game == byTouchpad && (buttons & ps5pad::kCreate));
			return (buttons & kPad[pad]) || (pad == kPadL2 && leftTrigger) || (pad == kPadR2 && rightTrigger);
		};
		const Grip grip = m_grips[index];
		const bool upright = grip == Grip::UprightLeft || grip == Grip::UprightRight;
		const bool sideways = grip == Grip::SidewaysLeft || grip == Grip::SidewaysRight;

		// every button as it is to be, then given once: Eden sees each change at once
		bool out[kEdenButtons] = {};
		for (int game = 0; game < kButtons; game++)
			out[kGame[game]] = held(game);
		out[kUp] = buttons & ps5pad::kUp;
		out[kRight] = buttons & ps5pad::kRight;
		out[kDown] = buttons & ps5pad::kDown;
		out[kLeft] = buttons & ps5pad::kLeft;
		// a single Joy-Con's shoulders on its rail, which its games ask for as they take one
		out[kLeftSL] = out[kRightSL] = buttons & ps5pad::kL1;
		out[kLeftSR] = out[kRightSR] = buttons & ps5pad::kR1;

		const auto axis = [zone = m_deadzone.load()](uint8_t raw) {
			const float at = ((int)raw - 128) / (raw < 128 ? 128.0f : 127.0f);
			return std::abs(at) <= zone ? 0.0f : std::copysign((std::abs(at) - zone) / (1.0f - zone), at);
		};
		float leftX = axis(data.leftX), leftY = -axis(data.leftY), rightX = axis(data.rightX), rightY = -axis(data.rightY);
		const bool useRight = rightX * rightX + rightY * rightY > leftX * leftX + leftY * leftY;
		if (upright)
		{
			// a Joy-Con has one stick, four buttons, two shoulders, + or -, and the stick's click: the shapes are the four,
			// the arrows and either stick its stick, and what comes in pairs presses the one it has
			const bool left = grip == Grip::UprightLeft;
			if (left)
				out[kUp] = held(2), out[kRight] = held(0), out[kDown] = held(1), out[kLeft] = held(3);
			out[left ? kL : kR] = held(4) || held(5);
			out[left ? kZL : kZR] = held(6) || held(7);
			out[left ? kMinus : kPlus] = held(kGamePlus) || held(kGameMinus);
			out[left ? kLeftClick : kRightClick] = held(10) || held(11);
			float x = useRight ? rightX : leftX, y = useRight ? rightY : leftY;
			if (buttons & kArrows)
			{
				x = (float)!!(buttons & ps5pad::kRight) - (float)!!(buttons & ps5pad::kLeft);
				y = (float)!!(buttons & ps5pad::kUp) - (float)!!(buttons & ps5pad::kDown);
				if (x != 0 && y != 0)
					x *= std::numbers::sqrt2_v<float> / 2, y *= std::numbers::sqrt2_v<float> / 2;
			}
			leftX = rightX = x, leftY = rightY = y;
		}
		else if (sideways)
		{
			// on its side, the game reads the stick and the four buttons by where they are then: a controller held as usual
			// is turned a quarter for it
			const bool left = grip == Grip::SidewaysLeft;
			const bool top = buttons & (ps5pad::kUp | ps5pad::kTriangle), east = buttons & (ps5pad::kRight | ps5pad::kCircle);
			const bool bottom = buttons & (ps5pad::kDown | ps5pad::kCross), west = buttons & (ps5pad::kLeft | ps5pad::kSquare);
			out[left ? kRight : kY] = top;
			out[left ? kDown : kX] = east;
			out[left ? kLeft : kA] = bottom;
			out[left ? kUp : kB] = west;
			const float x = useRight ? rightX : leftX, y = useRight ? rightY : leftY;
			leftX = rightX = left ? y : -y;
			leftY = rightY = left ? -x : x;
		}
		for (int button = 0; button < kEdenButtons; button++)
			if (button != kHome && button != kCapture)
				m_engine->Button(index, button, out[button]);
		m_engine->Stick(index, 0, leftX, leftY);
		m_engine->Stick(index, 1, rightX, rightY);

		// Motion, as Eden's SDL driver has a DualSense's: X to the right, Y away from the player, Z up
		if (!there)
		{
			if (player.motion)
				m_engine->Motion(index, 0, {}, {0, 0, -1});
			player.motion = 0;
		}
		else if (data.timestampUs > player.motion)
		{
			const uint64_t passed = player.motion ? data.timestampUs - player.motion : 0;
			player.motion = data.timestampUs;
			if (passed > 0 && passed < 1'000'000 && (data.acceleration[0] || data.acceleration[1] || data.acceleration[2]))
			{
				constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;
				float gyroX = data.angularVelocity[0] / kTurn, gyroY = -data.angularVelocity[2] / kTurn;
				float accelX = -data.acceleration[0], accelY = data.acceleration[2];
				if (grip == Grip::SidewaysLeft)
				{
					gyroX = std::exchange(gyroY, -gyroX);
					accelX = std::exchange(accelY, -accelX);
				}
				else if (grip == Grip::SidewaysRight)
				{
					gyroY = std::exchange(gyroX, -gyroY);
					accelY = std::exchange(accelX, -accelY);
				}
				m_engine->Motion(index, passed, {gyroX, gyroY, data.angularVelocity[1] / kTurn}, {accelX, accelY, -data.acceleration[1]});
			}
		}
	}
}
