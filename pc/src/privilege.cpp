// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: what the console's HEN grants (port/ps5/privilege.h), which a desktop's
// program has as it starts: its own folders, and memory it can run code from (the recompilers').
#include "../../port/ps5/privilege.h"

namespace ps5privilege
{
	const Result& Current()
	{
		static const Result result = [] {
			Result r;
			r.filesystem = true;
			r.jit = true;
			r.executable = true;
			r.summary = "On the desktop: every folder of the app's reachable, executable memory";
			return r;
		}();
		return result;
	}
	Result Acquire(const std::vector<std::string>&, bool) { return Current(); }
	void ReachFolders(const std::vector<std::string>&) {}
	void ReachClosedFiles() {}
}

bool PS5_JitAvailable() { return true; }
