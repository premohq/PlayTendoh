// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: where the loading screen (loading_screen.h) has things, on the menus' 1920x1080 layout, and its
// colours. The launcher brings the chosen game's cover and name to these same places as it launches
// (frontend/shell/launch.cpp), and the emulator's loading screen takes over from there: one picture, from the
// shelf to the game.

#pragma once

#include <cstdint>

namespace ps5menu
{
	// the ground, under the cover's colours blurred over the whole screen, and the shade over both, of the ground's
	// colour too: darker on the left, where the words are (its four corners' alphas)
	constexpr uint32_t kLoadingGround = 0x05070d;
	constexpr int kLoadingBlurAlpha = 170;
	constexpr int kLoadingShadeTopLeft = 236, kLoadingShadeTopRight = 150, kLoadingShadeBottomRight = 170, kLoadingShadeBottomLeft = 240;
	// the blurred copy: the cover this small, drawn large
	constexpr int kLoadingBlurSize = 24;

	// the cover, in the middle of the screen's height; as wide as its own shape has it, or this without one
	constexpr float kLoadingCoverX = 200, kLoadingCoverTall = 520, kLoadingCoverY = (1080 - kLoadingCoverTall) * 0.5f;
	constexpr float kLoadingCoverRadius = 22, kLoadingNoCoverAspect = 0.75f;
	// Playtendeux's name, its middle over the cover's top
	constexpr float kLoadingWordmarkUp = 92, kLoadingWordmarkTall = 40;
	// beside the cover: the system's chip, the game's name under it (two lines at the most), then the publisher and year
	constexpr float kLoadingWordsGap = 80, kLoadingWordsRight = 180;
	constexpr float kLoadingChipDown = 40, kLoadingTitleDown = 104, kLoadingTitlePitch = 70;
	// at the cover's foot: what is being done, and its bar
	constexpr float kLoadingStepUp = 64, kLoadingBarDown = 44, kLoadingBarTall = 6, kLoadingBarWidth = 560;
	// the app's name in the corner, this far from both edges
	constexpr float kLoadingCorner = 64;

	// its type: the game's name, the chip, the step, the app's name
	constexpr float kLoadingTitle = 60, kLoadingChip = 18, kLoadingStep = 24, kLoadingCaption = 20;

	// How long its words that the launcher does not show yet take to come in, in seconds
	constexpr float kLoadingWordsIn = 0.3f;

	// What is written on the first sides' colours (menu_canvas.h's palettes), and a later side's from its colour
	constexpr uint32_t kBlueInk = 0x071a33, kGoldInk = 0x2a1a02, kGreenInk = 0x0c2606, kRedInk = 0x2e0508;
	constexpr uint32_t InkOn(uint32_t colour)
	{
		return (colour >> 16 & 0xff) * 12 / 100 << 16 | (colour >> 8 & 0xff) * 12 / 100 << 8 | (colour & 0xff) * 12 / 100;
	}
}
