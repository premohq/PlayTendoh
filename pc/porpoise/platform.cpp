// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: Porpoise X's platform, in the place of its own desktop's (desktop/porpoise_platform.cpp: a window,
// controllers and sound through SDL). Here each is the app's (host.h), and so are its keys, its controllers' settings
// and full screen. The console calls Porpoise's shared code makes are the ones its desktop's answers.
#include "host.h"

#include <SDL3/SDL_vulkan.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include "gba_stream.hpp"
#include "porpoise_core.hpp"
#include "porpoise_jailbreak.hpp"
#include "porpoise_netfs.hpp"
#include "porpoise_paths.hpp"
#include "porpoise_platform.hpp"
#include "porpoise_vk.hpp"
#include "trace.hpp"
#include "ui_gfx.hpp"
#include "ui_i18n.hpp"

int porpoise_main(int argc, char** argv); // porpoise_main.cpp's

namespace
{
	const PorpoiseHost* s_host = nullptr;
	std::atomic<bool> s_closed{false};
	uint32_t s_width = 0, s_height = 0;
	std::string s_error;
}

// -- the window, as Porpoise's drawing asks SDL for it (include/SDL3) ----------------------------------

bool SDL_Vulkan_CreateSurface(SDL_Window*, VkInstance instance, const VkAllocationCallbacks*, VkSurfaceKHR* surface)
{
	uint64_t made = 0;
	if (!s_host->vulkanSurface(instance, &made))
		return false;
	*surface = (VkSurfaceKHR)made;
	return true;
}
const char* const* SDL_Vulkan_GetInstanceExtensions(Uint32* count) { return s_host->vulkanExtensions(count); }
bool SDL_GetWindowSizeInPixels(SDL_Window*, int* width, int* height)
{
	uint32_t w = 0, h = 0;
	s_host->size(&w, &h);
	*width = (int)w, *height = (int)h;
	return true;
}
const char* SDL_GetError() { return "the app has no surface for it"; }

namespace porpoise
{
	const std::string& files_folder()
	{
		// from the environment, as the PS5's core file has it: asked for as the library is loaded, before it has a host
		static const std::string folder = [] {
			const char* const named = std::getenv("PORPOISE_APP_FOLDER");
			return std::string(named ? named : ".");
		}();
		return folder;
	}
}

namespace porpoise::platform
{
	bool init(int, char**)
	{
		s_host->size(&s_width, &s_height);
		return true;
	}
	void pump()
	{
		if (!s_host->turn())
			s_closed = true;
	}
	bool quit_requested() { return s_closed; }
	SDL_Window* window() { return reinterpret_cast<SDL_Window*>(&s_closed); } // there is one, and only the app has it
	bool take_resized()
	{
		uint32_t width = 0, height = 0;
		s_host->size(&width, &height);
		if (width == s_width && height == s_height)
			return false;
		s_width = width, s_height = height;
		return true;
	}
	double display_hz() { return s_host->hertz(); }
	std::string absolute(const std::string& path)
	{
		std::error_code error;
		std::string whole = std::filesystem::absolute(path, error).lexically_normal().generic_string();
		while (whole.size() > 3 && whole.back() == '/')
			whole.pop_back();
		return error ? path : whole;
	}
	void set_in_game(bool) {}
	void shutdown() {}
	// its folder browser's: the app has its own, and shows this one nowhere
	std::vector<std::string> drives() { return {}; }
	std::vector<std::pair<std::string, std::string>> user_folders() { return {}; }
}

