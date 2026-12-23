// SPDX-License-Identifier: GPL-3.0-or-later
#include "video_out.h"
#include <atomic>

extern "C" int __real_sceVideoOutOpen(int user, int bus, int index, const void* parameter);

namespace
{
	std::atomic<int> s_handle{-1};
}

namespace ps5videoout
{
	int Handle() { return s_handle; }
}

extern "C" int __wrap_sceVideoOutOpen(int user, int bus, int index, const void* parameter)
{
	const int handle = __real_sceVideoOutOpen(user, bus, index, parameter);
	if (handle >= 0)
		s_handle = handle;
	return handle;
}
