// SPDX-License-Identifier: GPL-3.0-or-later
// PlayTendeux for PC: see applets.h.
#include "applets.h"

#include "common/logging.h"
#include "common/settings.h"
#include "core/core.h"
#include "core/frontend/applets/controller.h"
#include "core/frontend/applets/error.h"
#include "core/hle/service/hid/hid_server.h"
#include "core/hle/service/sm/sm.h"
#include "hid_core/frontend/emulated_controller.h"
#include "hid_core/hid_core.h"
#include "hid_core/resource_manager.h"
#include "hid_core/resources/applet_resource.h"
#include "hid_core/resources/npad/npad.h"

#include <algorithm>
#include <bit>
#include <iterator>
#include <optional>

namespace pceden
{
	namespace
	{
		using Core::HID::NpadStyleIndex;
		using ::Settings::ControllerType;

		constexpr NpadStyleIndex kStyles[] = {NpadStyleIndex::Fullkey, NpadStyleIndex::Handheld, NpadStyleIndex::JoyconDual, NpadStyleIndex::JoyconLeft,
			NpadStyleIndex::JoyconRight};
		constexpr ControllerType kTypes[] = {ControllerType::ProController, ControllerType::Handheld, ControllerType::DualJoyconDetached,
			ControllerType::LeftJoycon, ControllerType::RightJoycon};
		constexpr int kHandheld = 1, kLeft = 3, kRight = 4, kHandheldPlayer = 8;

		// A single Joy-Con chosen is a pair shared by two: players 1 and 3 have the one chosen, 2 and 4 the other
		int TypeOf(int chosen, int player)
		{
			if (player % 2 == 0 || (chosen != kLeft && chosen != kRight))
				return chosen;
			return chosen == kLeft ? kRight : kLeft;
		}
		NpadStyleIndex StyleOf(int chosen, int player)
		{
			const int type = TypeOf(chosen, player);
			return type < 0 || type == kHandheld ? NpadStyleIndex::Fullkey : kStyles[type];
		}

		bool Takes(const Core::Frontend::ControllerParameters& game, NpadStyleIndex style)
		{
			switch (style)
			{
			case NpadStyleIndex::Fullkey: return game.allow_pro_controller;
			case NpadStyleIndex::Handheld: return game.allow_handheld;
			case NpadStyleIndex::JoyconDual: return game.allow_dual_joycons;
			case NpadStyleIndex::JoyconLeft: return game.allow_left_joycon;
			case NpadStyleIndex::JoyconRight: return game.allow_right_joycon;
			default: return false;
			}
		}

		// What a player gets of what a game takes: the type chosen, else a Pro Controller, a pair, single ones, and the
		// handheld for player 1 alone. One that names none of these gets a Pro Controller: with no answer it would wait
		std::optional<NpadStyleIndex> Given(const Core::Frontend::ControllerParameters& game, int player)
		{
			const int chosen = s_controller;
			for (const int type : {TypeOf(chosen, player), chosen})
				if (type >= 0 && Takes(game, kStyles[type]))
					return type != kHandheld || player == 0 ? std::optional(kStyles[type]) : std::nullopt;
			if (game.allow_pro_controller)
				return NpadStyleIndex::Fullkey;
			if (game.allow_dual_joycons)
				return NpadStyleIndex::JoyconDual;
			if (game.allow_left_joycon && (player % 2 == 0 || !game.allow_right_joycon))
				return NpadStyleIndex::JoyconLeft;
			if (game.allow_right_joycon)
				return NpadStyleIndex::JoyconRight;
			if (game.allow_handheld)
				return player == 0 ? std::optional(NpadStyleIndex::Handheld) : std::nullopt;
			return NpadStyleIndex::Fullkey;
		}

		// A game's "connect controllers" screen: a player for each controller there is, as many as the game takes
		class ControllerScreen final : public Core::Frontend::ControllerApplet
		{
		public:
			ControllerScreen(Core::HID::HIDCore& hid, const Pads& pads) : m_hid(hid), m_pads(pads) {}
			void Close() const override {}
			void ReconfigureControllers(ReconfigureCallback callback, const Core::Frontend::ControllerParameters& game) const override
			{
				const int least = game.enable_single_mode ? 1 : std::max<int>(game.min_players, 1);
				const int most = game.enable_single_mode ? 1 : std::max<int>(game.max_players, least);
				const int players = std::clamp(std::popcount(m_pads.Connected() | 1u), least, most);
				auto* const handheld = m_hid.GetEmulatedController(Core::HID::NpadIdType::Handheld);
				handheld->Disconnect();
				bool inHand = false;
				for (int player = 0; player < 8; player++)
				{
					auto* controller = m_hid.GetEmulatedControllerByIndex(player);
					controller->Disconnect();
					const auto style = player < players ? Given(game, player) : std::nullopt;
					if (!style)
						continue;
					if (*style == NpadStyleIndex::Handheld)
					{
						controller = handheld;
						inHand = true;
					}
					controller->SetNpadStyleIndex(*style);
					controller->Connect(true);
				}
				s_handheld = inHand;
				LOG_INFO(Frontend, "the game asks for {} to {} players (pro {}, pair {}, left {}, right {}, handheld {}): {} given", game.min_players,
					game.max_players, game.allow_pro_controller, game.allow_dual_joycons, game.allow_left_joycon, game.allow_right_joycon,
					game.allow_handheld, players);
				callback(true);
			}

