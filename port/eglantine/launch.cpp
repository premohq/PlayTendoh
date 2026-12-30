// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
#include "launch.h"
#include "../app/lang.h"
#include "../app/netfs.h"
#include "../app/own_status.h"
#include "../app/paths.h"
#include "../eden/eden.h"
#include "../eden/library.h"
#include "../eden/ingame.h"
#include "../ps5/log.h"

#include <algorithm>
#include <filesystem>
#include <fmt/format.h>

namespace ps5eglantine
{
#ifdef PLAYTENDEUX_DESKTOP // a library the app loads (pc/src/eden.cpp), and parts of the one folder
	std::string DataFolder() { return ps5paths::Folders().Of("system/switch2"); }
	std::string OwnFolder() { return ps5paths::Folders().Of("cores/lichii"); }

	bool KeysFound()
	{
		// a player's keys are one file for both consoles: the Switch's do where the Switch 2 has none of its own
		std::error_code error;
		return std::filesystem::is_regular_file(DataFolder() + "/keys/prod.keys", error) || ps5eden::KeysFound();
	}
#else
	std::string DataFolder() { return "/data/eglantineps5"; }
	std::string OwnFolder() { return DataFolder(); }

	bool Available()
	{
		std::error_code error;
		return std::filesystem::is_regular_file(ps5paths::AppDir() + "/eglantine/eboot.bin", error);
	}

	bool KeysFound()
	{
		std::error_code error;
		return std::filesystem::is_regular_file(ps5files::OwnStatus(DataFolder() + "/keys/prod.keys", error)) && !error;
	}
#endif

	bool FirmwareFound()
	{
		std::error_code error;
		const std::filesystem::path folder = DataFolder() + "/firmware";
		if (!std::filesystem::is_directory(ps5files::OwnStatus(folder, error)) || error)
			return false;
		return std::filesystem::directory_iterator(folder, error) != std::filesystem::directory_iterator{} && !error;
	}

