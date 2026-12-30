// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux for PC: the launcher's Host (port/frontend/shell.h), host_ps5.cpp's on the console.
// It draws in the app's window through the system's Vulkan driver, at the window's size in pixels, from
// the app's assets/ui, with the system's own fonts for the scripts Lexend lacks; each frame it takes the
// window's events, and a window closed ends the app (what the launcher keeps is saved as it changes).
#include "app.h"
#include "../../port/frontend/shell.h"
#include "../../port/app/catalog.h"
#include "../../port/app/paths.h"
#include "../../port/platform/platform.h"
#include "../../port/ps5/log.h"
#include "../../port/ps5/vulkan_display.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace
{
	// The system's fonts for what Lexend lacks, one regular face a script, as the console's own fonts are:
	// Cyrillic and Greek, Japanese, Korean, Chinese, Thai, Arabic. A Linux desktop's fontconfig says which
	// it has (a Flatpak's sees the host's); the others keep theirs in known places
	std::vector<std::string> FallbackFonts()
	{
		std::vector<std::string> fonts;
		// first, the buttons and keys of every controller (pc/ui/prompts.ttf, controllers.h)
		const std::string prompts = ps5paths::Assets() + "/ui/fonts/prompts.ttf";
		auto add = [&](const std::string& file) {
			std::error_code ec;
			if (!file.empty() && std::filesystem::is_regular_file(file, ec) && std::find(fonts.begin(), fonts.end(), file) == fonts.end())
				fonts.push_back(file);
		};
		add(prompts);
#if defined(_WIN32)
		const std::string folder = std::string(std::getenv("WINDIR") ? std::getenv("WINDIR") : "C:\\Windows") + "\\Fonts\\";
		for (const char* name : {"segoeui.ttf", "YuGothM.ttc", "meiryo.ttc", "malgun.ttf", "msyh.ttc", "msjh.ttc", "LeelawUI.ttf", "tahoma.ttf"})
			add(folder + name);
#elif defined(__APPLE__)
		for (const char* file : {"/System/Library/Fonts/Helvetica.ttc", "/System/Library/Fonts/ヒラギノ角ゴシック W3.ttc", "/System/Library/Fonts/AppleSDGothicNeo.ttc",
				 "/System/Library/Fonts/PingFang.ttc", "/System/Library/Fonts/Supplemental/Thonburi.ttc", "/System/Library/Fonts/Thonburi.ttc",
				 "/System/Library/Fonts/GeezaPro.ttc", "/System/Library/Fonts/Supplemental/GeezaPro.ttc"})
			add(file);
#elif defined(__ANDROID__)
		for (const char* file : {"/system/fonts/Roboto-Regular.ttf", "/system/fonts/NotoSansCJK-Regular.ttc", "/system/fonts/NotoSansThai-Regular.ttf",
				 "/system/fonts/NotoNaskhArabic-Regular.ttf", "/system/fonts/NotoNaskhArabicUI-Regular.ttf"})
			add(file);
#else
		for (const char* language : {"ru", "el", "ja", "ko", "zh-cn", "zh-tw", "th", "ar"})
			if (FILE* match = popen((std::string("fc-match -f '%{file}' ':lang=") + language + ":style=Regular' 2>/dev/null").c_str(), "r"))
			{
				char path[4096] = {};
				const size_t got = std::fread(path, 1, sizeof(path) - 1, match);
				pclose(match);
				add(std::string(path, got));
			}
		// without fontconfig: the folders the distributions keep Noto in
		if (fonts.size() <= 1)
			return {prompts, "/usr/share/fonts/truetype/noto", "/usr/share/fonts/opentype/noto", "/usr/share/fonts/noto", "/usr/share/fonts/noto-cjk",
				"/usr/share/fonts/google-noto-vf", "/usr/share/fonts/google-noto-sans-cjk-fonts"};
#endif
		return fonts;
	}
}

namespace ps5shell
{
	Host DefaultHost()
	{
		Host host;
		host.getInstanceProcAddr = ps5vk::GetInstanceProcAddr();
		host.target = [] {
			ui::Target target;
			int width = 1920, height = 1080;
			if (SDL_Window* window = pcapp::Window())
				SDL_GetWindowSizeInPixels(window, &width, &height);
			target.width = (uint32_t)width;
			target.height = (uint32_t)height;
			target.instanceExtensions = ps5vk::SurfaceExtensions();
			target.createSurface = [](VkInstance instance, std::string& error) { return ps5vk::CreateDisplaySurface(instance, error); };
#ifdef PLAYTENDEUX_DEBUG
			// a scripted run draws with the monitor off too, which otherwise takes a frame every so often
			// (script.cpp keeps the pace)
			if (std::getenv("PLAYTENDEUX_SCRIPT"))
				target.presentMode = VK_PRESENT_MODE_IMMEDIATE_KHR;
#endif
			target.size = [](uint32_t& width, uint32_t& height) { pcapp::SizeInPixels(width, height); };
			std::error_code ec;
			std::filesystem::create_directories(ps5paths::Cache(), ec);
			target.pipelineCache = ps5paths::Cache() + "/ui-pipelines.bin";
			return target;
		};
		host.assets = ps5paths::Assets() + "/ui";
		host.fontFolders = FallbackFonts();
		host.clock = [] { return platform::Microseconds() / 1e6; };
		host.afterFrame = [] {
			if (pcapp::PumpEvents())
			{
				// minimized: nothing is drawn (ui::Gfx), so the frames wait here rather than spin
				uint32_t width = 0, height = 0;
				pcapp::SizeInPixels(width, height);
				if (!width || !height)
					SDL_Delay(50);
				return;
			}
			// the window closed: the library's counts and play times kept, then gone (the GPU's work and the
			// window with the process: a swapchain is still up on it)
			ps5log::Line("[window] closed");
			ps5catalog::Save();
			ps5log::FlushAll();
			std::_Exit(0);
		};
		return host;
	}
}
