// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: GameCube and Wii games on Porpoise X, a library in retro/porpoise beside its Dolphin
// (pc/porpoise, tools/pc-emulators.py), as the PS5's app plays it from its core file (port/retro/porpoise_core.h). It
// draws in the app's window and has the app's controllers and sound; its settings, its saves and the session the
// launcher leaves it are the files the PS5's has, in the player's own folder (ps5porpoise::Data).
#include "app.h"
#include "../porpoise/host.h"
#include "../../port/app/lang.h"
#include "../../port/app/paths.h"
#include "../../port/platform/platform.h"
#include "../../port/ps5/log.h"
#include "../../port/ps5/pad.h"
#include "../../port/retro/launch.h"
#include "../../port/retro/library.h"
#include "../../port/retro/porpoise_core.h"
#include "../../port/retro/porpoise_settings.h"
#include "../../port/retro/registry.h"

#include <SDL3/SDL_vulkan.h>

#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <string_view>
#include <vector>

extern "C"
{
	int32_t sceUserServiceGetLoginUserIdList(int32_t* four);
	int32_t scePadReadState(int32_t handle, ps5pad::Data* data);
	int32_t scePadSetVibration(int32_t handle, const uint8_t* motors);
	int32_t scePadSetLightBar(int32_t handle, const uint8_t* colour);
}

namespace ps5porpoise
{
	using ps5cores::Played;
	using ps5lang::Tr;

	namespace
	{
#ifdef _WIN32
		constexpr const char* kLibrary = "/porpoise_core.dll";
#else
		constexpr const char* kLibrary = "/porpoise_core.so";
#endif
		std::string Folder() { return ps5paths::AppDir() + "/retro/porpoise"; }

		// The microphone, for the games that listen: one at a time
		SDL_AudioStream* s_microphone = nullptr;
		int s_grainBytes = 0;

		const PorpoiseHost kHost = {
			kPorpoiseHostVersion,
			[](const char* line) { ps5log::Line("[porpoise] {}", line); },
			[] { return platform::Turn(); },
			[](uint32_t* width, uint32_t* height) { platform::WindowSize(*width, *height); },
			[] {
				const SDL_DisplayMode* const mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(pcapp::Window()));
				return mode && mode->refresh_rate > 1.0f ? (double)mode->refresh_rate : 60.0;
			},
			[](void* instance, const char* name) {
				const auto ask = (void* (*)(void*, const char*))SDL_Vulkan_GetVkGetInstanceProcAddr();
				return ask ? ask(instance, name) : nullptr;
			},
			[](uint32_t* count) { return SDL_Vulkan_GetInstanceExtensions(count); },
			[](void* instance, uint64_t* surface) {
				VkSurfaceKHR made{};
				if (!SDL_Vulkan_CreateSurface(pcapp::Window(), (VkInstance)instance, nullptr, &made))
				{
					ps5log::Line("[porpoise] no surface: {}", SDL_GetError());
					return false;
				}
				*surface = (uint64_t)made;
				return true;
			},
			[](uint32_t microseconds) { platform::Sleep(microseconds); },
			[] { return platform::SystemLanguage(); },
			[](int32_t* four) { return sceUserServiceGetLoginUserIdList(four); },
			[](int32_t user, void* sample) { return scePadReadState(user, (ps5pad::Data*)sample); },
			[](int32_t user, uint8_t large, uint8_t small_) {
				const uint8_t motors[2] = {large, small_};
				scePadSetVibration(user, motors);
			},
			[](int32_t user, uint8_t red, uint8_t green, uint8_t blue) {
				const uint8_t colour[4] = {red, green, blue, 0};
				scePadSetLightBar(user, colour);
			},
			[](uint32_t button) { return ps5pad::LabelOf(button); },
			[](int32_t user, uint32_t grain, uint32_t rate) {
				return (int32_t)(user < 0 ? platform::audio::Open(grain, rate) : platform::audio::OpenPadSpeaker(user, grain, rate));
			},
			[](int32_t port, const void* samples) { return (int32_t)platform::audio::Output(port, (const int16_t*)samples); },
			[](int32_t port) { platform::audio::Close(port); },
			[](uint32_t grain, uint32_t rate) {
				const SDL_AudioSpec spec{SDL_AUDIO_S16, 1, (int)rate};
				if (s_microphone || !(s_microphone = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_RECORDING, &spec, nullptr, nullptr)))
					return -1;
				s_grainBytes = (int)grain * 2;
				SDL_ResumeAudioStreamDevice(s_microphone);
				return 0;
			},
			[](int32_t, void* samples) {
				for (int waited = 0; s_microphone && SDL_GetAudioStreamAvailable(s_microphone) < s_grainBytes; waited++)
				{
					if (waited > 100)
						return 0;
					SDL_Delay(1);
				}
				const int read = s_microphone ? SDL_GetAudioStreamData(s_microphone, samples, s_grainBytes) : -1;
				return read < 0 ? -1 : read / 2;
			},
			[](int32_t) {
				SDL_DestroyAudioStream(s_microphone);
				s_microphone = nullptr;
			},
		};
	}

	bool HasCore(int side)
	{
		std::error_code error;
		return ps5retro::IsRetro(side) && std::string_view(ps5retro::Of(side).runtime) == "retro/porpoise/eboot.bin" &&
			std::filesystem::is_regular_file(Folder() + kLibrary, error);
	}

	Played PlayInApp(int side, const std::string& rom, const ps5cores::Host&, std::string& error)
	{
		if (!HasCore(side))
			return Played::NoCore;
		if (!ps5retro::CanLaunch(side, rom, error))
			return Played::Failed;
		std::vector<std::string> words = ps5retro::LaunchArguments(side, rom, ps5paths::Eboot());
		if (words.empty())
		{
			error = Tr("This game's folder or name can't be used. Move or rename it.");
			return Played::Failed;
		}
		ps5retro::FinishScans();

		const std::string folder = Folder(), data = Data();
		std::error_code ec;
		std::filesystem::create_directories(data + "/logs", ec);
		setenv("PORPOISE_APP_FOLDER", folder.c_str(), 1);
		SDL_SharedObject* const library = SDL_LoadObject((folder + kLibrary).c_str());
		const auto version = library ? (PorpoiseVersion)SDL_LoadFunction(library, "porpoise_version") : nullptr;
		const auto run = library ? (PorpoiseRun)SDL_LoadFunction(library, "porpoise_run") : nullptr;
		const auto why = library ? (PorpoiseError)SDL_LoadFunction(library, "porpoise_error") : nullptr;
		if (!version || !run || !why || version() != kPorpoiseHostVersion)
		{
			ps5log::Line("[porpoise] its library is not usable: {}", library ? "it is of another version" : SDL_GetError());
			error = Tr("The emulator could not be started.");
			return Played::Failed;
		}

		words.insert(words.begin(), "porpoise");
		std::vector<char*> argv;
		for (std::string& word : words)
			argv.push_back(word.data());
		argv.push_back(nullptr);
		// what it writes goes by the working folder (its own porpoise_paths.hpp)
		const std::filesystem::path before = std::filesystem::current_path(ec);
		std::filesystem::current_path(data, ec);
		const int status = run(&kHost, (int)words.size(), argv.data());
		std::filesystem::current_path(before, ec);
		if (status == 0)
			return Played::Ended;
		error = why();
		if (error.empty())
			error = Tr("The game could not be started.");
		return Played::Failed;
	}
}
