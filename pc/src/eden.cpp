// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: Switch games on Eden and Switch 2 games on Lichii, a library each in eden/ and lichii/ (pc/eden,
// tools/pc-emulators.py), as the PS5's app plays the Switch's from its core file (port/eden/eden_core.h). Each draws in
// the app's window and has the app's controllers; what the launcher leaves it and what it leaves the launcher are the
// files the PS5's has (port/eden/ingame.h).
#include "app.h"
#include "lichii.h"
#include "../eden/host.h"
#include "../../port/app/lang.h"
#include "../../port/app/paths.h"
#include "../../port/app/system_layout.h"
#include "../../port/eden/eden_core.h"
#include "../../port/eden/library.h"
#include "../../port/eglantine/launch.h"
#include "../../port/platform/platform.h"
#include "../../port/ps5/log.h"
#include "../../port/ps5/pad.h"
#include "../../port/stream/stream.h"

#include <SDL3/SDL_loadso.h>
#include <SDL3/SDL_video.h>

#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <vector>

extern "C"
{
	int32_t sceUserServiceGetLoginUserIdList(int32_t* four);
	int32_t scePadReadState(int32_t handle, ps5pad::Data* data);
	int32_t scePadSetVibration(int32_t handle, const uint8_t* motors);
}

namespace
{
	using ps5cores::Played;
	using ps5lang::Tr;

	// One of the two, and what it has of the player's
	struct Core
	{
		const char* name;	// its own, for the log
		const char* folder; // beside the app
		const char* side;	// whose folders it reads (pc/eden/platform.cpp)

		std::string Library() const
		{
#ifdef _WIN32
			return ps5paths::AppDir() + "/" + folder + "/" + folder + "_core.dll";
#else
			return ps5paths::AppDir() + "/" + folder + "/" + folder + "_core.so";
#endif
		}
		bool There() const
		{
			std::error_code error;
			return std::filesystem::is_regular_file(Library(), error);
		}
	};
	constexpr Core kEden{"Eden", "eden", "switch"}, kLichii{"Lichii", "lichii", "switch2"};

	bool NativeWindow(EdenWindow* window)
	{
		const SDL_PropertiesID properties = SDL_GetWindowProperties(pcapp::Window());
		const auto pointer = [&](const char* name) { return SDL_GetPointerProperty(properties, name, nullptr); };
		if (void* const handle = pointer(SDL_PROP_WINDOW_WIN32_HWND_POINTER))
			*window = {EdenWindow::Windows, nullptr, handle};
		else if (void* const surface = pointer(SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER))
			*window = {EdenWindow::Wayland, pointer(SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER), surface};
		else if (const Sint64 number = SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0))
			*window = {EdenWindow::X11, pointer(SDL_PROP_WINDOW_X11_DISPLAY_POINTER), (void*)(uintptr_t)number};
		else
			return false;
		return true;
	}

	const EdenHost kHost = {
		kEdenHostVersion,
		[](const char* line) { ps5log::Line("[switch] {}", line); },
		[](uint32_t microseconds) { return platform::Wait(microseconds); },
		[](uint32_t* width, uint32_t* height) { platform::WindowSize(*width, *height); },
		NativeWindow,
		[] { return platform::SystemLanguage(); },
		[]() -> const char* const* {
			static const char* s_prompts[11];
			const std::string* const now = platform::ButtonPrompts();
			if (!now)
				return nullptr;
			for (size_t i = 0; i < std::size(s_prompts); i++)
				s_prompts[i] = now[i].c_str();
			return s_prompts;
		},
		[](int32_t* four) { return sceUserServiceGetLoginUserIdList(four); },
		[](int32_t user, void* sample) { return scePadReadState(user, (ps5pad::Data*)sample); },
		[](int32_t user, uint8_t large, uint8_t small_) {
			const uint8_t motors[2] = {large, small_};
			scePadSetVibration(user, motors);
		},
		[](float left, float top, float width, float height) { platform::TouchScreenAt(left, top, width, height); },
		[](float* x, float* y) { return ps5stream::Touch(*x, *y); },
	};

	Played Run(const Core& core, const std::string& own, const std::string& firmware, const ps5emu::Game& game, const ps5settings::Launcher& forGame,
		const std::vector<std::string>& copies, std::string& error)
	{
		const std::vector<std::string> words = ps5eden::GameArguments(game, forGame, copies, false);
		// its folders, as it is loaded: what is in them is the player's (pc/eden/host.h)
		std::error_code ec;
		std::filesystem::create_directories(own + "/user", ec);
		setenv("PLAYTENDEUX_EDEN_ROOT", ps5paths::kDefaultRoot, 1);
		setenv("PLAYTENDEUX_EDEN_APP", ps5paths::AppDir().c_str(), 1);
		setenv("PLAYTENDEUX_EDEN_SIDE", core.side, 1);
		setenv("PLAYTENDEUX_EDEN_FOLDER", (own + "/user").c_str(), 1);
		setenv("PLAYTENDEUX_EDEN_FIRMWARE", firmware.c_str(), 1);
		SDL_SharedObject* const library = SDL_LoadObject(core.Library().c_str());
		const auto version = library ? (EdenVersion)SDL_LoadFunction(library, "eden_version") : nullptr;
		const auto run = library ? (EdenRun)SDL_LoadFunction(library, "eden_run") : nullptr;
		const auto why = library ? (EdenError)SDL_LoadFunction(library, "eden_error") : nullptr;
		if (!version || !run || !why || version() != kEdenHostVersion)
		{
			ps5log::Line("[switch] {}'s library is not usable: {}", core.name, library ? "it is of another version" : SDL_GetError());
			error = Tr("The emulator could not be started.");
			return Played::Failed;
		}
		ps5log::Line("[switch] starting {} in {} ({})", game.name, core.name, game.path.string());
		std::vector<const char*> argv;
		for (const std::string& word : words)
			argv.push_back(word.c_str());
		if (run(&kHost, (int)argv.size(), argv.data()) == 0)
			return Played::Ended;
		error = why();
		if (error.empty())
			error = Tr("The game could not be started.");
		return Played::Failed;
	}
}

namespace ps5eden
{
	bool HasCore() { return kEden.There(); }

	Played PlayInApp(const ps5emu::Game& game, const ps5settings::Launcher& forGame, const std::vector<std::string>& copies, const ps5cores::Host&,
		std::string& error)
	{
		if (!HasCore())
			return Played::NoCore;
		if (!CanStart(game, error))
			return Played::Failed;
		return Run(kEden, ps5paths::Eden(), Files("firmware"), game, forGame, copies, error);
	}
}

namespace ps5eglantine
{
	bool HasCore() { return kLichii.There(); }
	bool Available() { return HasCore(); }

	Played PlayInApp(const ps5emu::Game& game, const ps5settings::Launcher& forGame, const std::vector<std::string>& copies, std::string& error)
	{
		if (!HasCore())
			return Played::NoCore;
		return Run(kLichii, OwnFolder(), ps5eden::Files("firmware", true), game, forGame, copies, error);
	}
}
