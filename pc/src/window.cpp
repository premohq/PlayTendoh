// SPDX-License-Identifier: GPL-3.0-or-later
// Playtendeux for PC: the window, and VideoOut's calls answered with it (ps5vk, ps5display). The
// launcher and the DS's and the classics' screens each make their own Vulkan instance and a surface on
// it, as on the console, one after the other: here those surfaces are the app's one window's, through
// the system's Vulkan loader and its driver (Nvidia's, Mesa's RADV or ANV, MoltenVK). The window can be
// resized, and F11 or Alt+Enter makes it full screen and back; the launcher's swapchain follows it
// (ui::Target::size). The mouse pointer shows while it moves, and hides again after a moment.
#include "app.h"
#include "options.h"
#include "../../port/ps5/display.h"
#include "../../port/ps5/vulkan_display.h"

#include <SDL3/SDL_vulkan.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <filesystem>

namespace pcapp
{
	namespace
	{
		SDL_Window* s_window = nullptr;
		std::atomic<bool> s_closed{false};
		uint32_t s_refreshMillihertz = 60000;
		Pointer s_pointer;
		float s_wheel = 0; // a touchpad's wheel comes in parts of a notch
		uint64_t s_pointerMoved = 0;
		bool s_typing = false, s_hand = false;
		std::atomic<bool> s_turning{false}; // the right button held in a game: the mouse turns the controller
		std::atomic<float> s_across{0}, s_along{0};
		// for the threads of a game: the window's size, and the mouse in it, in pixels
		std::atomic<uint32_t> s_lastWidth{0}, s_lastHeight{0};
		std::atomic<float> s_mouseX{0}, s_mouseY{0};
		std::atomic<bool> s_mouseHeld{false};

		// the mouse kept for turning, or given back
		void Turn(bool on)
		{
			if (on == s_turning)
				return;
			s_turning = on;
			SDL_SetWindowRelativeMouseMode(s_window, on);
		}

		// a place in the window to the launcher's layout: its 16:9, as large as fits, in the middle (ui::Gfx)
		void Place(float x, float y)
		{
			int width = 0, height = 0;
			SDL_GetWindowSize(s_window, &width, &height);
			const float density = SDL_GetWindowPixelDensity(s_window);
			s_mouseX = x * density;
			s_mouseY = y * density;
			const float scale = std::min(width / 1920.0f, height / 1080.0f);
			if (scale <= 0)
				return;
			s_pointer.x = (x - (width - 1920 * scale) / 2) / scale;
			s_pointer.y = (y - (height - 1080 * scale) / 2) / scale;
		}
		void Seen()
		{
			if (!s_pointerMoved)
				SDL_ShowCursor();
			s_pointerMoved = SDL_GetTicks();
			s_pointer.here = true;
		}
	}

	bool Start(bool fullscreen, int width, int height, std::string& error)
	{
		Introduce();
		SDL_SetAppMetadata("PlayTendeux", PS5CEMU_VERSION, "io.github.premohq.Playtendeux");
		SDL_SetAppMetadataProperty(SDL_PROP_APP_METADATA_CREATOR_STRING, "PlayTendeux");
		SDL_SetAppMetadataProperty(SDL_PROP_APP_METADATA_TYPE_STRING, "game");
		// the DualSense's own report, for its touchpad, motion and light bar (SDL's HIDAPI driver)
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5, "1");
		SDL_SetHint(SDL_HINT_JOYSTICK_ENHANCED_REPORTS, "1");
		// and the controllers SDL leaves to be asked for: Steam's own, the Wii's, a PlayStation 3's by its driver
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_STEAM, "1");
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_WII, "1");
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS3_SIXAXIS_DRIVER, "1");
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
		SDL_WindowFlags flags = SDL_WINDOW_VULKAN | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_RESIZABLE;
		if (fullscreen)
			flags |= SDL_WINDOW_FULLSCREEN;
