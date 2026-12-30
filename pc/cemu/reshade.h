// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC, on Windows: read before each file of ReShade's effect compiler (.deps/reshade), which takes
// a path of Windows' to be wide. The app's are UTF-8 (pc/compat/windows/filesystem), as on the PS5.
#pragma once

#include <cstdio>
#include <filesystem>

#define u8string() string()
#ifndef SH_DENYWR
#define SH_DENYWR 0x20
#endif
inline FILE* _wfsopen(const char* path, const wchar_t*, int) { return std::fopen(path, "rb"); }
