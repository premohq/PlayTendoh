// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Written by tools/render-tokens.py from port/ui/tokens.json: the UI's colours, sizes, type and
// motion. Colours are RGBA, R in the lowest byte; the launcher's theme
// (ui/theme.h) sets the colours it draws with, which start as tokens.json's.

#pragma once

#include "text.h"

#include <cstdint>

namespace ui::tokens
{
	inline constexpr uint32_t kInk0Default = 0xff0d0705; // #05070d
	inline constexpr uint32_t kInk1Default = 0xff1b0f0a; // #0a0f1b
	inline constexpr uint32_t kInk2Default = 0xff271811; // #111827
	inline constexpr uint32_t kGlassDefault = 0x0effffff; // #ffffff0e
	inline constexpr uint32_t kGlass2Default = 0x16ffffff; // #ffffff16
	inline constexpr uint32_t kGlassEdgeDefault = 0x1affffff; // #ffffff1a
	inline constexpr uint32_t kLineDefault = 0x17ffffff; // #ffffff17
	inline constexpr uint32_t kScrimDefault = 0x9e0a0503; // #03050a9e
	inline constexpr uint32_t kTextDefault = 0xfffbf7f5; // #f5f7fb
	inline constexpr uint32_t kText2Default = 0xb3fbf7f5; // #f5f7fbb3
	inline constexpr uint32_t kText3Default = 0x75fbf7f5; // #f5f7fb75
	inline constexpr uint32_t kWiiuDefault = 0xffffa95a; // #5aa9ff
	inline constexpr uint32_t kWiiuStrongDefault = 0xffe87f2f; // #2f7fe8
	inline constexpr uint32_t kWiiuInkDefault = 0xff331a07; // #071a33
	inline constexpr uint32_t kN3dsDefault = 0xff3fb6f4; // #f4b63f
	inline constexpr uint32_t kN3dsStrongDefault = 0xff1b96d9; // #d9961b
	inline constexpr uint32_t kN3dsInkDefault = 0xff021a2a; // #2a1a02
	inline constexpr uint32_t kNdsDefault = 0xff57d97e; // #7ed957
	inline constexpr uint32_t kNdsStrongDefault = 0xff38af4c; // #4caf38
	inline constexpr uint32_t kNdsInkDefault = 0xff06260c; // #0c2606
	inline constexpr uint32_t kNxDefault = 0xff4f43f2; // #f2434f
	inline constexpr uint32_t kNxStrongDefault = 0xff2c1fc8; // #c81f2c
	inline constexpr uint32_t kNxInkDefault = 0xff07052a; // #2a0507
	inline constexpr uint32_t kGoodDefault = 0xffa3d63d; // #3dd6a3
	inline constexpr uint32_t kWarnDefault = 0xff47b5ff; // #ffb547
	inline constexpr uint32_t kBadDefault = 0xff7272ff; // #ff7272
	inline constexpr uint32_t kFocusDefault = 0xffffffff; // #ffffff
	inline constexpr uint32_t kFestiveRedDefault = 0xff4c40e5; // #e5404c
	inline constexpr uint32_t kFestiveGoldDefault = 0xff4dc9ff; // #ffc94d
	inline constexpr uint32_t kFestiveGreenDefault = 0xff66a82f; // #2fa866
	inline constexpr uint32_t kFestiveBlueDefault = 0xffff9f4d; // #4d9fff
	inline constexpr uint32_t kFestiveWireDefault = 0xff384a2b; // #2b4a38
	inline constexpr uint32_t kSnowDefault = 0xffffffff; // #ffffff
	inline constexpr uint32_t kSnowShadeDefault = 0xffd0af8f; // #8fafd0
	inline constexpr uint32_t kMenuGroundDefault = 0xffd4dbd2; // #d2dbd4
	inline constexpr uint32_t kMenuGroundFarDefault = 0xfff9fcf6; // #f6fcf9
	inline constexpr uint32_t kMenuGlassDefault = 0xffffffff; // #ffffff
	inline constexpr uint32_t kMenuGlassLowDefault = 0xffddddd3; // #d3dddd
	inline constexpr uint32_t kMenuRimDefault = 0x96bab8a9; // #a9b8ba96
	inline constexpr uint32_t kMenuLineDefault = 0xe6ffffff; // #ffffffe6
	inline constexpr uint32_t kMenuShadeDefault = 0x4658503c; // #3c505846
	inline constexpr uint32_t kMenuBubbleDefault = 0xf6ffffff; // #fffffff6
	inline constexpr uint32_t kMenuTextDefault = 0xff524f4a; // #4a4f52
	inline constexpr uint32_t kMenuText2Default = 0xff7b776e; // #6e777b
	inline constexpr uint32_t kMenuMarkDefault = 0xffb2b0a8; // #a8b0b2
	inline constexpr uint32_t kMenuDriftDefault = 0x5fffffff; // #ffffff5f
	inline constexpr uint32_t kMenuCardDefault = 0xfffbf3dd; // #ddf3fb
	inline constexpr uint32_t kMenuCardLowDefault = 0xfff3e3b9; // #b9e3f3
	inline constexpr uint32_t kMenuCardTextDefault = 0xff6e5623; // #23566e
	inline constexpr uint32_t kMenuNightGroundDefault = 0xff1b1914; // #14191b
	inline constexpr uint32_t kMenuNightGroundFarDefault = 0xff302d26; // #262d30
	inline constexpr uint32_t kMenuNightGlassDefault = 0xff575146; // #465157
	inline constexpr uint32_t kMenuNightGlassLowDefault = 0xff36332b; // #2b3336
	inline constexpr uint32_t kMenuNightRimDefault = 0xbe0e0d0a; // #0a0d0ebe
	inline constexpr uint32_t kMenuNightLineDefault = 0x2cffffff; // #ffffff2c
	inline constexpr uint32_t kMenuNightShadeDefault = 0x78000000; // #00000078
	inline constexpr uint32_t kMenuNightBubbleDefault = 0xf84a463b; // #3b464af8
	inline constexpr uint32_t kMenuNightTextDefault = 0xfff2f2ed; // #edf2f2
	inline constexpr uint32_t kMenuNightText2Default = 0xffb5b2a6; // #a6b2b5
	inline constexpr uint32_t kMenuNightMarkDefault = 0xff6d685c; // #5c686d
	inline constexpr uint32_t kMenuNightDriftDefault = 0x0dffffff; // #ffffff0d
	inline constexpr uint32_t kMenuNightCardDefault = 0xff4f4a3e; // #3e4a4f
	inline constexpr uint32_t kMenuNightCardLowDefault = 0xff37342b; // #2b3437
	inline constexpr uint32_t kMenuNightCardTextDefault = 0xffecece4; // #e4ecec
	inline constexpr uint32_t kMenuSelectDefault = 0xffe0c41f; // #1fc4e0
	inline constexpr uint32_t kMenuFrameDefault = 0xffccb427; // #27b4cc
	inline constexpr uint32_t kMenuFrameLowDefault = 0xffdbc63f; // #3fc6db
	inline constexpr uint32_t kMenuFrameDeepDefault = 0xffac931a; // #1a93ac
	inline constexpr uint32_t kMenuLettersDefault = 0xff725f16; // #165f72

