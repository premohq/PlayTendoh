// SPDX-License-Identifier: GPL-3.0-or-later
// PS5-ECAM: Settings > Emulator's options on the 3DS side, in Azahar's settings (options.h). Each value is
// as Azahar takes it: 0 or 1 for a switch, an enum's number, a number of its own (bg_color: red, green and
// blue from 0 to 1).
#include "options.h"

#include "common/settings.h"

#include <algorithm>
#include <cstdlib>
#include <string_view>
#include <type_traits>

namespace ps5azahar
{
	namespace
	{
		// a number of the setting's type from its text, or its default where there is none
		template <typename Setting>
		void Set(Setting& setting, const std::string* text)
		{
			using Type = std::remove_cvref_t<decltype(setting.GetDefault())>;
			if (!text)
				setting = setting.GetDefault();
			else if constexpr (std::is_same_v<Type, bool>)
				setting = *text == "1";
			else if constexpr (std::is_enum_v<Type>)
				setting = static_cast<Type>(std::strtol(text->c_str(), nullptr, 10));
			else if constexpr (std::is_floating_point_v<Type>)
				setting = static_cast<Type>(std::strtod(text->c_str(), nullptr));
			else
				setting = static_cast<Type>(std::strtoll(text->c_str(), nullptr, 10));
		}
	}

	void ApplyOptions(const std::map<std::string, std::string>& options)
	{
		const auto value = [&](std::string_view key) -> const std::string* {
			const auto found = options.find(std::string(key));
			return found == options.end() ? nullptr : &found->second;
		};
		auto& values = Settings::values;
		// emulator_options.cpp's, in its order
		Set(values.texture_sampling, value("texture_sampling"));
		Set(values.filter_mode, value("filter_mode"));
		Set(values.use_integer_scaling, value("use_integer_scaling"));
		Set(values.mono_render_option, value("mono_render_option"));
		Set(values.swap_eyes_3d, value("swap_eyes_3d"));
		Set(values.disable_right_eye_render, value("disable_right_eye_render"));
		Set(values.dump_textures, value("dump_textures"));
		Set(values.spirv_shader_gen, value("spirv_shader_gen"));
		Set(values.disable_spirv_optimizer, value("disable_spirv_optimizer"));
		Set(values.simulate_3ds_gpu_timings, value("simulate_3ds_gpu_timings"));
		Set(values.delay_game_render_thread_us, value("delay_game_render_thread_us"));
		Set(values.aspect_ratio, value("aspect_ratio"));
		Set(values.screen_top_stretch, value("screen_top_stretch"));
		Set(values.screen_bottom_stretch, value("screen_bottom_stretch"));
		Set(values.large_screen_proportion, value("large_screen_proportion"));
		Set(values.small_screen_position, value("small_screen_position"));
		// the background: three of Azahar's settings, one option
		float rgb[3] = {values.bg_red.GetDefault(), values.bg_green.GetDefault(), values.bg_blue.GetDefault()};
		if (const std::string* color = value("bg_color"))
		{
			const char* at = color->c_str();
			for (float& part : rgb)
			{
				char* end = nullptr;
				part = std::clamp(std::strtof(at, &end), 0.f, 1.f);
				at = *end == ',' ? end + 1 : end;
			}
		}
		values.bg_red = rgb[0];
		values.bg_green = rgb[1];
		values.bg_blue = rgb[2];
		Set(values.enable_realtime_audio, value("enable_realtime_audio"));
		Set(values.simulate_headphones_plugged, value("simulate_headphones_plugged"));
		Set(values.init_clock, value("init_clock"));
		Set(values.steps_per_hour, value("steps_per_hour"));
		Set(values.lle_applets, value("lle_applets"));
		Set(values.apply_region_free_patch, value("apply_region_free_patch"));
		Set(values.plugin_loader_enabled, value("plugin_loader_enabled"));
		Set(values.allow_plugin_loader, value("allow_plugin_loader"));
		Set(values.compress_cia_installs, value("compress_cia_installs"));
		Set(values.async_fs_operations, value("async_fs_operations"));
		Set(values.enable_required_online_lle_modules, value("enable_required_online_lle_modules"));
		Set(values.use_artic_base_controller, value("use_artic_base_controller"));
	}
}
