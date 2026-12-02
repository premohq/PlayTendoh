// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux on the desktop: the window, and VideoOut's calls answered with it (ps5vk, ps5display). The
// launcher and the DS's and the classics' screens each make their own Vulkan instance and a surface on
// it, as on the console, one after the other: here those surfaces are the app's one window's, through
// the system's Vulkan loader and its driver (Nvidia's, Mesa's RADV or ANV, MoltenVK). Their swapchains
// take the window's size; the window keeps it, so none goes out of date while one is up.
#include "platform.h"
#include "../ps5/display.h"
#include "../ps5/vulkan_display.h"

#include <SDL3/SDL_vulkan.h>

#include <atomic>
#include <cstdlib>
#include <filesystem>

namespace ps5desktop
{
	namespace
	{
		SDL_Window* s_window = nullptr;
		std::atomic<bool> s_closed{false};
		uint32_t s_refreshMillihertz = 60000;
	}

	bool Start(bool fullscreen, int width, int height, std::string& error)
	{
		SDL_SetAppMetadata("Playtendeux", nullptr, "com.premohq.playtendeux");
		// the DualSense's own report, for its touchpad, motion and light bar (SDL's HIDAPI driver)
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5, "1");
		SDL_SetHint(SDL_HINT_JOYSTICK_ENHANCED_REPORTS, "1");
		if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD | SDL_INIT_EVENTS))
		{
			error = SDL_GetError();
			return false;
		}
		if (!SDL_Vulkan_LoadLibrary(nullptr))
		{
			error = std::string("no Vulkan driver: ") + SDL_GetError();
			return false;
		}
		SDL_WindowFlags flags = SDL_WINDOW_VULKAN | SDL_WINDOW_HIGH_PIXEL_DENSITY;
		if (fullscreen)
			flags |= SDL_WINDOW_FULLSCREEN;
		s_window = SDL_CreateWindow("Playtendeux", width, height, flags);
		if (!s_window)
		{
			error = SDL_GetError();
			return false;
		}
		if (const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(s_window)); mode && mode->refresh_rate > 0)
			s_refreshMillihertz = (uint32_t)(mode->refresh_rate * 1000.0f);
		SDL_HideCursor();
		return true;
	}

	void Finish()
	{
		if (s_window)
			SDL_DestroyWindow(s_window);
		s_window = nullptr;
		SDL_Vulkan_UnloadLibrary();
		SDL_Quit();
	}

	SDL_Window* Window() { return s_window; }
	bool Closed() { return s_closed; }

	bool PumpEvents()
	{
		SDL_Event event;
		while (SDL_PollEvent(&event))
			if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
				s_closed = true;
		return !s_closed;
	}

	std::string DataFolder()
	{
		// SDL's preferences folder: the platform's place for an app's own data, made when missing
		if (char* path = SDL_GetPrefPath(nullptr, "playtendeux"))
		{
			std::string folder = path;
			SDL_free(path);
			while (folder.size() > 1 && (folder.back() == '/' || folder.back() == '\\'))
				folder.pop_back();
			return folder;
		}
		return (std::filesystem::temp_directory_path() / "playtendeux").string();
	}

	std::string ProgramFolder()
	{
		std::string folder = SDL_GetBasePath() ? SDL_GetBasePath() : "./";
		while (folder.size() > 1 && (folder.back() == '/' || folder.back() == '\\'))
			folder.pop_back();
		return folder;
	}
}

namespace ps5vk
{
	PFN_vkGetInstanceProcAddr GetInstanceProcAddr()
	{
		return (PFN_vkGetInstanceProcAddr)SDL_Vulkan_GetVkGetInstanceProcAddr();
	}

	std::vector<const char*> SurfaceExtensions()
	{
		Uint32 count = 0;
		const char* const* names = SDL_Vulkan_GetInstanceExtensions(&count);
		return names ? std::vector<const char*>(names, names + count) : std::vector<const char*>{};
	}

	VkSurfaceKHR CreateDisplaySurface(VkInstance instance, std::string& error)
	{
		VkSurfaceKHR surface = VK_NULL_HANDLE;
		if (!ps5desktop::Window() || !SDL_Vulkan_CreateSurface(ps5desktop::Window(), instance, nullptr, &surface))
		{
			error = std::string("the window's Vulkan surface: ") + SDL_GetError();
			return VK_NULL_HANDLE;
		}
		return surface;
	}
}

// The display: the window's monitor at its own rate. A desktop shows each frame as it comes (FIFO, the
// monitor's refresh), so frame pacing and the 120 Hz mode are the monitor's business
namespace ps5display
{
	namespace
	{
		int s_pacing = 1;
	}
	void SetHighFrameRate(bool) {}
	void ConfigureOutput(bool) {}
	bool HighFrameRate() { return ps5desktop::s_refreshMillihertz > 100000; }
	void SetOutputRefresh(uint32_t) {}
	uint32_t OutputRefresh() { return ps5desktop::s_refreshMillihertz; }
	bool SetFramePacing(int refreshes)
	{
		s_pacing = refreshes;
		return false;
	}
	int FramePacing() { return s_pacing; }
	void SetFrameGenerationActive(bool, int) {}
}
