// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
#include "session.h"

#include "eden/ingame.h"

#include "common/logging.h"
#include "common/settings.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <string_view>

namespace pceden
{
	namespace
	{
		using ::Settings::values;

		// "a|b|c" and "a:1,b:2" taken apart
		std::vector<std::string> Parts(const std::string& text, char between)
		{
			std::vector<std::string> parts;
			for (size_t at = 0; at < text.size();)
			{
				const size_t end = std::min(text.find(between, at), text.size());
				if (end > at)
					parts.push_back(text.substr(at, end - at));
				at = end + 1;
			}
			return parts;
		}
		std::map<std::string, std::string> Packed(const std::string& text)
		{
			std::map<std::string, std::string> packed;
			for (const std::string& part : Parts(text, ','))
				if (const size_t colon = part.find(':'); colon != std::string::npos)
					packed[part.substr(0, colon)] = part.substr(colon + 1);
			return packed;
		}

		template<size_t N>
		int Place(const std::string& name, const char* const (&names)[N], int otherwise)
		{
			for (size_t i = 0; i < N; i++)
				if (name == names[i])
					return (int)i;
			return otherwise;
		}
	}

	std::string Session::Of(const std::string& name, const std::string& otherwise) const
	{
		const auto found = settings.find(name);
		return found == settings.end() ? otherwise : found->second;
	}
	int Session::Number(const std::string& name, int otherwise) const
	{
		const auto found = settings.find(name);
		return found == settings.end() || found->second.empty() ? otherwise : std::atoi(found->second.c_str());
	}

	Session Read(int argc, const char* const* argv)
	{
		Session session;
		for (int i = 0; i + 1 < argc; i++)
		{
			const std::string_view word = argv[i];
			if (word == "--rom")
				session.rom = argv[++i];
			else if (word == "--set")
			{
				const std::string setting = argv[++i];
				const size_t equals = setting.find('=');
				if (equals == std::string::npos)
					continue;
				const std::string name = setting.substr(0, equals), value = setting.substr(equals + 1);
				if (name == "games_folder")
					session.gamesFolder = value;
				else if (name == "addon_files")
					session.addOns = Parts(value, '|');
				else if (name.starts_with("eden."))
					session.edens.emplace_back(name.substr(5), value);
				else
					session.settings[name] = value;
			}
		}
		return session;
	}

	int ControllerOf(const Session& session)
	{
		static constexpr const char* kNames[] = {"pro", "handheld", "dual_joycons", "left_joycon", "right_joycon"};
		return Place(session.Of("controller"), kNames, -1);
	}

	std::vector<int> ButtonsOf(const Session& session)
	{
		static constexpr const char* kGame[] = {"a", "b", "x", "y", "l", "r", "zl", "zr", "plus", "minus", "left_stick", "right_stick"};
		static constexpr const char* kPad[] = {"cross", "circle", "square", "triangle", "l1", "r1", "l2", "r2", "l3", "r3", "options", "create", "touchpad"};
		static_assert(std::size(kGame) == ps5ingamenx::Settings::kButtons && std::size(kPad) == ps5ingamenx::Settings::kPadButtons);
		const auto packed = Packed(session.Of("mapping"));
		std::vector<int> buttons;
		for (const char* name : kGame)
			if (const auto found = packed.find(name); found != packed.end())
				buttons.push_back(Place(found->second, kPad, -1));
		return buttons;
	}