	std::string ClearShaderCache(uint64_t titleId)
	{
		namespace fs = std::filesystem;
		// the folder vk_pipeline_cache.cpp makes for the title: user/cache/shader/<its ID, 16 hex digits>
		const fs::path folder = OwnFolder() + fmt::format("/user/cache/shader/{:016x}", titleId);
		std::error_code ec;
		int files = 0;
		uintmax_t bytes = 0;
		std::vector<fs::path> doomed;
		for (auto it = fs::directory_iterator(folder, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
		{
			std::error_code statusError;
			if (fs::is_regular_file(ps5files::OwnStatus(it->path(), statusError)) && !statusError)
				doomed.push_back(it->path());
		}
		for (const fs::path& file : doomed)
		{
			const uintmax_t size = fs::file_size(file, ec);
			const uintmax_t counted = ec ? 0 : size;
			if (fs::remove(file, ec))
			{
				files++;
				bytes += counted;
			}
		}
		ps5log::Line("[switch2] shader cache cleared in {}: {} files, {} MiB", folder.string(), files, bytes >> 20);
		return files ? ps5lang::TrP(files, "{0} file deleted ({1} MB)", "{0} files deleted ({1} MB)", bytes / 1000000) : std::string(ps5lang::Tr("None to delete"));
	}

#ifndef PLAYTENDEUX_DESKTOP
	void LaunchGame(const ps5emu::Game& game, const ps5settings::Launcher& settings, std::string& error)
	{
		if (!Available())
		{
			error = ps5lang::Tr("This copy has no Switch 2 emulator: eglantine/eboot.bin is missing.");
			return;
		}
		const std::string path = game.path.string();
		if (ps5netfs::is_net(path))
		{
			error = ps5lang::Tr("Lichii cannot read games on a network share. Copy this game to the PS5 or a USB drive to play it.");
			return;
		}
		if (path.empty() || path.find_first_of("\r\n") != std::string::npos || path.find('\0') != std::string::npos || path.size() > 4096)
		{
			error = ps5lang::Tr("Lichii cannot open this game's path.");
			return;
		}
		const std::string request = "/data/eglantineps5/ps5ecam-launch-request.txt";
		std::error_code directoryError;
		std::filesystem::create_directories("/data/eglantineps5", directoryError);
		if (directoryError)
		{
			error = ps5lang::TrF("Lichii's data folder could not be opened: {0}", directoryError.message());
			return;
		}
		// This is a child runtime, so end its one-game session and return to ECAM after every game.
		std::vector<std::string> args{
			"--rom", path, "--exit-after-game",
			"--ecam-session", ps5ingamenx::SessionFile(),
			"--ecam-setting", "resolution=" + std::to_string(settings.nx.nxResolution),
			"--ecam-setting", "filter=" + std::to_string(settings.nx.nxFilter == 1 ? 1 : settings.nx.nxFilter == 2 ? 2 : settings.nx.nxFilter == 3 ? 3 : 0),
			"--ecam-setting", "anti_aliasing=" + std::to_string(std::clamp(settings.nx.nxAntiAliasing, 0, 2)),
			"--ecam-setting", "sharpening=" + std::to_string(std::clamp(settings.nx.nxSharpening, 0, 200)),
			"--ecam-setting", "speed_limit=" + std::to_string(std::clamp(settings.nx.nxSpeedLimit, 0, 4)),
			"--ecam-setting", "output=" + std::to_string(settings.nx.nxOutput),
			"--ecam-setting", "refresh=" + std::to_string(settings.nx.nxHighRefresh ? 1 : 0),
			"--ecam-setting", "frame_gen=" + std::to_string(settings.nx.nxFrameGeneration ? 1 : 0),
			"--ecam-setting", "volume=" + std::to_string(settings.nx.volume),
			"--ecam-setting", "hud=" + std::to_string(settings.nx.performance ? 1 : 0),
			"--ecam-setting", "vibration=" + std::to_string(settings.rumble ? 1 : 0),
			"--ecam-setting", "docked=" + std::to_string(settings.nx.nxDocked ? 1 : 0),
			"--ecam-setting", "controller=" + std::to_string(settings.nx.nxController + 1),
			"--ecam-setting", "deadzone=" + std::to_string(settings.nx.nxDeadzone),
			"--ecam-setting", "language=" + std::to_string(settings.nx.nxLanguage + 1),
			"--ecam-setting", "async_shaders=" + std::to_string(settings.nx.nxAsyncShaders ? 1 : 0),
			"--ecam-setting", "block_list=" + std::to_string(settings.nx.nxBlockList ? 1 : 0),
			"--ecam-setting", "memory_packing=" + std::to_string(std::clamp(settings.nx.nxPacking, 0, 1)),
			"--ecam-setting", "texture_memory=" + std::to_string(std::clamp(settings.nx.nxTextureMemory, 0, 3)),
			"--ecam-setting", "give_back=" + std::to_string(std::clamp(settings.nx.nxGiveBack, 0, 4)),
			"--ecam-setting", "keep_shaders=" + std::to_string(settings.nx.nxKeepShaders ? 1 : 0),
			"--ecam-setting", "memory_wait=" + std::to_string(settings.nx.nxMemoryWait ? 1 : 0),
			"--ecam-setting", "shader_checks=" + std::to_string(settings.nx.nxShaderChecks ? 1 : 0),
			"--ecam-setting", "memory_reserve=" + std::to_string(std::clamp(settings.nx.nxMemoryReserve, 0, 2)),
			"--ecam-setting", "read_through=" + std::to_string(std::clamp(settings.nx.nxReadThrough, 0, 3)),
			"--ecam-setting", "fast_gpu=" + std::to_string(settings.nx.nxFastGpu ? 1 : 0),
			"--ecam-setting", "unsafe_cpu=" + std::to_string(settings.nx.nxUnsafeCpu ? 1 : 0),
			"--ecam-setting", "unsafe_dma=" + std::to_string(settings.nx.nxUnsafeDma ? 1 : 0),
			"--ecam-setting", "reactive_flushing=" + std::to_string(settings.nx.nxReactiveFlushing ? 1 : 0),
			"--ecam-setting", "skip_invalidation=" + std::to_string(settings.nx.nxSkipInvalidation ? 1 : 0),
		};
		// Settings > Controls > Buttons: each Switch button's DualSense button, by the child's numbers
		// (ps5eden::PadButtons), a setting each: button0 (A) to button11 (the right stick's click)
		int pads[ps5eden::kSwitchButtons];
		ps5eden::PadButtons(settings.nx, pads);
		for (int i = 0; i < ps5eden::kSwitchButtons; i++)
		{
			args.push_back("--ecam-setting");
			args.push_back("button" + std::to_string(i) + "=" + std::to_string(pads[i]));
		}
		// Settings > Emulator's: Eden's own settings by name, which the child applies over its own as the game
		// loads, and its own (patches/eglantine 0095 and 0096; port/frontend/shell/emulator_options.cpp)
		for (const std::string& setting : ps5eden::EmulatorSettings(settings.nx.coreOptions))
		{
			args.push_back("--ecam-setting");
			args.push_back(setting);
		}
		ps5log::Line("[switch2] starting {} in Lichii ({})", game.name, path);
		// The child reads the staged request if PS5 LoadExec drops argv. On exit it starts this app's
		// /app0/eboot.bin again; the selected side was saved before this call.
		ps5emu::LoadExecApp("eglantine/eboot.bin", args, true, request);
		error = ps5lang::Tr("The PS5 did not start Lichii. See the boot log for details.");
	}
#endif
}
