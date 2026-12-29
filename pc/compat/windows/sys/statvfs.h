// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC, on Windows: a drive's free space, as POSIX asks for it (pc/src/windows.cpp).
#pragma once
#include <cstdint>

struct statvfs
{
	uint64_t f_bsize, f_frsize, f_blocks, f_bfree, f_bavail;
};
int statvfs(const char* path, struct statvfs* info);
