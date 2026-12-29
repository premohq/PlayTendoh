// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PS5Cemu: Vulkan on the PS5's RADV, for Cemu's renderer.
//
// The driver (Mesa's RADV with a PS5 winsys, PS5_Mesa) is linked into the title, so its
// vk_icdGetInstanceProcAddr stands in for a loader. The screen is VideoOut, which the driver
// exposes as VK_KHR_display: one display, one plane and its modes (display.h), of which the
// surface takes the 3840x2160 one (a Wii U game a smaller one, where the player chose it) at 59.94 Hz, or at
// 119.88 Hz with the 120 Hz setting on. Swapchains
// on it are the mode's size.

#pragma once

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include <iterator>
#include <string>
#include <vector>

namespace ps5vk
{
	// The driver's vkGetInstanceProcAddr (the desktop's: the system's Vulkan loader, port/desktop).
	PFN_vkGetInstanceProcAddr GetInstanceProcAddr();

#if !defined(PLAYTENDEUX_DESKTOP) && !defined(PLAYTENDEUX_SWITCH2)
	// Instance extensions a display surface needs.
	constexpr const char* kSurfaceExtensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_DISPLAY_EXTENSION_NAME};
	inline std::vector<const char*> SurfaceExtensions() { return {std::begin(kSurfaceExtensions), std::end(kSurfaceExtensions)}; }
#else
	// on the desktop, the window system's, as SDL names them (port/desktop/window.cpp); on the Switch 2,
	// its window's (port/switch2/window.cpp)
	std::vector<const char*> SurfaceExtensions();
#endif

	// A VK_KHR_display plane surface on VideoOut at size, one of the driver's modes (display.h); 3840x2160
	// where none is given or the driver has no such mode (the desktop's: the app's window). Returns
	// VK_NULL_HANDLE, with the reason in error, when it cannot.
	VkSurfaceKHR CreateDisplaySurface(VkInstance instance, std::string& error, VkExtent2D size = {});
}