	inline uint32_t kInk0 = kInk0Default;
	inline uint32_t kInk1 = kInk1Default;
	inline uint32_t kInk2 = kInk2Default;
	inline uint32_t kGlass = kGlassDefault;
	inline uint32_t kGlass2 = kGlass2Default;
	inline uint32_t kGlassEdge = kGlassEdgeDefault;
	inline uint32_t kLine = kLineDefault;
	inline uint32_t kScrim = kScrimDefault;
	inline uint32_t kText = kTextDefault;
	inline uint32_t kText2 = kText2Default;
	inline uint32_t kText3 = kText3Default;
	inline uint32_t kWiiu = kWiiuDefault;
	inline uint32_t kWiiuStrong = kWiiuStrongDefault;
	inline uint32_t kWiiuInk = kWiiuInkDefault;
	inline uint32_t kN3ds = kN3dsDefault;
	inline uint32_t kN3dsStrong = kN3dsStrongDefault;
	inline uint32_t kN3dsInk = kN3dsInkDefault;
	inline uint32_t kNds = kNdsDefault;
	inline uint32_t kNdsStrong = kNdsStrongDefault;
	inline uint32_t kNdsInk = kNdsInkDefault;
	inline uint32_t kNx = kNxDefault;
	inline uint32_t kNxStrong = kNxStrongDefault;
	inline uint32_t kNxInk = kNxInkDefault;
	inline uint32_t kGood = kGoodDefault;
	inline uint32_t kWarn = kWarnDefault;
	inline uint32_t kBad = kBadDefault;
	inline uint32_t kFocus = kFocusDefault;
	inline uint32_t kFestiveRed = kFestiveRedDefault;
	inline uint32_t kFestiveGold = kFestiveGoldDefault;
	inline uint32_t kFestiveGreen = kFestiveGreenDefault;
	inline uint32_t kFestiveBlue = kFestiveBlueDefault;
	inline uint32_t kFestiveWire = kFestiveWireDefault;
	inline uint32_t kSnow = kSnowDefault;
	inline uint32_t kSnowShade = kSnowShadeDefault;
	inline uint32_t kMenuGround = kMenuGroundDefault;
	inline uint32_t kMenuGroundFar = kMenuGroundFarDefault;
	inline uint32_t kMenuGlass = kMenuGlassDefault;
	inline uint32_t kMenuGlassLow = kMenuGlassLowDefault;
	inline uint32_t kMenuRim = kMenuRimDefault;
	inline uint32_t kMenuLine = kMenuLineDefault;
	inline uint32_t kMenuShade = kMenuShadeDefault;
	inline uint32_t kMenuBubble = kMenuBubbleDefault;
	inline uint32_t kMenuText = kMenuTextDefault;
	inline uint32_t kMenuText2 = kMenuText2Default;
	inline uint32_t kMenuMark = kMenuMarkDefault;
	inline uint32_t kMenuDrift = kMenuDriftDefault;
	inline uint32_t kMenuCard = kMenuCardDefault;
	inline uint32_t kMenuCardLow = kMenuCardLowDefault;
	inline uint32_t kMenuCardText = kMenuCardTextDefault;
	inline uint32_t kMenuNightGround = kMenuNightGroundDefault;
	inline uint32_t kMenuNightGroundFar = kMenuNightGroundFarDefault;
	inline uint32_t kMenuNightGlass = kMenuNightGlassDefault;
	inline uint32_t kMenuNightGlassLow = kMenuNightGlassLowDefault;
	inline uint32_t kMenuNightRim = kMenuNightRimDefault;
	inline uint32_t kMenuNightLine = kMenuNightLineDefault;
	inline uint32_t kMenuNightShade = kMenuNightShadeDefault;
	inline uint32_t kMenuNightBubble = kMenuNightBubbleDefault;
	inline uint32_t kMenuNightText = kMenuNightTextDefault;
	inline uint32_t kMenuNightText2 = kMenuNightText2Default;
	inline uint32_t kMenuNightMark = kMenuNightMarkDefault;
	inline uint32_t kMenuNightDrift = kMenuNightDriftDefault;
	inline uint32_t kMenuNightCard = kMenuNightCardDefault;
	inline uint32_t kMenuNightCardLow = kMenuNightCardLowDefault;
	inline uint32_t kMenuNightCardText = kMenuNightCardTextDefault;
	inline uint32_t kMenuSelect = kMenuSelectDefault;
	inline uint32_t kMenuFrame = kMenuFrameDefault;
	inline uint32_t kMenuFrameLow = kMenuFrameLowDefault;
	inline uint32_t kMenuFrameDeep = kMenuFrameDeepDefault;
	inline uint32_t kMenuLetters = kMenuLettersDefault;