		private:
			Core::HID::HIDCore& m_hid;
			const Pads& m_pads;
		};

		// A game's error: in the log, and closed for the player. Eden's own never answers, and its game waits on it
#ifdef PLAYTENDEUX_LICHII
		using Error = Core::Frontend::ErrorCode;
#else
		using Error = Result;
#endif
		class ErrorScreen final : public Core::Frontend::ErrorApplet
		{
		public:
			void Close() const override {}
			void ShowError(Error error, FinishedCallback finished) const override { Note(error, {}, finished); }
			void ShowErrorWithTimestamp(Error error, std::chrono::seconds, FinishedCallback finished) const override { Note(error, {}, finished); }
			void ShowCustomErrorText(Error error, std::string text, std::string details, FinishedCallback finished) const override
			{
				Note(error, text.empty() ? details : text, finished);
			}

		private:
			static void Note(Error error, const std::string& text, const FinishedCallback& finished)
			{
#ifdef PLAYTENDEUX_LICHII
				const u32 category = error.category, number = error.number;
#else
				const u32 category = 2000 + (u32)error.GetModule(), number = (u32)error.GetDescription();
#endif
				LOG_WARNING(Frontend, "the game showed error {}-{:04} {}", category, number, text);
				finished();
			}
		};
	}

	void StartControllers(const Pads& pads)
	{
		const int chosen = s_controller;
		const bool handheld = chosen == kHandheld;
		s_handheld = handheld;
		auto& players = ::Settings::values.players.GetValue();
		for (int player = 0; player < kPlayers; player++)
		{
			const int type = TypeOf(chosen, player);
			players[player].connected = !handheld && (player == 0 || (pads.Connected() & (1u << player)));
			players[player].controller_type = type < 0 || handheld ? ControllerType::ProController : kTypes[type];
			players[player].vibration_enabled = true;
			players[player].vibration_strength = 100;
		}
		players[kHandheldPlayer].connected = handheld;
		players[kHandheldPlayer].controller_type = ControllerType::Handheld;
		players[kHandheldPlayer].vibration_enabled = true;
		players[kHandheldPlayer].vibration_strength = 100;
	}

	void ChangeControllers(Core::System& system, const Pads& pads)
	{
		// as Eden's own settings do it while a game runs: gone, another, and back
		StartControllers(pads);
		const auto& players = ::Settings::values.players.GetValue();
		for (int player = 0; player < kPlayers; player++)
		{
			auto* const controller = system.HIDCore().GetEmulatedControllerByIndex(player);
			controller->Disconnect();
			if (!players[player].connected)
				continue;
			controller->SetNpadStyleIndex(StyleOf(s_controller, player));
			controller->Connect(true);
		}
		auto* const handheld = system.HIDCore().GetEmulatedController(Core::HID::NpadIdType::Handheld);
		handheld->Disconnect();
		if (s_handheld)
		{
			handheld->SetNpadStyleIndex(NpadStyleIndex::Handheld);
			handheld->Connect(true);
		}
	}

	void FollowControllers(Core::System& system, Pads& pads)
	{
		if (const unsigned changed = pads.TakeChanges())
			for (int player = 1; player < kPlayers; player++)
			{
				if (!(changed & (1u << player)))
					continue;
				const bool there = pads.Connected() & (1u << player);
				::Settings::values.players.GetValue()[player].connected = there;
				auto* const controller = system.HIDCore().GetEmulatedControllerByIndex(player);
				if (!there)
					controller->Disconnect();
				else if (s_controller != kHandheld) // the handheld is one player's
				{
					controller->SetNpadStyleIndex(StyleOf(s_controller, player));
					controller->Connect();
				}
			}

		bool sideways = false;
		if (const auto hid = system.ServiceManager().GetService<Service::HID::IHidServer>("hid"))
		{
			const auto resources = hid->GetResourceManager();
			const auto npad = resources ? resources->GetNpad() : nullptr;
			const auto applets = resources ? resources->GetAppletResource() : nullptr;
			auto hold = Service::HID::NpadJoyHoldType::Vertical;
			sideways = npad && applets && npad->GetNpadJoyHoldType(applets->GetActiveAruid(), hold).IsSuccess() &&
				hold == Service::HID::NpadJoyHoldType::Horizontal;
		}
		for (int player = 0; player < kPlayers; player++)
		{
			const auto style = system.HIDCore().GetEmulatedControllerByIndex(player)->GetNpadStyleIndex();
			pads.SetGrip(player, style == NpadStyleIndex::JoyconLeft ? (sideways ? Grip::SidewaysLeft : Grip::UprightLeft) :
					style == NpadStyleIndex::JoyconRight			 ? (sideways ? Grip::SidewaysRight : Grip::UprightRight) :
																	   Grip::Whole);
		}
	}

	Service::AM::Frontend::FrontendAppletSet Applets(Core::System& system, const Pads& pads)
	{
		Service::AM::Frontend::FrontendAppletSet applets;
		applets.controller = std::make_unique<ControllerScreen>(system.HIDCore(), pads);
		applets.error = std::make_unique<ErrorScreen>();
		return applets;
	}
}
