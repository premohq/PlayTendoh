// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux on the Switch 2: the app's window, and VideoOut's calls answered with it (ps5vk,
// ps5display), as port/desktop/window.cpp answers them with SDL. The launcher and the games' screens
// each make their own Vulkan instance and a surface on it, as on the PS5, one after the other: here
// through OunceVK (NVK with a Switch 2 backend, linked into the app as RADV is on the PS5: Horizon has
// no Vulkan loader either), on the application's own window (VK_NN_vi_surface on libnx's default
// NWindow) at 1920 x 1080, which the console scales to the TV or its own screen.
#define VK_USE_PLATFORM_VI_NN
#include "platform.h"
#include "../ps5/display.h"
#include "../ps5/vulkan_display.h"

#include <switch.h>

#include <fmt/format.h>

extern "C" VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance instance, const char* name);

namespace ps5switch2
{
	namespace
	{
		bool s_romfs = false;
	}

	bool Start(std::string& error)
	{
		// its assets: the font, the pictures, the translations
		if (R_FAILED(romfsInit()))
		{
			error = "the app's files (its RomFS) could not be read";
			return false;
		}
		s_romfs = true;
		return true;
	}

	void Finish()
	{
		if (s_romfs)
			romfsExit();
		s_romfs = false;
	}

	bool PumpEvents() { return appletMainLoop(); }

	std::string ProgramFolder() { return "romfs:"; }

	std::string Firmware()
	{
		const u32 version = hosversionGet();
		return fmt::format("{}.{}.{}", HOSVER_MAJOR(version), HOSVER_MINOR(version), HOSVER_MICRO(version));
	}
}

namespace ps5vk
{
	PFN_vkGetInstanceProcAddr GetInstanceProcAddr() { return vkGetInstanceProcAddr; }

	std::vector<const char*> SurfaceExtensions() { return {VK_KHR_SURFACE_EXTENSION_NAME, VK_NN_VI_SURFACE_EXTENSION_NAME}; }

	VkSurfaceKHR CreateDisplaySurface(VkInstance instance, std::string& error, VkExtent2D)
	{
		NWindow* window = nwindowGetDefault();
		nwindowSetDimensions(window, 1920, 1080);
		const auto create = (PFN_vkCreateViSurfaceNN)vkGetInstanceProcAddr(instance, "vkCreateViSurfaceNN");
		VkViSurfaceCreateInfoNN info{VK_STRUCTURE_TYPE_VI_SURFACE_CREATE_INFO_NN};
		info.window = window;
		VkSurfaceKHR surface = VK_NULL_HANDLE;
		const VkResult result = create ? create(instance, &info, nullptr, &surface) : VK_ERROR_EXTENSION_NOT_PRESENT;
		if (result != VK_SUCCESS)
		{
			error = fmt::format("the window's Vulkan surface (vkCreateViSurfaceNN: {})", (int)result);
			return VK_NULL_HANDLE;
		}
		return surface;
	}
}

// The display: the console's, at 60 Hz, docked or in hand. Frame pacing and a 120 Hz mode are not asked
// of it yet
namespace ps5display
{
	namespace
	{
		int s_pacing = 1;
	}
	void SetHighFrameRate(bool) {}
	void ConfigureOutput(bool) {}
	bool HighFrameRate() { return false; }
	void SetOutputRefresh(uint32_t) {}
	uint32_t OutputRefresh() { return 60000; }
	bool SetFramePacing(int refreshes)
	{
		s_pacing = refreshes;
		return false;
	}
	int FramePacing() { return s_pacing; }
	void SetFrameGenerationActive(bool, int) {}
}