extern "C"
{
	VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance instance, const char* name)
	{
		return reinterpret_cast<PFN_vkVoidFunction>(s_host->vulkan(instance, name));
	}

	// -- the controllers ---------------------------------------------------------------------------------
	int32_t sceUserServiceInitialize(const void*) { return 0; }
	int32_t sceUserServiceGetLoginUserIdList(int32_t* ids) { return s_host->users(ids); }
	int32_t sceUserServiceGetInitialUser(int32_t* user)
	{
		int32_t ids[4] = {-1, -1, -1, -1};
		s_host->users(ids);
		*user = ids[0];
		return ids[0] < 0 ? -1 : 0;
	}
	int32_t scePadInit() { return 0; }
	int32_t scePadOpen(int32_t user, int32_t, int32_t, const void*)
	{
		int32_t ids[4] = {-1, -1, -1, -1};
		s_host->users(ids);
		return user >= 0 && std::find(ids, ids + 4, user) != ids + 4 ? user : -1;
	}
	int32_t scePadGetHandle(int32_t user, int32_t, int32_t) { return scePadOpen(user, 0, 0, nullptr); }
	int32_t scePadClose(int32_t) { return 0; }
	int32_t scePadRead(int32_t handle, void* samples, int32_t capacity)
	{
		return capacity < 1 ? 0 : s_host->padRead(handle, samples) == 0 ? 1 : -1;
	}
	int32_t scePadSetVibration(int32_t handle, const uint8_t* motors)
	{
		s_host->padShake(handle, motors[0], motors[1]);
		return 0;
	}
	int32_t scePadSetVibrationMode(int32_t, int32_t) { return 0; }
	int32_t scePadSetLightBar(int32_t handle, const uint8_t* colour)
	{
		s_host->padLight(handle, colour[0], colour[1], colour[2]);
		return 0;
	}
	int32_t scePadResetLightBar(int32_t) { return 0; }
	int32_t scePadSetTriggerEffect(int32_t, const void*) { return 0; }
	int32_t scePadSetMotionSensorState(int32_t, bool) { return 0; }

	// -- sound, and the microphone, whose calls porpoise_mic.cpp looks up by name ------------------------
	int32_t sceAudioOutInit() { return 0; }
	int32_t sceAudioOutOpen(int32_t user, int32_t type, int32_t, uint32_t grain, uint32_t rate, uint32_t format)
	{
		const bool speaker = type == 4;
		if (type != 0 && !speaker)
			return -1;
		if (speaker != ((format & 0xff) == 0)) // the one channel is the controller's speaker's, and two the TV's
			return -1;
		return s_host->soundOpen(speaker ? user : -1, grain, rate);
	}
	int32_t sceAudioOutOutput(int32_t port, const void* samples) { return samples ? s_host->soundOut(port, samples) : 0; }
	int32_t sceAudioOutClose(int32_t port)
	{
		s_host->soundClose(port);
		return 0;
	}
	static int32_t MicOpen(int32_t, uint32_t, uint32_t, uint32_t grain, uint32_t rate, uint32_t) { return s_host->micOpen(grain, rate); }
	static int32_t MicRead(int32_t port, void* samples) { return s_host->micRead(port, samples); }
	static int32_t MicClose(int32_t port)
	{
		s_host->micClose(port);
		return 0;
	}
	int sceSysmoduleLoadModuleInternal(uint32_t) { return 0; }
	int sceKernelLoadStartModule(const char* path, size_t, const void*, uint32_t, void*, int* result)
	{
		if (result)
			*result = 0;
		return path && std::strstr(path, "AudioIn") ? 1 : -1;
	}
	int sceKernelDlsym(int, const char* name, void** address)
	{
		*address = !std::strcmp(name, "sceAudioInOpen") ? reinterpret_cast<void*>(&MicOpen) :
			!std::strcmp(name, "sceAudioInInput")		? reinterpret_cast<void*>(&MicRead) :
			!std::strcmp(name, "sceAudioInClose")		? reinterpret_cast<void*>(&MicClose) :
														  nullptr;
		return *address ? 0 : -1;
	}

	// -- the system ----------------------------------------------------------------------------------------
	int32_t sceKernelUsleep(uint32_t microseconds)
	{
		s_host->sleep(microseconds);
		return 0;
	}
	int sceKernelGetCurrentCpu() { return 0; }
	int sceSystemServiceHideSplashScreen() { return 0; }
	int sceSystemServiceParamGetInt(int param, int* value)
	{
		const int32_t language = param == 1 ? s_host->language() : -1;
		if (language < 0)
			return -1;
		*value = language;
		return 0;
	}
	int sceSystemServiceLoadExec(const char*, const char* const*) { return -1; } // leaving is porpoise_run's return

	// -- Dolphin, a library beside this one ------------------------------------------------------------------
	void* ps5_core_dlopen(const char* path, int)
	{
#ifdef _WIN32
		const std::filesystem::path file(path);
		return reinterpret_cast<void*>(LoadLibraryExW(file.wstring().c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));
#else
		return dlopen(path, RTLD_NOW | RTLD_LOCAL);
#endif
	}
	void* ps5_core_dlsym(void* library, const char* name)
	{
#ifdef _WIN32
		return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(library), name));
#else
		return dlsym(library, name);
#endif
	}
	int ps5_core_dlclose(void* library)
	{
#ifdef _WIN32
		return FreeLibrary(reinterpret_cast<HMODULE>(library)) ? 0 : -1;
#else
		return dlclose(library);
#endif
	}
	char* ps5_core_dlerror()
	{
		static char text[256];
#ifdef _WIN32
		const DWORD code = GetLastError();
		if (!FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0, text, sizeof text, nullptr))
			std::snprintf(text, sizeof text, "error %lu", (unsigned long)code);
#else
		const char* const why = dlerror();
		std::snprintf(text, sizeof text, "%s", why ? why : "unknown");
