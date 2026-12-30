// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: Cemu's WindowSystem, on the app's one window, as port/ps5/window_system.cpp answers it on
// the PS5: no GamePad window of its own (its picture is the main one, or in a corner: app/ingame.h), no keyboard of
// Cemu's (pc/src/pad.cpp), and its errors in the log, over the game and in the launcher. Built in Cemu's tree
// (pc/cemu/CMakeLists.txt).
#include "app.h"
#include "../../port/app/ingame.h"
#include "../../port/ps5/log.h"
#include "../../port/ps5/notify.h"
#include "../../port/ps5/window.h"
#include "../../port/stream/stream.h"

#include "WindowSystem.h"

#include <atomic>
#include <mutex>

std::atomic_bool g_isGPUInitFinished = false; // Cemu's own main.cpp has it, which is not in the app

namespace
{
	WindowSystem::WindowInfo s_windowInfo;
	std::mutex s_errorMutex;
	std::string s_lastError;

	// The window's size; while it is minimized the last it had, as nothing can be made at none
	void UpdateSizes()
	{
		uint32_t width = 0, height = 0;
		pcapp::LastSize(width, height);
		if (!width || !height)
			return;
		s_windowInfo.width = s_windowInfo.phys_width = (sint32)width;
		s_windowInfo.height = s_windowInfo.phys_height = (sint32)height;
		s_windowInfo.dpi_scale = std::max(0.25, std::min(width / 1920.0, height / 1080.0));
	}

	WindowSystem::WindowHandleInfo Handle()
	{
		WindowSystem::WindowHandleInfo handle{};
		const SDL_PropertiesID properties = SDL_GetWindowProperties(pcapp::Window());
#ifdef _WIN32
		handle.backend = WindowSystem::WindowHandleInfo::Backend::Windows;
		handle.surface = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
#else
		if (void* display = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr))
		{
			handle.backend = WindowSystem::WindowHandleInfo::Backend::Wayland;
			handle.display = display;
			handle.surface = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr);
		}
		else
		{
			handle.backend = WindowSystem::WindowHandleInfo::Backend::X11;
			handle.display = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
			handle.surface = (void*)(uintptr_t)SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
		}
#endif
		return handle;
	}
}

// patches/cemu-pc: whether there is nothing to draw on
bool PS5Cemu_WindowHidden()
{
	uint32_t width = 0, height = 0;
	pcapp::LastSize(width, height);
	return !width || !height;
}

// The remote touch screen's pictures (port/stream): not on a PC yet
bool PS5Cemu_StreamWantFrame()
{
	return false;
}
void PS5Cemu_StreamFrame(const uint8*, sint32, sint32) {}

namespace ps5window
{
	void Initialize(int)
	{
		UpdateSizes();
		s_windowInfo.app_active = true;
		s_windowInfo.is_fullscreen = true; // the picture fills the window, with nothing of Cemu's around it
		s_windowInfo.pad_open = false;
		s_windowInfo.window_main = s_windowInfo.canvas_main = Handle();
	}

	std::string TakeLastError()
	{
		std::lock_guard lock(s_errorMutex);
		return std::exchange(s_lastError, {});
	}
}

namespace WindowSystem
{
	void ShowErrorDialog(std::string_view message, std::string_view title, std::optional<ErrorCategory>)
	{
		ps5log::Line("[error] {}{}{}", title, title.empty() ? "" : ": ", message);
		ps5notify::Send(std::string(message));
		std::lock_guard lock(s_errorMutex);
		s_lastError = std::string(message);
	}

	void Create() {} // the app has its window (pc/src/main.cpp)
	WindowInfo& GetWindowInfo() { return s_windowInfo; }
	void UpdateWindowTitles(bool, bool, double) {}

	void GetWindowSize(int& w, int& h)
	{
		UpdateSizes();
		w = s_windowInfo.width;
		h = s_windowInfo.height;
	}
	void GetWindowPhysSize(int& w, int& h) { GetWindowSize(w, h); }
	void GetPadWindowSize(int& w, int& h) { w = h = 0; }
	void GetPadWindowPhysSize(int& w, int& h) { w = h = 0; }
	double GetWindowDPIScale() { return s_windowInfo.dpi_scale; }
	double GetPadDPIScale() { return 1.0; }
	bool IsPadWindowOpen() { return false; }
	bool IsKeyDown(uint32) { return false; }
	bool IsKeyDown(PlatformKeyCodes) { return false; }
	std::string GetKeyCodeName(uint32) { return {}; }
	bool InputConfigWindowHasFocus() { return false; }
	void NotifyGameLoaded() {}
	void NotifyGameExited() {}
	void RefreshGameList() {}
	bool IsFullScreen() { return true; }
	void CaptureInput(const ControllerState&, const ControllerState&) {}
}
