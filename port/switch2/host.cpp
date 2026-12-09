// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux on the Switch 2: the launcher's Host (port/frontend/shell.h), host_ps5.cpp's on the console
// and port/desktop/host.cpp's on a computer. It draws on the console's window through OunceVK
// (window.cpp), at 1920 x 1080, from the app's assets/ui in its RomFS; each frame it takes the console's
// messages, and when the console asks the app to end (HOME's close, a game started from the launcher), it
// ends (what the launcher keeps is saved as it changes).
#include "platform.h"
#include "../frontend/shell.h"
#include "../app/catalog.h"
#include "../app/paths.h"
#include "../ps5/kernel.h"
#include "../ps5/log.h"
#include "../ps5/vulkan_display.h"

#include <cstdlib>
#include <filesystem>
#include <string>

namespace ps5shell
{
	Host DefaultHost()
	{
		Host host;
		host.getInstanceProcAddr = ps5vk::GetInstanceProcAddr();
		host.target = [] {
			ui::Target target;
			target.width = 1920;
			target.height = 1080;
			target.instanceExtensions = ps5vk::SurfaceExtensions();
			target.createSurface = [](VkInstance instance, std::string& error) { return ps5vk::CreateDisplaySurface(instance, error); };
			std::error_code ec;
			std::filesystem::create_directories(ps5paths::Cache(), ec);
			target.pipelineCache = ps5paths::Cache() + "/ui-pipelines.bin";
			return target;
		};
		host.assets = ps5paths::Assets() + "/ui";
		// the scripts Lexend lacks (CJK, Thai, Arabic...) wait for the console's shared fonts
		host.clock = [] { return sceKernelGetProcessTime() / 1e6; };
		host.afterFrame = [] {
			if (ps5switch2::PumpEvents())
				return;
			// the console closes the app: the library's counts and play times kept, then gone
			ps5log::Line("[switch2] the console closed the app");
			ps5catalog::Save();
			ps5log::FlushAll();
			std::exit(0);
		};
		return host;
	}
}
