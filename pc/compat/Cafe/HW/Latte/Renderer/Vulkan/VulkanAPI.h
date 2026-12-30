// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: what the in-game menu (port/app/ingame3ds.cpp) takes from Cemu's header of this name on
// the console: the Vulkan commands of a game's instance and device (pc/src/menu_vulkan.cpp), and Cemu's names
// for a few types. Cemu itself is no part of this program.
#pragma once

#ifndef VK_NO_PROTOTYPES
#define VK_NO_PROTOTYPES
#endif
#include <vulkan/vulkan.h>

#include <fmt/format.h>

#include <cstdint>

using uint8 = uint8_t;
using sint32 = int32_t;

bool InitializeGlobalVulkan();
bool InitializeInstanceVulkan(VkInstance instance);
bool InitializeDeviceVulkan(VkDevice device);
extern PFN_vkCreateDescriptorPool vkCreateDescriptorPool;
