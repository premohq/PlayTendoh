// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: the four calls Porpoise X's drawing makes of SDL for its window, answered with the app's window
// (platform.cpp): the library has no SDL of its own.
#pragma once

#include <cstdint>
#include <vulkan/vulkan.h>

using Uint32 = uint32_t;
struct SDL_Window;

bool SDL_Vulkan_CreateSurface(SDL_Window* window, VkInstance instance, const VkAllocationCallbacks* allocator, VkSurfaceKHR* surface);
const char* const* SDL_Vulkan_GetInstanceExtensions(Uint32* count);
bool SDL_GetWindowSizeInPixels(SDL_Window* window, int* width, int* height);
const char* SDL_GetError();
