// SPDX-License-Identifier: GPL-3.0-or-later
// Settings > Emulator's options on the sides with an emulator of their own (emulator_options.h): each
// emulator's settings that the side's other pages leave out, in the app's words, with its own values
#include "emulator_options.h"
#include "../../app/lang.h"

#include <algorithm>
#include <deque>
#include <string>

namespace ps5shell
{
	using ps5lang::Tr;
	using ps5lang::TrC;
	using ps5lang::TrMark;
	using ps5lang::TrMarkC;

	namespace
	{
		struct Option
		{
			const char* key;   // the emulator's name for it
			const char* label; // (Tr looks up the words marked)
			const char* info;
			const char* group; // its › row on the page
			std::vector<std::pair<const char*, const char*>> values; // what the emulator takes, and its name
			const char* fallback; // the emulator's own value
			const char* context = nullptr; // the values' names' (TrC), where they need one
			int typed = 0; // typed in, no values: its most letters, or ps5libretro::kTypedDate
			bool everyGame = false; // never a game's own: about installs or Artic Base, not a game
		};

		const char* const kOff = TrMark("Off");
		const char* const kOn = TrMark("On");
		// a switch: the emulator's 0 and 1
		std::vector<std::pair<const char*, const char*>> OnOff() { return {{"0", kOff}, {"1", kOn}}; }

		// whole numbers from first to last a step apart, the emulator's own among them, each named as it is (and
		// with the unit given after it): the texts kept as long as the tables that hold them
		std::vector<std::pair<const char*, const char*>> Numbers(int first, int last, int step, int own, const char* unit = "")
		{
			static std::deque<std::string> kept;
			std::vector<int> numbers;
			for (int number = first; number <= last; number += step)
				numbers.push_back(number);
			if (std::find(numbers.begin(), numbers.end(), own) == numbers.end())
				numbers.insert(std::upper_bound(numbers.begin(), numbers.end(), own), own);
			std::vector<std::pair<const char*, const char*>> values;
			for (const int number : numbers)
			{
				const char* value = kept.emplace_back(std::to_string(number)).c_str();
				values.emplace_back(value, *unit ? kept.emplace_back(std::to_string(number) + unit).c_str() : value);
			}
			return values;
		}

		const char* const kGraphics = TrMark("Graphics");
		const char* const kScreens = TrMark("Screens");
		const char* const kSound = TrMark("Sound");
		const char* const kSystem = TrMark("System");
		// tr: Settings > Emulator on the 3DS: the › row of Azahar's Custom layout, the screens' places of your own
		const char* const kCustomLayout = TrMark("Custom layout");

