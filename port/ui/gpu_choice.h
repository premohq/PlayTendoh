// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux: which GPU the launcher (ui/gfx.cpp) and the DS's and the classics' screens
// (melonds/screens.cpp) draw with, and its graphics queue. The console has one GPU, taken as it always
// was. A desktop may list several (a laptop's Intel and Nvidia, a software one): the one that can show
// on the window's surface, a discrete GPU before an integrated one before the rest, unless
// PLAYTENDEUX_GPU names another, by its place in the list (0, 1...) or a part of its name ("nvidia").
#pragma once

#include <vulkan/vulkan.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace ui
{
	struct GpuChoice
	{
		VkPhysicalDevice physical = VK_NULL_HANDLE;
		uint32_t queueFamily = UINT32_MAX; // UINT32_MAX: none of them has a graphics queue
	};

	// properties(physical, VkPhysicalDeviceProperties*), families(physical, uint32_t*, VkQueueFamilyProperties*)
	// and presents(physical, family, surface, VkBool32*): the caller's Vulkan functions
	template <class Properties, class Families, class Presents>
	GpuChoice ChooseGpu(const std::vector<VkPhysicalDevice>& physicals, VkSurfaceKHR surface, Properties properties, Families families,
		Presents presents)
	{
		auto graphicsQueue = [&](VkPhysicalDevice physical, bool mustPresent) {
			uint32_t count = 0;
			families(physical, &count, nullptr);
			std::vector<VkQueueFamilyProperties> list(count);
			families(physical, &count, list.data());
			for (uint32_t i = 0; i < count; i++)
			{
				if (!(list[i].queueFlags & VK_QUEUE_GRAPHICS_BIT))
					continue;
				VkBool32 shows = VK_TRUE;
				if (mustPresent && surface != VK_NULL_HANDLE && presents(physical, i, surface, &shows) != VK_SUCCESS)
					shows = VK_FALSE;
				if (shows)
					return i;
			}
			return UINT32_MAX;
		};
		if (physicals.empty())
			return {};
		// one GPU (the console's): its first graphics queue, as always
		if (physicals.size() == 1)
			return {physicals[0], graphicsQueue(physicals[0], false)};

		auto lower = [](std::string text) {
			std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return (char)std::tolower(c); });
			return text;
		};
		const char* wanted = std::getenv("PLAYTENDEUX_GPU");
		const std::string named = wanted ? lower(wanted) : std::string();
		GpuChoice best;
		int bestScore = -1;
		for (size_t index = 0; index < physicals.size(); index++)
		{
			const uint32_t family = graphicsQueue(physicals[index], true);
			if (family == UINT32_MAX)
				continue;
			VkPhysicalDeviceProperties props{};
			properties(physicals[index], &props);
			int score = props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 3 : props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2 :
						props.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU ? 0 : 1;
			if (!named.empty() && (named == std::to_string(index) || lower(props.deviceName).find(named) != std::string::npos))
				score = 100;
			if (score > bestScore)
			{
				bestScore = score;
				best = {physicals[index], family};
			}
		}
		return best;
	}
}