#endif
		return text;
	}

	// the console's diagnostics and its cores
	void ps5_vulkan_profile_init() {}
	void ps5_crash_report_install() {}
	void ps5_core_threads_start() {}
	void ps5_sampler_start() {}
	void ps5_open_permissions() {}
	void ps5_memory_report(const char*, size_t, int) {}
	void ps5_core_threads_set_affinity(unsigned long long) {}
}

// The console's sandbox: a PC's folders are all in reach
namespace porpoise::jailbreak
{
	bool data_reachable() { return true; }
	void prepare() {}
	bool ensure() { return true; }
	bool data_visible() { return true; }
	bool stay_wanted() { return false; }
	void set_stay(bool) {}
	std::string closed_last() { return {}; }
	void forget_closed() {}
	void stage(const char*) {}
	void survived() {}
	bool root_put_back() { return false; }
}

// A network share's file (porpoise_netfs.hpp): none here, as in its own desktop's
namespace porpoise::netfs
{
	bool stat(const std::string&, bool*, std::uint64_t*, std::int64_t*) { return false; }
}

// The Game Boy Advance's screen in a browser (gba_stream.cpp, and libmgba in Dolphin): not here yet
namespace porpoise::gba_stream
{
	void start() {}
	void stop() {}
	void set_verbose(bool) {}
	void set_ports(unsigned) {}
	bool want_frame(int) { return false; }
	void submit(int, const std::uint16_t*, unsigned, unsigned) {}
	std::uint16_t keys(int) { return 0; }
	bool take_reset(int) { return false; }
	bool take_disconnect(int) { return false; }
}

// -- the buttons, as the controller in hand has them ---------------------------------------------------------

namespace
{
	const char* ButtonName(porpoise::ui::Glyph glyph)
	{
		using porpoise::ui::Glyph;
		static constexpr std::pair<Glyph, uint32_t> kButtons[] = {{Glyph::Cross, 0x4000}, {Glyph::Circle, 0x2000}, {Glyph::Square, 0x8000},
			{Glyph::Triangle, 0x1000}, {Glyph::L1, 0x400}, {Glyph::R1, 0x800}, {Glyph::L2, 0x100}, {Glyph::R2, 0x200}, {Glyph::L3, 2}, {Glyph::R3, 4},
			{Glyph::Options, 8}, {Glyph::Create, 1}, {Glyph::TouchPad, 0x100000}}; // the console's own bits (scePad)
		static thread_local std::string s_names[std::size(kButtons)];
		for (size_t i = 0; i < std::size(kButtons); i++)
			if (kButtons[i].first == glyph)
				return (s_names[i] = s_host->buttonName(kButtons[i].second)).c_str();
		return nullptr;
	}

	// Its English sentences name the DualSense and its Cross button (its other languages' stay as they are)
	const std::string& Words(const std::string& english)
	{
		const char* const cross = ButtonName(porpoise::ui::Glyph::Cross);
		if (!*cross || (english.find("DualSense") == std::string::npos && english.find("Cross") == std::string::npos))
			return english;
		static thread_local std::unordered_map<std::string, std::string> s_made; // a sentence each, for each of its button's names
		const auto [made, fresh] = s_made.try_emplace(std::string(cross) + "\n" + english, english);
		if (fresh)
		{
			std::string& text = made->second;
			const auto change = [&](std::string_view from, const std::string& to) {
				for (size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size())
				{
					if (at + from.size() < text.size() && std::isalpha((unsigned char)text[at + from.size()]))
					{
						at++; // the beginning of another word
						continue;
					}
					text.replace(at, from.size(), to);
				}
			};
			if (text.starts_with("DualSense"))
				text.replace(0, 9, "Controller");
			change("DualSense", "controller");
			change("Cross", cross);
		}
		return made->second;
	}
}

// -- the library's own three functions (host.h) ------------------------------------------------------------

#ifdef _WIN32
#define PORPOISE_EXPORT extern "C" __declspec(dllexport)
#else
#define PORPOISE_EXPORT extern "C" __attribute__((visibility("default")))
#endif

PORPOISE_EXPORT uint32_t porpoise_version() { return kPorpoiseHostVersion; }
PORPOISE_EXPORT const char* porpoise_error() { return s_error.c_str(); }
PORPOISE_EXPORT int porpoise_run(const PorpoiseHost* host, int argc, char** argv)
{
	s_host = host;
	porpoise::ui::g_pc_button = ButtonName;
	porpoise::ui::g_pc_words = Words;
	int status = 0;
	try
	{
		status = porpoise_main(argc, argv);
	}
	catch (const porpoise::Leave& left) // its leave(), from wherever it was
	{
		status = left.status;
	}
	if (status != 0)
		s_error = porpoise::core::last_failure_reason();
	porpoise::vk::release(); // the window is the launcher's again
	ps5::debug::mark("desktop: back to the app");
	std::fflush(nullptr);
	return status;
}