		// Azahar's (its src/common/settings.h): those its Settings has and the 3DS's other pages leave out
		const std::vector<Option>& Azahar()
		{
			static const std::vector<Option> options = {
				{"texture_sampling", TrMark("Texture sampling"), TrMark("How textures are sampled: as the game asks, or always sharp or smooth."),
					kGraphics, {{"0", TrMark("As the game asks")}, {"1", TrMark("Sharp")}, {"2", TrMark("Smooth")}}, "0"},
				{"filter_mode", TrMark("Smooth screens"), TrMark("Smooths the screens as they are scaled to the TV. Off keeps sharp pixels."),
					kGraphics, OnOff(), "1"},
				{"use_integer_scaling", TrMark("Integer scaling"), TrMark("Scales the screens by whole numbers only, for even pixels."),
					kGraphics, OnOff(), "0"},
				{"mono_render_option", TrMark("Eye shown in 2D"), TrMark("Which eye's picture shows while 3D is off."),
					kGraphics, {{"0", TrMark("Left")}, {"1", TrMark("Right")}}, "0"},
				{"swap_eyes_3d", TrMark("Swap the eyes"), TrMark("With 3D on, swaps the left and the right eye's pictures."), kGraphics, OnOff(), "0"},
				{"disable_right_eye_render", TrMark("Skip the right eye"), TrMark("Draws the left eye's picture only. Faster in some games; others may flicker."),
					kGraphics, OnOff(), "0"},
				{"dump_textures", TrMark("Dump textures"), TrMark("Saves each texture to dump/textures, to make texture packs from."),
					kGraphics, OnOff(), "0"},
				{"spirv_shader_gen", TrMark("SPIR-V shaders"), TrMark("Builds the 3DS's shaders as SPIR-V, which is quicker than GLSL."),
					kGraphics, OnOff(), "1"},
				{"disable_spirv_optimizer", TrMark("Skip the SPIR-V optimiser"), TrMark("Much less stutter as shaders build, and barely slower games."),
					kGraphics, OnOff(), "1"},
				{"simulate_3ds_gpu_timings", TrMark("3DS GPU timings"), TrMark("Its GPU takes as long as a 3DS's. Steadies games whose speed follows their frame rate."),
					kGraphics, OnOff(), "0"},
				{"delay_game_render_thread_us", TrMark("Drawing delay"), TrMark("Waits each time the game sends its drawing to the GPU. Fixes a very few games."),
					kGraphics, {{"0", kOff}, {"1000", "1 ms"}, {"2000", "2 ms"}, {"4000", "4 ms"}, {"8000", "8 ms"}, {"16000", "16 ms"}}, "0"},
				{"aspect_ratio", TrMark("Aspect ratio"), TrMark("The screen's shape on the TV with Top screen only."),
					kScreens, {{"0", TrMark("Default")}, {"1", "16:9"}, {"2", "4:3"}, {"3", "21:9"}, {"4", "16:10"}, {"5", TrMark("Stretched")}}, "0"},
				{"screen_top_stretch", TrMark("Stretch the top screen"), TrMark("Fills its place on the TV, whatever its shape."), kScreens, OnOff(), "0"},
				{"screen_bottom_stretch", TrMark("Stretch the bottom screen"), TrMark("Fills its place on the TV, whatever its shape."), kScreens, OnOff(), "0"},
				{"large_screen_proportion", TrMark("Large screen size"), TrMark("How many times larger than the small one, with Large top screen."),
					kScreens, {{"2", "2x"}, {"2.5", "2.5x"}, {"3", "3x"}, {"3.5", "3.5x"}, {"4", "4x"}, {"5", "5x"}, {"6", "6x"}}, "4"},
				{"small_screen_position", TrMark("Small screen position"), TrMark("Where the small screen sits, with Large top screen."),
					kScreens, {{"0", TrMark("Top right")}, {"1", TrMark("Middle right")}, {"2", TrMark("Bottom right")}, {"3", TrMark("Top left")},
						{"4", TrMark("Middle left")}, {"5", TrMark("Bottom left")}, {"6", TrMark("Above")}, {"7", TrMark("Below")}}, "2"},
				// the paddings: Azahar keeps them, in the PS5's 3840 x 2160 pixels, for a stretched screen alone
				{"screen_top_leftright_padding", TrMark("Top screen side margins"), TrMark("With the top screen stretched: the space at its sides, in pixels."),
					kScreens, Numbers(0, 1880, 40, 0, " px"), "0"},
				{"screen_top_topbottom_padding", TrMark("Top screen top and bottom margins"),
					TrMark("With the top screen stretched: the space above and below it, in pixels."), kScreens, Numbers(0, 1040, 40, 0, " px"), "0"},
				{"screen_bottom_leftright_padding", TrMark("Bottom screen side margins"),
					TrMark("With the bottom screen stretched: the space at its sides, in pixels."), kScreens, Numbers(0, 1880, 40, 0, " px"), "0"},
				{"screen_bottom_topbottom_padding", TrMark("Bottom screen top and bottom margins"),
					TrMark("With the bottom screen stretched: the space above and below it, in pixels."), kScreens, Numbers(0, 1040, 40, 0, " px"), "0"},
				{"bg_color", TrMark("Background colour"), TrMark("Behind the screens."),
					kScreens, {{"0,0,0", TrMark("Black")}, {"0.2,0.2,0.2", TrMark("Dark grey")}, {"0.5,0.5,0.5", TrMark("Grey")}, {"1,1,1", TrMark("White")}}, "0,0,0"},
				// Azahar's Custom layout (options.cpp: over Screen layout while on), its screens' places in the PS5's
				// 3840 x 2160 pixels; its own numbers are a 800 x 480 window's
				{"custom_layout", TrMark("Custom layout"), TrMark("Each screen where the rows below put it, over Screen layout. The in-game menu's layout ends it."),
					kCustomLayout, OnOff(), "0"},
				{"custom_top_x", TrMark("Top screen from the left"), TrMark("How far from the TV's left edge the top screen starts, in pixels of 3840."),
					kCustomLayout, Numbers(0, 3760, 80, 0, " px"), "0"},
				{"custom_top_y", TrMark("Top screen from the top"), TrMark("How far from the TV's top edge the top screen starts, in pixels of 2160."),
					kCustomLayout, Numbers(0, 2120, 40, 0, " px"), "0"},
				{"custom_top_width", TrMark("Top screen width"), TrMark("The top screen's width, in pixels. A 3DS's is 400 wide by 240 high."),
					kCustomLayout, Numbers(400, 3840, 80, 800, " px"), "800"},
				{"custom_top_height", TrMark("Top screen height"), TrMark("The top screen's height, in pixels. A 3DS's is 400 wide by 240 high."),
					kCustomLayout, Numbers(240, 2160, 40, 480, " px"), "480"},
				{"custom_bottom_x", TrMark("Bottom screen from the left"), TrMark("How far from the TV's left edge the bottom screen starts, in pixels of 3840."),
					kCustomLayout, Numbers(0, 3760, 80, 80, " px"), "80"},
				{"custom_bottom_y", TrMark("Bottom screen from the top"), TrMark("How far from the TV's top edge the bottom screen starts, in pixels of 2160."),
					kCustomLayout, Numbers(0, 2120, 40, 500, " px"), "500"},
				{"custom_bottom_width", TrMark("Bottom screen width"), TrMark("The bottom screen's width, in pixels. A 3DS's is 320 wide by 240 high."),
					kCustomLayout, Numbers(320, 3840, 80, 640, " px"), "640"},
				{"custom_bottom_height", TrMark("Bottom screen height"), TrMark("The bottom screen's height, in pixels. A 3DS's is 320 wide by 240 high."),
					kCustomLayout, Numbers(240, 2160, 40, 480, " px"), "480"},
				{"custom_second_layer_opacity", TrMark("Bottom screen opacity"), TrMark("How solid the bottom screen is where it covers the top one."),
					kCustomLayout, Numbers(0, 100, 10, 100, "%"), "100"},
				{"enable_realtime_audio", TrMark("Real-time sound"), TrMark("Keeps the sound at full speed when a game slows down. It may crackle."),
					kSound, OnOff(), "0"},
				{"simulate_headphones_plugged", TrMark("Headphones plugged in"), TrMark("The 3DS takes headphones to be plugged in."), kSound, OnOff(), "0"},
				{"init_clock", TrMark("Clock"), TrMark("The 3DS's clock: the PS5's time, or always 1 January 2000 as a game starts."),
					kSystem, {{"0", TrMark("The PS5's time")}, {"1", TrMark("Fixed")}}, "0"},
				{"init_time", TrMark("Fixed date"), TrMark("With Clock on Fixed: the date and time the 3DS starts at, typed as 2000-01-01 00:00."),
					kSystem, {}, "946681277", nullptr, ps5libretro::kTypedDate},
				{"init_time_offset", TrMark("Clock offset, in days"), TrMark("With Clock on the PS5's time: days added to it, or taken away. For games that change with the date."),
					kSystem, {{"-31536000", "-365"}, {"-15552000", "-180"}, {"-7776000", "-90"}, {"-2592000", "-30"}, {"-604800", "-7"}, {"-86400", "-1"},
						{"0", "0"}, {"86400", "+1"}, {"604800", "+7"}, {"2592000", "+30"}, {"7776000", "+90"}, {"15552000", "+180"}, {"31536000", "+365"}}, "0"},
				{"steps_per_hour", TrMark("Pedometer steps an hour"), TrMark("The steps the 3DS's pedometer counts each hour."),
					kSystem, {{"0", "0"}, {"500", "500"}, {"1000", "1000"}, {"2000", "2000"}, {"4000", "4000"}, {"8000", "8000"}}, "0"},
				{"lle_applets", TrMark("The 3DS's own applets"), TrMark("Its own keyboard, Mii Maker and other applets, where they are installed."),
					kSystem, OnOff(), "1"},
				{"apply_region_free_patch", TrMark("Region free"), TrMark("Games from any region start, whatever the 3DS's region."), kSystem, OnOff(), "1"},
				{"plugin_loader_enabled", TrMark("3GX plugins"), TrMark("Loads 3GX plugins from the 3DS's SD card."), kSystem, OnOff(), "0"},
				{"allow_plugin_loader", TrMark("Games may load plugins"), TrMark("A game can turn the plugin loader on itself."), kSystem, OnOff(), "1"},
				{"compress_cia_installs", TrMark("Compress installs"), TrMark("What a CIA installs to the 3DS's SD card takes less room."), kSystem, OnOff(), "0", nullptr, 0, true},
				{"async_fs_operations", TrMark("Files read in the background"), TrMark("Much less stutter as a game reads files; loading can take a little longer."),
					kSystem, OnOff(), "1"},
				{"enable_required_online_lle_modules", TrMark("Online modules"), TrMark("Starts the 3DS's own modules that online play needs. Needs its system files."),
					kSystem, OnOff(), "0"},
				{"use_artic_base_controller", TrMark("3DS as the controller"), TrMark("With Artic Base, the 3DS's own buttons play the game."), kSystem, OnOff(), "0", nullptr, 0, true},
			};
			return options;
		}