#ifdef PLAYTENDEUX_DEBUG
		if (std::getenv("PLAYTENDEUX_HIDDEN"))
			flags = SDL_WINDOW_VULKAN | SDL_WINDOW_HIDDEN; // a script's check, out of the way of whoever is at the computer
#endif
		s_window = SDL_CreateWindow("PlayTendeux", width, height, flags);
		if (!s_window)
		{
			error = SDL_GetError();
			return false;
		}
		SDL_SetWindowMinimumSize(s_window, 640, 360);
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
#ifdef PLAYTENDEUX_DEBUG
		Script();
#endif
		SDL_Event event;
		while (SDL_PollEvent(&event))
		{
			if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
				s_closed = true;
			else if (event.type == SDL_EVENT_KEYMAP_CHANGED)
				KeysRenamed();
			else if (ChoosingKey() && event.type == SDL_EVENT_KEY_DOWN)
			{
				if (!event.key.repeat)
					KeyChosen(event.key.scancode);
			}
			else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
				(event.key.scancode == SDL_SCANCODE_F11 || (event.key.scancode == SDL_SCANCODE_RETURN && (event.key.mod & SDL_KMOD_ALT))))
				SDL_SetWindowFullscreen(s_window, !(SDL_GetWindowFlags(s_window) & SDL_WINDOW_FULLSCREEN));
			else if (InGame() && Settings().mouseMotion && (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP) &&
				event.button.button == SDL_BUTTON_RIGHT)
				Turn(event.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
			else if (s_turning && event.type == SDL_EVENT_MOUSE_MOTION)
				s_across = s_across + event.motion.xrel, s_along = s_along + event.motion.yrel;
			else if (event.type == SDL_EVENT_MOUSE_MOTION)
			{
				Place(event.motion.x, event.motion.y);
				s_pointer.moved = true;
				Seen();
			}
			else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
			{
				Place(event.button.x, event.button.y);
				Seen();
				if (event.button.button == SDL_BUTTON_LEFT)
					s_pointer.clicked = s_pointer.down = s_mouseHeld = true;
				else if (event.button.button == SDL_BUTTON_RIGHT || event.button.button == SDL_BUTTON_X1)
					s_pointer.back = true;
			}
			else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_LEFT)
				s_pointer.down = s_mouseHeld = false;
			else if (event.type == SDL_EVENT_MOUSE_WHEEL)
			{
				s_wheel += event.wheel.y - event.wheel.x;
				const int notches = (int)s_wheel;
				s_wheel -= notches;
				s_pointer.wheel += notches;
				Seen();
			}
			else if (event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE)
				s_pointer.here = false;
			else if (s_typing && event.type == SDL_EVENT_TEXT_INPUT)
				s_pointer.typed += event.text.text;
			else if (s_typing && event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == SDL_SCANCODE_BACKSPACE)
				s_pointer.typed += '\b';
			else if (s_typing && event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.scancode == SDL_SCANCODE_ESCAPE)
				s_pointer.typed += '\x1b';
			else if (s_typing && event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
				(event.key.scancode == SDL_SCANCODE_RETURN || event.key.scancode == SDL_SCANCODE_KP_ENTER))
				s_pointer.typed += '\r';
			else if (s_typing && event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == SDL_SCANCODE_V && (event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)))
			{
				// pasted: an address, a password; one line of it
				if (char* pasted = SDL_GetClipboardText())
				{
					const std::string text = pasted;
					s_pointer.typed += text.substr(0, text.find_first_of("\r\n\b"));
					SDL_free(pasted);
				}
			}
			else if (event.type == SDL_EVENT_WINDOW_DISPLAY_CHANGED)
				if (const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(s_window)); mode && mode->refresh_rate > 0)
					s_refreshMillihertz = (uint32_t)(mode->refresh_rate * 1000.0f);
		}
		uint32_t width = 0, height = 0;
		SizeInPixels(width, height);
		s_lastWidth = width;
		s_lastHeight = height;
		if (s_turning && (!InGame() || SDL_GetKeyboardFocus() != s_window))
			Turn(false);
		if (s_pointerMoved && SDL_GetTicks() - s_pointerMoved > 2000)
		{
			s_pointerMoved = 0;
			s_pointer.here = false;
			SDL_HideCursor();
		}
		return !s_closed;
	}

	Pointer TakePointer()
	{
		Pointer now = s_pointer;
		s_pointer.moved = s_pointer.clicked = s_pointer.back = false;
		s_pointer.wheel = 0;
		s_pointer.typed.clear();
		return now;
	}

	void ShowHand(bool hand)
	{
		if (hand == s_hand)
			return;
		s_hand = hand;
		static SDL_Cursor* const s_cursors[2] = {SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT), SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER)};
		SDL_SetCursor(s_cursors[hand]);
	}

	void SetTyping(bool typing)
	{
		if (typing == s_typing)
			return;
		s_typing = typing;
		if (typing)
			SDL_StartTextInput(s_window);
		else
			SDL_StopTextInput(s_window);
	}
	bool Typing() { return s_typing; }

	bool Turning() { return s_turning; }
	void TakeTurn(float& across, float& along)
	{
		across = s_across.exchange(0);
		along = s_along.exchange(0);
	}

	void SizeInPixels(uint32_t& width, uint32_t& height)
	{
		int w = 0, h = 0;
		if (s_window && !(SDL_GetWindowFlags(s_window) & SDL_WINDOW_MINIMIZED))
			SDL_GetWindowSizeInPixels(s_window, &w, &h);
		width = (uint32_t)std::max(w, 0);
		height = (uint32_t)std::max(h, 0);
	}

	void LastSize(uint32_t& width, uint32_t& height)
	{
		width = s_lastWidth;
		height = s_lastHeight;
	}

	bool MouseHeld(float& x, float& y)
	{
		x = s_mouseX;
		y = s_mouseY;
		return s_mouseHeld;
	}

	std::vector<std::string> WindowArguments()
	{
		if (SDL_GetWindowFlags(s_window) & SDL_WINDOW_FULLSCREEN)
			return {"--fullscreen"};
		int x = 0, y = 0, width = 0, height = 0;
		SDL_GetWindowPosition(s_window, &x, &y);
		SDL_GetWindowSize(s_window, &width, &height);
		return {"--window", std::to_string(width) + "x" + std::to_string(height), "--at", std::to_string(x) + "," + std::to_string(y)};
	}

	void Place(int x, int y) { SDL_SetWindowPosition(s_window, x, y); }

	std::string ProgramFolder()
	{
		std::string folder = SDL_GetBasePath() ? SDL_GetBasePath() : "./";
		std::replace(folder.begin(), folder.end(), '\\', '/');
		while (folder.size() > 1 && folder.back() == '/')
			folder.pop_back();
		return folder;
	}

#ifndef _WIN32
	void Introduce() {}
	std::string VolumeLabel(const std::string&) { return {}; }
#endif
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

	VkSurfaceKHR CreateDisplaySurface(VkInstance instance, std::string& error, VkExtent2D)
	{
		VkSurfaceKHR surface = VK_NULL_HANDLE;
		if (!pcapp::Window() || !SDL_Vulkan_CreateSurface(pcapp::Window(), instance, nullptr, &surface))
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
	bool HighFrameRate() { return pcapp::s_refreshMillihertz > 100000; }
	void SetOutputRefresh(uint32_t) {}
	uint32_t OutputRefresh() { return pcapp::s_refreshMillihertz; }
	bool SetFramePacing(int refreshes)
	{
		s_pacing = refreshes;
		return false;
	}
	int FramePacing() { return s_pacing; }
	void SetFrameGenerationActive(bool, int) {}
}
