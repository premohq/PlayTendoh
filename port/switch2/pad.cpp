// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux on the Switch 2: the controllers. port/ps5/pad.cpp (the players, the shortcuts, turbo, the
// touchpad as a button) is the console's own; the calls it makes of the PS5 (scePad*, sceUserService*)
// are answered here with libounce's pads, as port/desktop/pad.cpp answers them with SDL: the Joy-Con on
// the console or in a grip, a pair of Joy-Con apart, a Pro Controller. Player 1 is the first controller
// or the Joy-Con on the console, players 2 to 4 the second to fourth controllers.
//
// The face buttons are named by their place, as a Nintendo pad's are on a computer: Cross is the bottom
// one (B), Circle the right one (A), Square the left one (Y), Triangle the top one (X), and the hints name
// them as the controller does (ps5pad::LabelOf). Minus is Create and Plus Options; the two together are
// the touchpad clicked with Options, the in-game menu, as Back and Start together are on a computer's pad.
#include "../ps5/pad.h"

#include <switch.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>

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
	constexpr int kPlayers = 4;
	constexpr int32_t kFirstUser = 1; // player 1's "user"; player n's is n
	constexpr uint16_t kTouchWidth = 1920, kTouchHeight = 1070; // the DualSense's touchpad, as scePad reports it

	std::mutex s_mutex;
	PadState s_pads[kPlayers];
	bool s_ready = false;

	void Ready()
	{
		if (s_ready)
			return;
		padConfigureInput(kPlayers, HidNpadStyleSet_NpadStandard);
		padInitializeDefault(&s_pads[0]); // the first controller, or the Joy-Con on the console
		padInitialize(&s_pads[1], HidNpadIdType_No2);
		padInitialize(&s_pads[2], HidNpadIdType_No3);
		padInitialize(&s_pads[3], HidNpadIdType_No4);
		s_ready = true;
	}

	int PlayerOf(int32_t handle) { return handle - kFirstUser; }

	bool Connected(int player)
	{
		if (player < 0 || player >= kPlayers)
			return false;
		padUpdate(&s_pads[player]);
		return padIsConnected(&s_pads[player]);
	}

	// a stick's axis (-32767 to 32767, up positive) as the DualSense's byte (0 left and up, 255 right and down)
	uint8_t Axis(s32 value, bool up)
	{
		return (uint8_t)std::clamp(((up ? -value : value) + 32768) >> 8, 0, 255);
	}

	void FromPad(const PadState& pad, ps5pad::Data& out)
	{
		using namespace ps5pad;
		struct Pair
		{
			u64 nx;
			uint32_t ps5;
		};
		// by place: B, at the bottom, is Cross; A, on the right, Circle
		static constexpr Pair kButtons[] = {{HidNpadButton_B, kCross}, {HidNpadButton_A, kCircle}, {HidNpadButton_Y, kSquare},
			{HidNpadButton_X, kTriangle}, {HidNpadButton_L, kL1}, {HidNpadButton_R, kR1}, {HidNpadButton_ZL, kL2},
			{HidNpadButton_ZR, kR2}, {HidNpadButton_StickL, kL3}, {HidNpadButton_StickR, kR3}, {HidNpadButton_Plus, kOptions},
			{HidNpadButton_Minus, kCreate}, {HidNpadButton_Up, kUp}, {HidNpadButton_Down, kDown}, {HidNpadButton_Left, kLeft},
			{HidNpadButton_Right, kRight}};
		const u64 held = padGetButtons(&pad);
		for (const Pair& pair : kButtons)
			if (held & pair.nx)
				out.buttons |= pair.ps5;
		// the in-game menu: Minus and Plus together, as the DualSense's touchpad and Options
		if ((out.buttons & (kCreate | kOptions)) == (kCreate | kOptions))
			out.buttons = (out.buttons & ~kCreate) | kTouchPad | kOptions;
		const HidAnalogStickState left = padGetStickPos(&pad, 0), right = padGetStickPos(&pad, 1);
		out.leftX = Axis(left.x, false);
		out.leftY = Axis(left.y, true);
		out.rightX = Axis(right.x, false);
		out.rightY = Axis(right.y, true);
		// ZL and ZR are buttons, not triggers: all the way when pressed
		out.l2 = held & HidNpadButton_ZL ? 255 : 0;
		out.r2 = held & HidNpadButton_ZR ? 255 : 0;
		// motion: not read yet
		out.orientation[3] = 1.0f;
		out.timestampUs = armTicksToNs(armGetSystemTick()) / 1000;
	}

	// The account's nickname for player 1 (the console's user who started the game kaiHEN's menu runs in)
	std::string Nickname()
	{
		std::string name;
		if (R_FAILED(accountInitialize(AccountServiceType_Application)))
			return name;
		AccountUid uid{};
		AccountProfile profile;
		AccountProfileBase base{};
		if ((R_SUCCEEDED(accountGetPreselectedUser(&uid)) || R_SUCCEEDED(accountGetLastOpenedUser(&uid))) && accountUidIsValid(&uid) &&
			R_SUCCEEDED(accountGetProfile(&profile, uid)))
		{
			if (R_SUCCEEDED(accountProfileGet(&profile, nullptr, &base)))
				name.assign(base.nickname, strnlen(base.nickname, sizeof(base.nickname)));
			accountProfileClose(&profile);
		}
		accountExit();
		return name;
	}

	// rumble: each controller's two motors (a Joy-Con pair's, or the Pro Controller's), the DualSense's large
	// motor as their low band and its small one as their high
	struct Rumble
	{
		HidVibrationDeviceHandle handles[2];
		s32 count = 0;
		u32 style = 0;
	};
	Rumble s_rumble[kPlayers];

	bool RumbleReady(int player)
	{
		const PadState& pad = s_pads[player];
		const u32 styles = padGetStyleSet(&pad);
		Rumble& rumble = s_rumble[player];
		if (rumble.count && rumble.style == styles)
			return true;
		rumble = {};
		rumble.style = styles;
		const bool handheld = player == 0 && padIsHandheld(&pad);
		const HidNpadIdType id = handheld ? HidNpadIdType_Handheld : (HidNpadIdType)(HidNpadIdType_No1 + player);
		const HidNpadStyleTag style = handheld ? HidNpadStyleTag_NpadHandheld : styles & HidNpadStyleTag_NpadFullKey ? HidNpadStyleTag_NpadFullKey :
			styles & HidNpadStyleTag_NpadJoyDual ? HidNpadStyleTag_NpadJoyDual : styles & HidNpadStyleTag_NpadJoyLeft ? HidNpadStyleTag_NpadJoyLeft :
			HidNpadStyleTag_NpadJoyRight;
		const s32 count = style == HidNpadStyleTag_NpadJoyLeft || style == HidNpadStyleTag_NpadJoyRight ? 1 : 2;
		if (R_FAILED(hidInitializeVibrationDevices(rumble.handles, count, id, style)))
			return false;
		rumble.count = count;
		return true;
	}
}