		const char* const kOverlay = TrMark("Performance overlay");
		// tr: Settings > Emulator on the Wii U: the › row of Cemu's notices over a game
		const char* const kNotices = TrMark("Notices");
		// a text colour, as Cemu keeps it: red in its lowest byte, then green, blue and alpha (ImGui's)
		std::vector<std::pair<const char*, const char*>> TextColours()
		{
			return {{"ffffffff", TrMark("White")}, {"ff00ffff", TrMark("Yellow")}, {"ff00ff00", TrMark("Green")}, {"ffffff00", TrMark("Cyan")}};
		}
		std::vector<std::pair<const char*, const char*>> TextSizes()
		{
			return {{"50", "50%"}, {"75", "75%"}, {"100", "100%"}, {"125", "125%"}, {"150", "150%"}, {"175", "175%"}, {"200", "200%"}, {"225", "225%"},
				{"250", "250%"}, {"275", "275%"}, {"300", "300%"}};
		}
		std::vector<std::pair<const char*, const char*>> Gammas()
		{
			return {{"1.8", "1.8"}, {"2", "2.0"}, {"2.2", "2.2"}, {"2.4", "2.4"}, {"2.6", "2.6"}};
		}

		// Cemu's (its src/config/CemuConfig.cpp, as its General settings has them) that the Wii U's other pages
		// leave out
		const std::vector<Option>& Cemu()
		{
			static const std::vector<Option> options = {
				{"downscale_filter", TrMark("Downscaling"), TrMark("How the picture is scaled down when the game draws it larger than the TV."),
					kGraphics, {{"0", TrMark("Bilinear")}, {"1", TrMark("Bicubic")}, {"2", TrMark("Bicubic Hermite")}, {"3", TrMark("Nearest neighbour")}}, "0"},
				{"overrideGammaValue", TrMark("Target gamma"), TrMark("The gamma Cemu reproduces. Leave it at 2.2 unless you know your TV's."),
					kGraphics, Gammas(), "2.2"},
				{"userDisplayGamma", TrMark("TV gamma"), TrMark("The TV's own gamma, which Cemu makes up for. sRGB for a TV that shows sRGB, as some do in HDR."),
					kGraphics, {{"0", "sRGB"}, {"1.8", "1.8"}, {"2", "2.0"}, {"2.2", "2.2"}, {"2.4", "2.4"}, {"2.6", "2.6"}}, "2.2"},
				{"overrideAppGammaPreference", TrMark("Ignore the game's gamma"), TrMark("Target gamma, whatever gamma the game asks for."), kGraphics, OnOff(), "0"},
				{"audio_delay", TrMark("Sound delay"), TrMark("More sound is kept ready: later, but steadier when a game slows down. From the next game."),
					kSound, {{"0", "0 ms"}, {"1", "12 ms"}, {"2", "24 ms"}, {"3", "36 ms"}, {"4", "48 ms"}, {"5", "60 ms"}, {"6", "72 ms"}, {"8", "96 ms"},
						{"10", "120 ms"}, {"12", "144 ms"}, {"16", "192 ms"}, {"20", "240 ms"}, {"23", "276 ms"}}, "2"},
				{"portal_volume", TrMark("Portal volume"), TrMark("The sound of a Skylanders portal's speaker, on the TV."),
					kSound, {{"0", "0%"}, {"10", "10%"}, {"20", "20%"}, {"30", "30%"}, {"40", "40%"}, {"50", "50%"}, {"60", "60%"}, {"70", "70%"}, {"80", "80%"},
						{"90", "90%"}, {"100", "100%"}}, "20"},
				{"play_boot_sound", TrMark("Intro sound"), TrMark("Plays the game's intro sound while its shaders build."), kSound, OnOff(), "0"},
				{"overlay.cpu_per_core_usage", TrMark("CPU use per core"), TrMark("Each of the Wii U's CPU cores, under the CPU's use."), kOverlay, OnOff(), "0"},
				{"overlay.vram_usage", TrMark("Graphics memory"), TrMark("How much graphics memory the game uses."), kOverlay, OnOff(), "0"},
				{"overlay.debug", TrMark("Debug details"), TrMark("Cemu's own figures, for finding faults."), kOverlay, OnOff(), "0"},
				{"overlay.text_color", TrMark("Overlay text colour"), TrMark("The colour of the overlay's figures."), kOverlay, TextColours(), "ffffffff"},
				{"overlay.text_scale", TrMark("Overlay text size"), TrMark("The size of the overlay's figures."), kOverlay, TextSizes(), "100"},
				{"notification.controller_profiles", TrMark("Controller profile notices"), TrMark("A notice as each controller profile loads."),
					kNotices, OnOff(), "1"},
				{"notification.controller_battery", TrMark("Low battery notices"), TrMark("A notice when a controller's battery runs low."), kNotices, OnOff(), "0"},
				{"notification.friends", TrMark("Friend notices"), TrMark("A notice as friends come online, with Wii U online play."), kNotices, OnOff(), "1"},
				{"notification.text_color", TrMark("Notice text colour"), TrMark("The colour of Cemu's notices."), kNotices, TextColours(), "ffffffff"},
				{"notification.text_scale", TrMark("Notice text size"), TrMark("The size of Cemu's notices."), kNotices, TextSizes(), "100"},
				{"proxy_server", TrMark("Proxy server"), TrMark("A proxy for Wii U online play, as host:port. Not set: none."), "", {}, "", nullptr, 256},
			};
			return options;
		}