	void Apply(const Session& session)
	{
		// one game's settings are not the next one's
		for (const auto& [name, setting] : values.linkage.by_key)
		{
			setting->SetGlobal(true);
			setting->LoadString(setting->DefaultToString());
		}

		values.renderer_backend.SetValue(::Settings::RendererBackend::Vulkan);
		// what a game opens of the system's (its error, a profile, an amiibo, a Mii, an album...) is Eden's own, which
		// answers for the player: the system's would ask for its firmware, and for screens of their own
		const auto ours = [](auto&... applets) { (applets.SetValue(::Settings::AppletMode::HLE), ...); };
		ours(values.cabinet_applet_mode, values.error_applet_mode, values.net_connect_applet_mode, values.player_select_applet_mode,
			values.mii_edit_applet_mode, values.photo_viewer_applet_mode, values.offline_web_applet_mode, values.my_page_applet_mode);

		using ::Settings::ResolutionSetup;
		static constexpr const char* kResolutions[] = {"0.5x", "0.75x", "1x", "1.5x", "2x", "3x", "4x"};
		static constexpr ResolutionSetup kSetups[] = {ResolutionSetup::Res1_2X, ResolutionSetup::Res3_4X, ResolutionSetup::Res1X, ResolutionSetup::Res3_2X,
			ResolutionSetup::Res2X, ResolutionSetup::Res3X, ResolutionSetup::Res4X};
		values.resolution_setup.SetValue(kSetups[Place(session.Of("resolution"), kResolutions, 2)]);

		using ::Settings::ScalingFilter;
		static constexpr const char* kFilters[] = {"bilinear", "fsr", "bicubic", "nearest"};
		static constexpr ScalingFilter kScaling[] = {ScalingFilter::Bilinear, ScalingFilter::Fsr, ScalingFilter::Bicubic, ScalingFilter::NearestNeighbor};
		values.scaling_filter.SetValue(kScaling[Place(session.Of("upscaling_filter"), kFilters, 0)]);
		values.fsr_sharpening_slider.SetValue(std::clamp(session.Number("fsr_sharpening", 25), 0, 200));

		using ::Settings::AntiAliasing;
		static constexpr const char* kSmoothing[] = {"none", "fxaa", "smaa"};
		static constexpr AntiAliasing kAntiAliasing[] = {AntiAliasing::None, AntiAliasing::Fxaa, AntiAliasing::Smaa};
		values.anti_aliasing.SetValue(kAntiAliasing[Place(session.Of("anti_aliasing"), kSmoothing, 0)]);

		values.use_docked_mode.SetValue(session.Of("console_mode") == "handheld" ? ::Settings::ConsoleMode::Handheld : ::Settings::ConsoleMode::Docked);
		static constexpr const char* kSpeeds[] = {"100", "150", "200", "300", "unlimited"};
		const int percent = kSpeedLimits[Place(session.Of("speed_limit"), kSpeeds, 0)];
		values.use_speed_limit.SetValue(percent > 0);
		values.speed_limit.SetValue((u16)(percent > 0 ? percent : 100));
		values.volume.SetValue((u8)std::clamp(session.Number("volume", 100), 0, 100));
		values.vibration_enabled.SetValue(session.Of("vibration", "1") == "1");

		// the launcher's languages (ps5eden::kLanguages) as Eden numbers them, each with a region that has it
		static constexpr const char* kLanguages[] = {"en-US", "en-GB", "fr", "fr-CA", "de", "it", "es", "es-419", "pt", "pt-BR", "nl", "ru", "pl", "ja", "ko",
			"zh-Hans", "zh-Hant", "th"};
		static constexpr int kLanguage[] = {1, 12, 2, 13, 3, 4, 5, 14, 9, 17, 8, 10, 18, 0, 7, 15, 16, 19};
		static constexpr int kRegion[] = {1, 2, 2, 1, 2, 2, 2, 1, 2, 1, 2, 2, 2, 0, 5, 4, 6, 1};
		static_assert((int)::Settings::Language::EnglishBritish == 12 && (int)::Settings::Language::ChineseTraditional == 16 &&
			(int)::Settings::Language::Thai == 19 && (int)::Settings::Region::Taiwan == 6);
		const int language = Place(session.Of("language"), kLanguages, 0);
		values.language_index.SetValue((::Settings::Language)kLanguage[language]);
		values.region_index.SetValue((::Settings::Region)kRegion[language]);

		auto performance = Packed(session.Of("performance"));
		static constexpr const char* kMemory[] = {"4Gb", "6Gb", "8Gb"};
		values.memory_layout_mode.SetValue((::Settings::MemoryLayout)Place(performance["memory_layout"], kMemory, 0));
		values.use_asynchronous_shaders.SetValue(performance["async_shaders"] == "1");
		if (performance["fast_gpu"] == "1")
			values.gpu_accuracy.SetValue(::Settings::GpuAccuracy::Low);
		if (performance["unsafe_cpu"] == "1")
			values.cpu_accuracy.SetValue(::Settings::CpuAccuracy::Unsafe);
		if (performance["unsafe_dma"] == "1")
			values.dma_accuracy.SetValue(::Settings::DmaAccuracy::Unsafe);
		if (const auto flushing = performance.find("reactive_flushing"); flushing != performance.end())
			values.use_reactive_flushing.SetValue(flushing->second == "1");
		values.skip_cpu_inner_invalidation.SetValue(performance["skip_invalidation"] == "1");

		// Settings > Emulator's last, over all of it
		for (const auto& [name, value] : session.edens)
		{
			const auto setting = values.linkage.by_key.find(name);
			if (setting == values.linkage.by_key.end())
				LOG_WARNING(Frontend, "no setting is named {}", name);
			else
				setting->second->LoadString(value);
		}
#ifdef PLAYTENDEUX_DEBUG
		if (std::getenv("PLAYTENDEUX_SCRIPT"))
		{
			values.vsync_mode.SetValue(::Settings::VSyncMode::Immediate); // a hidden window's pictures come back slowly: none are waited for
			values.sink_id.SetValue(::Settings::AudioEngine::Sdl3);		  // whose sound SDL_AUDIODRIVER keeps quiet
		}
#endif
		::Settings::UpdateGPUAccuracy();
#ifdef PLAYTENDEUX_LICHII
		values.UpdateRescalingInfo(0);
#else
		::Settings::UpdateRescalingInfo();
#endif
	}
}
