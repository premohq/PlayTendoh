// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: the classics' emulators (port/libretro/core.h). The console's app has them all linked in it
// (port/libretro/cores.cpp); here each is a library of its own in cores/, as its project builds it for a PC
// (tools/pc-cores.py), loaded when a side asks for it and let go of when another does or its game has ended, so
// that the next game starts it afresh.
#include "app.h"
#include "../../port/app/paths.h"
#include "../../port/libretro/core.h"
#include "../../port/libretro/plays.h"
#include "../../port/libretro/session.h"
#include "../../port/ps5/log.h"
#include "../../port/retro/registry.h"

#include <filesystem>
#include <map>
#include <utility>

namespace ps5libretro
{
	namespace
	{
#ifdef _WIN32
		constexpr const char* kEnding = "_libretro.dll";
#elif defined(__APPLE__)
		constexpr const char* kEnding = "_libretro.dylib";
#else
		constexpr const char* kEnding = "_libretro.so";
#endif
		SDL_SharedObject* s_library = nullptr;
		std::string s_name;
		Core s_core{};

		// Its file: beside the program, or in lib/playtendeux of an install (a Linux package's)
		const std::string& File(std::string_view name)
		{
			static std::map<std::string, std::string, std::less<>> found;
			if (const auto known = found.find(name); known != found.end())
				return known->second;
			std::string& file = found[std::string(name)];
			std::error_code ec;
			for (const std::string& folder : {ps5paths::AppDir() + "/cores", pcapp::ProgramFolder() + "/cores", pcapp::ProgramFolder() + "/../lib/playtendeux/cores"})
				if (const std::string path = folder + "/" + std::string(name) + kEnding; std::filesystem::is_regular_file(path, ec))
				{
					file = path;
					break;
				}
			return file;
		}

		template <class Function>
		bool Take(Function& function, const char* name)
		{
			function = (Function)SDL_LoadFunction(s_library, name);
			return function != nullptr;
		}

		// All of its entry points, or none: a core is never run by half
		bool Entries()
		{
			Core& c = s_core;
			c = {};
			c.name = s_name.c_str();
			const bool whole = Take(c.init, "retro_init") && Take(c.deinit, "retro_deinit") && Take(c.apiVersion, "retro_api_version") &&
				Take(c.getSystemInfo, "retro_get_system_info") && Take(c.getSystemAvInfo, "retro_get_system_av_info") &&
				Take(c.setEnvironment, "retro_set_environment") && Take(c.setVideoRefresh, "retro_set_video_refresh") &&
				Take(c.setAudioSample, "retro_set_audio_sample") && Take(c.setAudioSampleBatch, "retro_set_audio_sample_batch") &&
				Take(c.setInputPoll, "retro_set_input_poll") && Take(c.setInputState, "retro_set_input_state") &&
				Take(c.setControllerPortDevice, "retro_set_controller_port_device") && Take(c.reset, "retro_reset") && Take(c.run, "retro_run") &&
				Take(c.serializeSize, "retro_serialize_size") && Take(c.serialize, "retro_serialize") && Take(c.unserialize, "retro_unserialize") &&
				Take(c.loadGame, "retro_load_game") && Take(c.unloadGame, "retro_unload_game") && Take(c.getMemoryData, "retro_get_memory_data") &&
				Take(c.getMemorySize, "retro_get_memory_size");
			Take(c.cheatReset, "retro_cheat_reset");
			Take(c.cheatSet, "retro_cheat_set");
			Take(c.ereaderQueueCard, "retro_ereader_queue_card"); // mGBA's alone (patches/libretro/mgba)
			return whole;
		}

		void LetGo()
		{
			if (s_library)
				SDL_UnloadObject(s_library);
			s_library = nullptr;
			s_name.clear();
			s_core = {};
		}
	}

	const Core* Find(std::string_view name)
	{
		if (s_library && s_name == name)
			return &s_core;
		const std::string& file = File(name);
		if (file.empty() || Loaded()) // a game runs on another: it stays
			return nullptr;
		LetGo();
		s_library = SDL_LoadObject(file.c_str());
		s_name = name;
		if (!s_library || !Entries())
		{
			ps5log::Line("[retro] {} is not usable: {}", file, SDL_GetError());
			LetGo();
			return nullptr;
		}
		return &s_core;
	}

	bool Plays(int side)
	{
		return ps5retro::IsRetro(side) && *ps5retro::Of(side).core && !File(ps5retro::Of(side).core).empty();
	}

	const char* CoreTitle(int side)
	{
		static constexpr std::pair<std::string_view, const char*> kTitles[] = {{"mesen", "Mesen"}, {"mesens", "Mesen-S"}, {"mgba", "mGBA"},
			{"beetlevb", "Beetle VB"}, {"pokemini", "PokeMini"}, {"paralleln64", "ParaLLEl-N64"}};
		if (ps5retro::IsRetro(side))
			for (const auto& [core, title] : kTitles)
				if (core == ps5retro::Of(side).core)
					return title;
		return "";
	}
}

namespace pcapp
{
	void LetGoOfCore()
	{
		if (!ps5libretro::Loaded())
			ps5libretro::LetGo();
	}
}