		// melonDS's (its frontend's Config.cpp, as its Firmware settings have them) that the DS's other pages
		// leave out. A DS's own firmware keeps its owner's own, where none is chosen here
		const std::vector<Option>& MelonDs()
		{
			static const std::vector<Option> options = {
				{"Firmware.BirthdayMonth", TrMark("Birthday month"), TrMark("The DS owner's birthday, as games see it."),
					kSystem, {{"1", TrMarkC("month alone", "January")}, {"2", TrMarkC("month alone", "February")}, {"3", TrMarkC("month alone", "March")},
						{"4", TrMarkC("month alone", "April")}, {"5", TrMarkC("month alone", "May")}, {"6", TrMarkC("month alone", "June")},
						{"7", TrMarkC("month alone", "July")}, {"8", TrMarkC("month alone", "August")}, {"9", TrMarkC("month alone", "September")},
						{"10", TrMarkC("month alone", "October")}, {"11", TrMarkC("month alone", "November")}, {"12", TrMarkC("month alone", "December")}},
					"1", "month alone"},
				{"Firmware.BirthdayDay", TrMark("Birthday day"), TrMark("The DS owner's birthday, as games see it."),
					kSystem, {{"1", "1"}, {"2", "2"}, {"3", "3"}, {"4", "4"}, {"5", "5"}, {"6", "6"}, {"7", "7"}, {"8", "8"}, {"9", "9"}, {"10", "10"},
						{"11", "11"}, {"12", "12"}, {"13", "13"}, {"14", "14"}, {"15", "15"}, {"16", "16"}, {"17", "17"}, {"18", "18"}, {"19", "19"},
						{"20", "20"}, {"21", "21"}, {"22", "22"}, {"23", "23"}, {"24", "24"}, {"25", "25"}, {"26", "26"}, {"27", "27"}, {"28", "28"},
						{"29", "29"}, {"30", "30"}, {"31", "31"}}, "1"},
				{"Firmware.FavouriteColour", TrMark("Favourite colour"), TrMark("The DS's colour, which its menus and some games are drawn in."),
					kSystem, {{"0", TrMark("Greyish blue")}, {"1", TrMark("Brown")}, {"2", TrMark("Red")}, {"3", TrMark("Light pink")}, {"4", TrMark("Orange")},
						{"5", TrMark("Yellow")}, {"6", TrMark("Lime")}, {"7", TrMark("Light green")}, {"8", TrMark("Dark green")}, {"9", TrMark("Turquoise")},
						{"10", TrMark("Light blue")}, {"11", TrMark("Blue")}, {"12", TrMark("Dark blue")}, {"13", TrMark("Dark purple")},
						{"14", TrMark("Light purple")}, {"15", TrMark("Dark pink")}}, "0"},
				{"DS.Battery.LevelOkay", TrMark("Battery"), TrMark("How full the DS's battery is, as games see it. A few warn when it is low."),
					kSystem, {{"1", TrMark("Full")}, {"0", TrMark("Low")}}, "1"},
				{"DSi.DSP.HLE", TrMark("DSi sound processor"), TrMark("For DSi games. Accurate runs its own program: slower, with the music Fast leaves silent in some games."),
					kSystem, {{"1", TrMark("Fast")}, {"0", TrMark("Accurate")}}, "1"},
				{"Firmware.Message", TrMark("Message"), TrMark("The DS owner's message, up to 26 letters, as games see it."), kSystem, {}, "", nullptr, 26},
			};
			return options;
		}

