// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux on the Switch 2: what the PS5's HEN grants (port/ps5/privilege.h), as homebrew has it on the
// Switch 2: the SD card, as it starts. Memory to run code from (a recompiler's) comes from kaiHEN's JIT
// (libkaihen), which this build does not link yet.
#include "../ps5/privilege.h"

namespace ps5privilege
{
	const Result& Current()
	{
		static const Result result = [] {
			Result r;
			r.filesystem = true;
			r.summary = "On the Switch 2: the SD card, no JIT memory yet";
			return r;
		}();
		return result;
	}
	Result Acquire(const std::vector<std::string>&, bool) { return Current(); }
	void ReachFolders(const std::vector<std::string>&) {}
	void ReachClosedFiles() {}
}

bool PS5_JitAvailable() { return false; }
