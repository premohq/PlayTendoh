// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux: the TV's output as the driver has it open. RADV's window system opens it once a process, for
// the launcher or the game, whichever draws first; tools/link.sh binds that call here, so an emulator
// loaded as a core file is given the handle (retro/porpoise_core.h), as Porpoise waits on its vblank.
#pragma once

namespace ps5videoout
{
	// The handle the driver opened, or -1 while it has none
	int Handle();
}