		const char* const kCpu = TrMark("CPU");
		// a switch as Eden's config file has it
		std::vector<std::pair<const char*, const char*>> EdenOnOff() { return {{"false", kOff}, {"true", kOn}}; }

		// Eden's (its src/common/settings.h, by the names its config file has them, as its Settings has them)
		// that the Switch's other pages and ProsperoEden leave out; ProsperoEden applies them over its own as
		// the game loads (patches/eden 0033). Its Switch 2 runtime's are the same Eden's (Eglantine)
		const std::vector<Option>& Eden()
		{
			static const std::vector<Option> options = {
				{"aspect_ratio", TrMark("Aspect ratio"), TrMark("The picture's shape. Most games draw 16:9 only, and need a mod for another."),
					kGraphics, {{"0", "16:9"}, {"1", "4:3"}, {"2", "21:9"}, {"3", "16:10"}, {"4", TrMark("Stretched")}}, "0"},
				{"max_anisotropy", TrMark("Anisotropic filtering"), TrMark("Sharper textures seen at an angle."),
					kGraphics, {{"0", TrMark("Automatic")}, {"1", TrMark("Default")}, {"2", "2x"}, {"3", "4x"}, {"4", "8x"}, {"5", "16x"}}, "0"},
				{"frame_pacing_mode", TrMark("Frame pacing"), TrMark("The frame rate frames are paced for, to stutter less."),
					kGraphics, {{"0", TrMark("Automatic")}, {"1", "30 fps"}, {"2", "60 fps"}, {"3", "90 fps"}, {"4", "120 fps"}}, "0"},
				{"gpu_fence_behavior", TrMark("GPU fences"), TrMark("Immediate is fastest. Balanced and Accurate fix some games, a little slower."),
					kGraphics, {{"0", TrMark("Default")}, {"1", TrMark("Immediate")}, {"2", TrMark("Balanced")}, {"3", TrMark("Accurate")}}, "0"},
				{"sync_memory_operations", TrMark("Sync memory operations"), TrMark("Fixes some games, Unreal Engine 4 ones often, a little slower."),
					kGraphics, EdenOnOff(), "false"},
				{"barrier_feedback_loops", TrMark("Barrier feedback loops"), TrMark("Better transparency effects in some games."), kGraphics, EdenOnOff(), "true"},
				{"enable_buffer_history", TrMark("Buffer history"), TrMark("Earlier frames kept for the game: better pictures and steadier speed in some games."),
					kGraphics, EdenOnOff(), "false"},
				{"fix_bloom_effects", TrMark("Fix bloom"), TrMark("Removes the bloom in Burnout."), kGraphics, EdenOnOff(), "false"},
				{"use_video_framerate", TrMark("Videos at their own frame rate"), TrMark("A game's videos play at their own frame rate, not the game's."),
					kGraphics, EdenOnOff(), "false"},
				{"force_max_clock", TrMark("Force maximum clocks"), TrMark("Keeps the GPU busy so its clock stays high. Steadier, and warmer."),
					kGraphics, EdenOnOff(), "false"},
				{"sample_shading_fraction", TrMark("Sample shading"), TrMark("Shades each sample of an anti-aliased edge: smoother, and slower."),
					kGraphics, {{"0", kOff}, {"25", "25%"}, {"50", "50%"}, {"75", "75%"}, {"100", "100%"}}, "0"},
				{"gpu_unswizzle_enabled", TrMark("GPU unswizzle"), TrMark("3D textures decoded on the GPU, faster. Off if a game crashes or glitches."),
					kGraphics, EdenOnOff(), "false"},
				{"gpu_unswizzle_texture_size", TrMark("GPU unswizzle texture size"), TrMark("The largest texture decoded on the GPU; smaller ones the CPU decodes."),
					kGraphics, {{"0", "16 MB"}, {"1", "32 MB"}, {"2", "128 MB"}, {"3", "256 MB"}, {"4", "512 MB"}}, "3"},
				{"gpu_unswizzle_stream_size", TrMark("GPU unswizzle per frame"), TrMark("Texture data decoded each frame: more stutters less as textures load."),
					kGraphics, {{"0", "4 MB"}, {"1", "8 MB"}, {"2", "16 MB"}, {"3", "32 MB"}, {"4", "64 MB"}}, "3"},
				{"gpu_unswizzle_chunk_size", TrMark("GPU unswizzle slices"), TrMark("A 3D texture's slices decoded at once."),
					kGraphics, {{"0", "32"}, {"1", "64"}, {"2", "128"}, {"3", "256"}, {"4", "512"}}, "3"},
				{"audio_muted", TrMark("Mute sound"), TrMark("No game sound."), kSound, EdenOnOff(), "false"},
				{"fast_cpu_time", TrMark("CPU clock"), TrMark("The clock the Switch's CPU says it runs at. Higher lifts some frame rate limits."),
					kCpu, {{"0", TrMark("Normal")}, {"1", TrMark("Boost")}, {"2", TrMark("Overclock")}}, "0"},
				{"use_custom_cpu_ticks", TrMark("Custom CPU ticks"), TrMark("CPU ticks of your own, below."), kCpu, EdenOnOff(), "false"},
				{"cpu_ticks", TrMark("CPU ticks"), TrMark("With Custom CPU ticks on. Higher can be faster, and can hang a game."),
					kCpu, {{"77", "77"}, {"1000", "1000"}, {"4000", "4000"}, {"8000", "8000"}, {"16000", "16000"}, {"21000", "21000"}}, "16000"},
				{"sync_core_speed", TrMark("Sync core speed"), TrMark("The CPU keeps pace with the frame rate: a higher one, at the game's own speed."),
					kCpu, EdenOnOff(), "false"},
				{"cpuopt_unsafe_unfuse_fma", TrMark("Unfuse FMA"), TrMark("With Unsafe CPU on: faster multiply-adds, a little less exact."), kCpu, EdenOnOff(), "true"},
				{"cpuopt_unsafe_reduce_fp_error", TrMark("Faster reciprocals"), TrMark("With Unsafe CPU on: faster estimates, a little less exact."), kCpu, EdenOnOff(), "true"},
				{"cpuopt_unsafe_ignore_standard_fpcr", TrMark("Faster 32-bit vectors"), TrMark("With Unsafe CPU on: 32-bit games' vector maths, in the wrong rounding."),
					kCpu, EdenOnOff(), "true"},
				{"cpuopt_unsafe_inaccurate_nan", TrMark("Inaccurate NaN"), TrMark("With Unsafe CPU on: no NaN checks, faster and less exact."), kCpu, EdenOnOff(), "true"},
				{"cpuopt_unsafe_ignore_global_monitor", TrMark("Ignore the global monitor"), TrMark("With Unsafe CPU on: faster exclusive memory access. Some games hang."),
					kCpu, EdenOnOff(), "true"},
				{"time_zone_index", TrMark("Time zone"), TrMark("The Switch's time zone."),
					kSystem, {{"0", TrMark("Automatic")}, {"1", TrMark("Default")}, {"2", "CET"}, {"3", "CST6CDT"}, {"4", "Cuba"}, {"5", "EET"}, {"6", "Egypt"},
						{"7", "Eire"}, {"8", "EST"}, {"9", "EST5EDT"}, {"10", "GB"}, {"11", "GB-Eire"}, {"12", "GMT"}, {"13", "GMT+0"}, {"14", "GMT-0"},
						{"15", "GMT0"}, {"16", "Greenwich"}, {"17", "Hongkong"}, {"18", "HST"}, {"19", "Iceland"}, {"20", "Iran"}, {"21", "Israel"},
						{"22", "Jamaica"}, {"23", "Japan"}, {"24", "Kwajalein"}, {"25", "Libya"}, {"26", "MET"}, {"27", "MST"}, {"28", "MST7MDT"},
						{"29", "Navajo"}, {"30", "NZ"}, {"31", "NZ-CHAT"}, {"32", "Poland"}, {"33", "Portugal"}, {"34", "PRC"}, {"35", "PST8PDT"},
						{"36", "ROC"}, {"37", "ROK"}, {"38", "Singapore"}, {"39", "Turkey"}, {"40", "UCT"}, {"41", "Universal"}, {"42", "UTC"},
						{"43", "W-SU"}, {"44", "WET"}, {"45", "Zulu"}}, "0"},
				{"custom_rtc", TrMark("Clock's date"), TrMark("The date and time the Switch's clock starts at, typed as 2025-01-31 18:00. Not set: the PS5's time."),
					kSystem, {}, "", nullptr, ps5libretro::kTypedDate},
				{"device_name", TrMark("Console name"), TrMark("The Switch's name, as games and local play see it."), kSystem, {}, "Eden", nullptr, 40},
			};
			return options;
		}

