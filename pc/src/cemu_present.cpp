// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: Cemu's frames as they are shown (port/cemu/DevLoopPS5.cpp's on the PS5), of which a debug
// build's script takes a picture (pc/src/script.cpp, port/devloop/grab.h). Any other build presents them, and no more.
#include "app.h"
#include "DevLoopPS5.h"
#include "ReShadePS5.h"
#include "../../port/devloop/grab.h"
#include "../../port/ps5/log.h"

namespace
{
	devloop::Grab s_grab;
	VkDevice s_device = VK_NULL_HANDLE;
	VkSwapchainKHR s_swapchain = VK_NULL_HANDLE;
	bool s_ready = false;
}

VkResult PS5Cemu_Present(VkQueue queue, const VkPresentInfoKHR& info, bool tv, VkDevice device, VkPhysicalDevice physical,
	uint32_t queueFamily, const std::vector<VkImage>& images, VkFormat format, VkExtent2D extent)
{
	if (!pcapp::Grabs() || !tv || info.swapchainCount != 1)
		return vkQueuePresentKHR(queue, &info);
	if (s_device != device)
	{
		s_device = device;
		s_swapchain = VK_NULL_HANDLE;
		VkPhysicalDeviceMemoryProperties memory{};
		vkGetPhysicalDeviceMemoryProperties(physical, &memory);
		s_ready = s_grab.Init(device, vkGetDeviceProcAddr, memory, queueFamily, pcapp::ProgramFolder(), [](const std::string& line) { ps5log::Line("[cemu] {}", line); });
	}
	if (!s_ready)
		return vkQueuePresentKHR(queue, &info);
	if (s_swapchain != info.pSwapchains[0])
	{
		s_swapchain = info.pSwapchains[0];
		s_grab.SetSwapchain(s_swapchain, images, format, extent, VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
	}
	return s_grab.QueuePresent(queue, info, vkQueuePresentKHR);
}

void PS5Cemu_PresentRelease()
{
	ps5reshade::End();
	if (s_device)
		s_grab.Destroy();
	s_device = VK_NULL_HANDLE;
	s_swapchain = VK_NULL_HANDLE;
	s_ready = false;
}