namespace ps5pad
{
	Labels ButtonLabels() { return Labels::Nintendo; }

	const char* LabelOf(uint32_t button)
	{
		return button == kCross ? "B" : button == kCircle ? "A" : button == kSquare ? "Y" : button == kTriangle ? "X" : button == kOptions ? "+" : "";
	}
}

extern "C"
{
	int32_t sceUserServiceInitialize(void*) { return 0; }

	// player 1 always (the Joy-Con on the console, or the first controller), and each controller after it
	int32_t sceUserServiceGetLoginUserIdList(LoginUserIdList* list)
	{
		std::lock_guard lock(s_mutex);
		Ready();
		std::fill(std::begin(list->userId), std::end(list->userId), -1);
		list->userId[0] = kFirstUser;
		for (int player = 1; player < kPlayers; player++)
			if (Connected(player))
				list->userId[player] = kFirstUser + player;
		return 0;
	}

	int32_t sceUserServiceGetForegroundUser(int32_t* user)
	{
		*user = kFirstUser;
		return 0;
	}

	int32_t sceUserServiceGetInitialUser(int32_t* user) { return sceUserServiceGetForegroundUser(user); }

	int32_t sceUserServiceGetUserName(int32_t user, char* name, size_t size)
	{
		if (!name || size == 0)
			return -1;
		static const std::string s_nickname = Nickname();
		const std::string who = user == kFirstUser && !s_nickname.empty() ? s_nickname : "Player " + std::to_string(PlayerOf(user) + 1);
		std::snprintf(name, size, "%s", who.c_str());
		return 0;
	}

	int32_t scePadInit()
	{
		std::lock_guard lock(s_mutex);
		Ready();
		return 0;
	}
	int32_t scePadOpen(int32_t user, int32_t, int32_t, const void*) { return user; }
	int32_t scePadGetHandle(int32_t user, int32_t, int32_t) { return user; }
	int32_t scePadClose(int32_t) { return 0; }

	int32_t scePadReadState(int32_t handle, ps5pad::Data* data)
	{
		*data = {};
		std::lock_guard lock(s_mutex);
		Ready();
		const int player = PlayerOf(handle);
		// player 1 reads as connected with nothing held while no controller is: the launcher stays up
		if (!Connected(player) && player != 0)
			return -1;
		FromPad(s_pads[player], *data);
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
		std::lock_guard lock(s_mutex);
		const int player = PlayerOf(handle);
		if (!s_ready || player < 0 || player >= kPlayers || !RumbleReady(player))
			return 0;
		HidVibrationValue values[2];
		for (HidVibrationValue& value : values)
		{
			value.amp_low = vibration->largeMotor / 255.0f;
			value.freq_low = 160.0f;
			value.amp_high = vibration->smallMotor / 255.0f;
			value.freq_high = 320.0f;
		}
		hidSendVibrationValues(s_rumble[player].handles, values, s_rumble[player].count);
		return 0;
	}

	// no light bar on the console's controllers
	int32_t scePadSetLightBar(int32_t, const PadColor*) { return 0; }
	int32_t scePadSetMotionSensorState(int32_t, bool) { return 0; }
	int32_t scePadSetVibrationMode(int32_t, int32_t) { return 0; }
}