		const char* const kFrameGeneration = TrMark("Frame generation");
		const char* const kControls = TrMark("Controls");
		const char* const kDiagnostics = TrMark("Diagnostics");

		// The Switch's player's own Settings (ProsperoEden's, and the Switch 2's Lichii's) as its file keeps them,
		// given at launch as its own settings, "player." left off (ps5eden::EmulatorSettings: patches/eden 0034,
		// patches/eglantine 0096). The overlay's pieces, a switch each here, are hud.h's bits of one there
		std::vector<Option> Player(bool two)
		{
			const char* const shown = TrMark("Shown on the overlay.");
			std::vector<Option> options = {
				{"player.frame_gen_target", TrMark("Target frame rate"), TrMark("With Frame generation on: the frame rate it makes frames up to. Automatic: the TV's."),
					kFrameGeneration, {{"auto", TrMark("Automatic")}, {"60", "60 fps"}, {"90", "90 fps"}, {"120", "120 fps"}, {"144", "144 fps"}, {"240", "240 fps"}},
					"auto"},
				{"player.frame_gen_multiplier", TrMark("Multiplier"), TrMark("With Frame generation on: how many frames each of the game's becomes."),
					kFrameGeneration, {{"2", "2x"}, {"3", "3x"}, {"4", "4x"}}, "2"},
				{"player.hud_size", TrMark("Size"), TrMark("How large the overlay is drawn."), kOverlay,
					{{"regular", TrMark("Normal")}, {"medium", TrMark("Medium")}, {"large", TrMark("Large")}}, "regular"},
				{"player.hud_corner", TrMark("Corner"), TrMark("Where on the screen it shows."), kOverlay,
					{{"top_left", TrMark("Top left")}, {"top_right", TrMark("Top right")}, {"bottom_left", TrMark("Bottom left")},
						{"bottom_right", TrMark("Bottom right")}}, "top_left"},
				{"player.hud_colors", TrMark("Colours"), TrMark("Each figure in a colour of its own. Off: all in one."), kOverlay, OnOff(), "1"},
				{"player.hud_backend", TrMark("Renderer"), shown, kOverlay, OnOff(), "1"},
				{"player.hud_fps", TrMark("Frame rate"), TrMark("Frames shown each second."), kOverlay, OnOff(), "1"},
				{"player.hud_ms", TrMark("Frame time"), shown, kOverlay, OnOff(), "1"},
				{"player.hud_speed", TrMark("Speed"), shown, kOverlay, OnOff(), "1"},
				{"player.hud_cpu", TrMark("CPU use"), shown, kOverlay, OnOff(), "1"},
				{"player.hud_one_core", TrMark("Busiest CPU core only"), TrMark("CPU use as its busiest core's, the one holding a game back. Off: each core's."),
					kOverlay, OnOff(), "0"},
				{"player.hud_gpu", TrMark("GPU use"), shown, kOverlay, OnOff(), "1"},
				{"player.hud_memory", TrMark("Memory use"), shown, kOverlay, OnOff(), "1"},
				{"player.hud_ping", TrMark("Room ping"), shown, kOverlay, OnOff(), "1"},
				{"player.hud_resolution", TrMark("Game's resolution"), shown, kOverlay, OnOff(), "1"},
				{"player.vibration_strength", TrMark("Vibration strength"), TrMark("How strongly controllers vibrate, of what a game asks for."),
					kControls, {{"25", "25%"}, {"50", "50%"}, {"75", "75%"}, {"100", "100%"}}, "100"},
				{"player.detailed_logging", TrMark("Debug logs"), TrMark("Keeps detailed logs for reporting a problem. Can slow games a little."),
					kDiagnostics, OnOff(), "0"},
				{"player.immediate_logs", TrMark("Logs written at once"), TrMark("Each log line written as it comes, to find a crash. Games stutter while it is on."),
					kDiagnostics, OnOff(), "0"},
			};
			// the Switch 2's: which frame generation (ProsperoEden's own is chosen from the files there are)
			if (two)
				options.insert(options.begin(),
					{"player.frame_gen_type", TrMark("Method"), TrMark("How frames are made. Lossless Scaling needs your own Lossless.dll."),
						kFrameGeneration, {{"fsr3", "AMD FSR 3"}, {"lsfg", "Lossless Scaling"}}, "fsr3"});
			return options;
		}

