// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: Dear ImGui's own Vulkan drawing, with the three calls the in-game menu has from Cemu's copy
// of it on the console (pc/src/menu_vulkan.cpp).
#pragma once

#include <backends/imgui_impl_vulkan.h>

#include <cstdint>
#include <vector>

struct Vector2i
{
	int x = 0, y = 0;
};

// The device went, and all that was made on it: ImGui_ImplVulkan_Init starts over on the next
void ImGui_ImplVulkan_ForgetDeviceObjects();
// A picture of RGBA rows, copied by commands (outside a render pass); null when it could not be made
ImTextureID ImGui_ImplVulkan_GenerateTexture(VkCommandBuffer commands, const std::vector<uint8_t>& pixels, const Vector2i& size);
// Let go of, once no frame draws it any more
void ImGui_ImplVulkan_DeleteTexture(ImTextureID id);
// All of it, and the descriptor pool it was given, once the GPU is done
void ImGui_ImplVulkan_LetGo();
