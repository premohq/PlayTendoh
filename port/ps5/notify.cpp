// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
#include "notify.h"
#include "kernel.h"

#include <cstring>

namespace ps5notify
{
	void Send(const std::string& message)
	{
		SceNotificationRequest request{};
		std::strncpy(request.message, ("Playtendeux: " + message).c_str(), sizeof(request.message) - 1);
		sceKernelSendNotificationRequest(0, &request, sizeof(request), 0);
	}
}
