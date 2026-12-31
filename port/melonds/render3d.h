// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PS5-ECAM: a DS game's 3D drawn larger than the DS draws it (Settings > Graphics > Internal resolution, on
// the DS side). melonDS draws 3D above the DS's 256 x 192 with OpenGL alone, which the PS5 has not; this
// is a software renderer of the app's own behind melonDS's interface for one (melonDS::Renderer3D), so
// melonDS itself is not changed. At 1x the app keeps melonDS's own software renderer, exact to the DS.
//
// It draws what melonDS hands its OpenGL renderer: the frame's polygons with their positions to a
// sixteenth of a pixel, the DS's depth tests, blending, toon and highlight shading, shadows, edge marking
// and fog. Not its anti-aliasing: a larger picture is its own. The picture is cut into bands that a few
// threads draw, the emulation's own among them while it waits.
//
// melonDS's 2D engines then leave their layers apart (an "accelerated" renderer's frame), and Compose
// puts the two screens together at the larger size: the 2D as it is, each of its pixels a square, and
// the 3D between its layers. A game that shows 3D on both screens draws one a frame and keeps the other in
// video memory (a display capture, 256 x 192 by nature): where a screen shows such a capture unchanged,
// the larger picture it was made from is shown instead, so neither screen flickers between the two sizes.

#pragma once

#include "GPU3D.h"

#include <cstdint>
#include <memory>

namespace ps5melonds
{
	constexpr int kScaleMax = 4;

	class ScaledRenderer final : public melonDS::Renderer3D
	{
	public:
		// scale: 2 to kScaleMax times the DS's size; threads: drawing beside the emulation's own
		ScaledRenderer(int scale, int threads);
		~ScaledRenderer() override;

		void Reset(melonDS::GPU& gpu) override;
		void Stop(const melonDS::GPU& gpu) override;
		void RenderFrame(melonDS::GPU& gpu) override;
		void RestartFrame(melonDS::GPU& gpu) override;
		void VCount144(melonDS::GPU& gpu) override;
		melonDS::u32* GetLine(int line) override;
		void Blit(const melonDS::GPU& gpu) override;

		int Scale() const;
		// The top (0) or the bottom screen (1) of the last whole frame, 256 x 192 times Scale(), 32 bits a
		// pixel: blue, green, red, then an unused byte, as melonDS's own frames
		const uint32_t* Screen(int which);
		// Before a save state is made or loaded: nothing is being drawn from the DS's memory
		void Settle();
		// After one was loaded: the frame under way is drawn again, from what it holds
		void Reload(melonDS::GPU& gpu);

	private:
		struct Impl;
		std::unique_ptr<Impl> m;
	};
}
