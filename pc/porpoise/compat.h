// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: before every file of Porpoise X's: its own desktop's words for the POSIX calls Windows spells
// otherwise, and rename(), which on Windows refuses to replace a file: its settings are written beside the ones there
// and renamed over them.
#pragma once

#include "desktop_compat.h"

#if defined(_WIN32) && defined(__cplusplus)
#include <cstdio>
extern "C" __declspec(dllimport) int __stdcall MoveFileExA(const char* from, const char* to, unsigned long flags);
inline int pc_rename(const char* from, const char* to) { return MoveFileExA(from, to, 1 | 2) ? 0 : -1; } // paths are UTF-8 (the app's manifest)
namespace std
{
	using ::pc_rename;
}
#define rename pc_rename
#endif