		// Eden's with its player's, on the Switch's side or the Switch 2's
		const std::vector<Option>& Switch(bool two)
		{
			const auto with = [](bool two) {
				std::vector<Option> options = Eden();
				// the Switch 2's ReShade look, one of the six its Eden comes with (patches/eglantine 0097; the Switch's
				// are on Picture effects, ProsperoEden's own)
				if (two)
					options.push_back(
						{"post_shader_preset", TrMark("ReShade"), TrMark("A ReShade look over the game, one of Eden's own. Applies to the next game."),
							kGraphics, {{"", kOff}, {"Anime", "Anime"}, {"Cinematic", "Cinematic"}, {"Clean", "Clean"}, {"Dreamy", "Dreamy"}, {"Retro", "Retro"},
								{"Vivid", "Vivid"}}, ""});
				for (Option& option : Player(two))
					options.push_back(std::move(option));
				return options;
			};
			static const std::vector<Option> one = with(false), other = with(true);
			return two ? other : one;
		}

		// Cemu's for one game (its src/Cafe/GameProfile/GameProfile.cpp, as its Edit game profile has them), on a
		// Wii U game's own settings: given over the game's own profile as it starts (patches/cemu 0058).
		// Default, the profile's own, or Cemu's where the game has none
		const std::vector<Option>& CemuGame()
		{
			const char* const kDefault = TrMark("Default");
			static const std::vector<Option> options = {
				{"cpuMode", TrMark("CPU mode"), TrMark("How the Wii U's CPU is emulated. Automatic is the multi-core recompiler where it can be."), "",
					{{"", kDefault}, {"4", TrMark("Automatic")}, {"0", TrMark("Single-core interpreter")}, {"1", TrMark("Single-core recompiler")},
						{"3", TrMark("Multi-core recompiler")}}, ""},
				{"threadQuantum", TrMark("Thread quantum"), TrMark("How long each Wii U thread runs before the next, in cycles. For a game that needs another."), "",
					{{"", kDefault}, {"20000", "20000"}, {"45000", "45000"}, {"60000", "60000"}, {"80000", "80000"}, {"100000", "100000"}}, ""},
				{"accurateShaderMul", TrMark("Accurate shader multiplication"), TrMark("Shaders multiply as the Wii U does. Off is faster, and draws some games wrong."), "",
					{{"", kDefault}, {"1", kOn}, {"0", kOff}}, ""},
				{"loadSharedLibraries", TrMark("Shared libraries"), TrMark("Loads the Wii U libraries you put in cores/cemu/cafeLibs."), "",
					{{"", kDefault}, {"1", kOn}, {"0", kOff}}, ""},
				{"startWithPadView", TrMark("GamePad's screen first"), TrMark("The game starts with the GamePad's screen as the main one."), "",
					{{"", kDefault}, {"1", kOn}, {"0", kOff}}, ""},
			};
			return options;
		}

