// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: the mouse on a game's touch screen, its left button the finger, where the PS5's remote
// touch screen answers (port/stream/stream.h, which every system with a touch screen asks). The remote touch
// screen itself is not on a PC yet (pc/parity.json).

#include "app.h"

#include "../../port/app/ingame.h"
#include "../../port/stream/stream.h"

#include <algorithm>
#include <mutex>

namespace
{
	std::mutex s_mutex;
	float s_left = 0, s_top = 0, s_width = 0, s_height = 0;
	int s_turns = 0;
}

namespace pcapp
{
	void SetTouchScreen(float left, float top, float width, float height, int turns)
	{
		std::lock_guard lock(s_mutex);
		s_left = left, s_top = top, s_width = width, s_height = height, s_turns = turns & 3;
	}
}

namespace ps5stream
{
	bool Touch(float& x, float& y)
	{
		static bool s_held = false;
		float mouseX, mouseY, left, top, width, height;
		int turns;
		{
			std::lock_guard lock(s_mutex);
			left = s_left, top = s_top, width = s_width, height = s_height, turns = s_turns;
		}
		if (!pcapp::MouseHeld(mouseX, mouseY) || ((width <= 0 || height <= 0) && !ps5ingame::GamePadArea(left, top, width, height)))
			return s_held = false;
		const float overX = (mouseX - left) / width, overY = (mouseY - top) / height;
		// one that began on the picture goes on to its edges
		if (!s_held && (overX < 0 || overX > 1 || overY < 0 || overY > 1))
			return false;
		// a picture turned on its side, its point turned back
		x = turns == 1 ? overY : turns == 2 ? 1 - overX : turns == 3 ? 1 - overY : overX;
		y = turns == 1 ? 1 - overX : turns == 2 ? 1 - overY : turns == 3 ? overX : overY;
		x = std::clamp(x, 0.0f, 1.0f);
		y = std::clamp(y, 0.0f, 1.0f);
		return s_held = true;
	}

	bool WantFrame() { return false; }
	void SubmitFrame(const uint8_t*, int, int) {}
}

// Azahar's renderer asks and hands over the bottom screen's picture by these names (patches/azahar/0013)
bool AzaharPS5_StreamWantFrame() { return ps5stream::WantFrame(); }
void AzaharPS5_StreamFrame(const uint8_t* rgb, int width, int height) { ps5stream::SubmitFrame(rgb, width, height); }