	inline constexpr float kGrid = 8.0f;
	inline constexpr float kSafeX = 96.0f;
	inline constexpr float kSafeY = 60.0f;
	inline constexpr float kBarTop = 44.0f;
	inline constexpr float kBarHeight = 56.0f;
	inline constexpr float kHintsBottom = 44.0f;

	inline constexpr float kRadiusChip = 12.0f;
	inline constexpr float kRadiusCard = 20.0f;
	inline constexpr float kRadiusCover = 14.0f;
	inline constexpr float kRadiusSheet = 28.0f;
	inline constexpr float kRadiusPill = 999.0f;

	inline constexpr TextStyle kDisplayStyle{72.0f, Weight::Bold, 1.04f, 0.0f, false, false};
	inline constexpr TextStyle kTitleStyle{44.0f, Weight::SemiBold, 1.12f, 0.0f, false, false};
	inline constexpr TextStyle kHeadingStyle{32.0f, Weight::SemiBold, 1.2f, 0.0f, false, false};
	inline constexpr TextStyle kBodyStyle{26.0f, Weight::Regular, 1.45f, 0.0f, false, false};
	inline constexpr TextStyle kLabelStyle{24.0f, Weight::Medium, 1.3f, 0.0f, false, false};
	inline constexpr TextStyle kCaptionStyle{20.0f, Weight::Regular, 1.35f, 0.0f, false, false};
	inline constexpr TextStyle kOverlineStyle{18.0f, Weight::SemiBold, 1.0f, 3.5f, true, false};

	inline constexpr float kFocusOmega = 20.0f;
	inline constexpr float kFocusDamping = 0.82f;
	inline constexpr float kLiquidDamping = 0.72f;
	inline constexpr float kScrollOmega = 16.0f;
	inline constexpr float kSheetOmega = 13.0f;
	inline constexpr float kSheetOutSeconds = 0.180f;
	inline constexpr float kScreenSeconds = 0.420f;
	inline constexpr float kStaggerSeconds = 0.040f;
	inline constexpr float kTextOutSeconds = 0.120f;
	inline constexpr float kTextInSeconds = 0.200f;
	inline constexpr float kAmbientSeconds = 0.600f;
	inline constexpr float kRestSeconds = 0.150f;
	inline constexpr float kToggleSeconds = 0.220f;
	inline constexpr float kLaunchSeconds = 0.420f;
	inline constexpr float kReducedSeconds = 0.150f;
	inline constexpr float kBreathSeconds = 2.400f;

	inline constexpr float kGlassRim = 22.0f;
	inline constexpr float kGlassBend = 14.0f;
	inline constexpr float kGlassLight = 0.55f;
	inline constexpr float kGlassDispersion = 0.18f;
	inline constexpr float kGlassVibrancy = 1.5f;
	inline constexpr float kGlassShadeDark = 0.22f;
	inline constexpr float kGlassShadeLight = -0.3f;
	inline constexpr float kCoverCorner = 0.055f;
}
