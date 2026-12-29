// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PS5Cemu: the system's notification toast (top right of the screen).

#pragma once

#include <string>

namespace ps5notify
{
	void Send(const std::string& message);
}
