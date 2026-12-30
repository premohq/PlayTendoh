// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
#pragma once

#include <string>

struct EdenHost;

// The app, for the shared screens' own questions (platform.cpp), before the first of them
void SetMenuHost(const EdenHost* host);

// The player's folders for the Switch or the Switch 2 (PLAYTENDEUX_EDEN_SIDE), as the launcher has them
struct MenuFolders
{
	std::string keys, saves, mods, logs, updates, dlc;
};
MenuFolders SwitchFolders();