		const std::vector<Option>* Of(ps5launcher::System side)
		{
			switch (side)
			{
			case ps5launcher::System::WiiU: return &Cemu();
			case ps5launcher::System::Nds: return &MelonDs();
			case ps5launcher::System::Switch: return &Switch(false);
			case ps5launcher::System::Switch2: return &Switch(true);
			case ps5launcher::System::N3ds: return &Azahar();
			default: return nullptr;
			}
		}

		// a table's options in the player's language, those a game can have of its own alone for a game's
		std::vector<ps5libretro::CoreOption> Shown(const std::vector<Option>* table, bool forGame = false)
		{
			std::vector<ps5libretro::CoreOption> options;
			if (table)
				for (const Option& option : *table)
				{
					if (forGame && option.everyGame)
						continue;
					ps5libretro::CoreOption shown;
					shown.key = option.key;
					shown.label = Tr(option.label);
					shown.info = Tr(option.info);
					shown.category = *option.group ? Tr(option.group) : ""; // none: on the page itself
					for (const auto& [value, name] : option.values)
						shown.values.emplace_back(value, option.context ? TrC(option.context, name) : Tr(name));
					shown.defaultValue = option.fallback;
					shown.typed = option.typed;
					options.push_back(std::move(shown));
				}
			return options;
		}
	}

	std::vector<ps5libretro::CoreOption> EmulatorOptions(ps5launcher::System side)
	{
		return Shown(Of(side));
	}

	std::vector<ps5libretro::CoreOption> GameOptions(ps5launcher::System side)
	{
		return Shown(side == ps5launcher::System::WiiU ? &CemuGame() : Of(side), true);
	}

	const char* EmulatorTitle(ps5launcher::System side)
	{
		switch (side)
		{
		case ps5launcher::System::WiiU: return "Cemu";
		case ps5launcher::System::N3ds: return "Azahar";
		case ps5launcher::System::Nds: return "melonDS";
		case ps5launcher::System::Switch: return "Eden";
		case ps5launcher::System::Switch2: return "Lichii";
		default: return "";
		}
	}
}
