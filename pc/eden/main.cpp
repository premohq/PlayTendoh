// SPDX-License-Identifier: GPL-3.0-or-later
// PlayTendeux for PC: a Switch game played by Eden in the app's window (host.h), as the PS5's app plays it from its core
// file (after Eden's yuzu_cmd/yuzu.cpp and ProsperoEden's headless/main.cpp): its files and settings, its boot behind
// the app's loading screen, the in-game menu's changes, and its end.
#include "applets.h"
#include "host.h"
#include "menu_host.h"
#include "pad.h"
#include "session.h"

#include "video_core/playtendeux.h" // Vulkan with the system's own part, before the menu's

#include "eden/ingame.h"

#include "audio_core/audio_core.h"
#include "common/fs/fs.h"
#include "common/fs/path_util.h"
#include "common/logging.h"
#include "common/scope_exit.h"
#include "common/settings.h"
#include "common/thread.h"
#include "core/core.h"
#include "core/core_timing.h"
#include "core/cpu_manager.h"
#include "core/file_sys/common_funcs.h"
#include "core/file_sys/registered_cache.h"
#include "core/file_sys/vfs/vfs_real.h"
#include "core/file_sys/vfs/vfs_vector.h"
#include "core/frontend/emu_window.h"
#include "core/frontend/graphics_context.h"
#include "core/hle/service/am/applet_manager.h"
#include "core/hle/service/filesystem/filesystem.h"
#include "hid_core/hid_core.h"
#include "video_core/gpu.h"
#include "video_core/rasterizer_interface.h"
#include "video_core/renderer_base.h"
#ifdef _WIN32
#include "common/windows/timer_resolution.h"

#include <cstdio>
#endif

#include <atomic>
#include <chrono>
#include <cmath>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <thread>

#ifdef _WIN32
#define EDEN_EXPORT extern "C" __declspec(dllexport)
#else
#define EDEN_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace pceden
{
	namespace
	{
		using ::Settings::values;
		std::string s_error;
		std::atomic<bool> s_overlay{false};

		class Context final : public Core::Frontend::GraphicsContext
		{
		};

		// The app's window, whose size its main thread follows
		class Window final : public Core::Frontend::EmuWindow
		{
		public:
			explicit Window(const EdenHost& host) : m_host(host)
			{
				EdenWindow native{};
				if (!host.window(&native))
					throw std::runtime_error("the window has no surface Eden can draw on");
				using Core::Frontend::WindowSystemType;
				window_info.type = native.kind == EdenWindow::Windows ? WindowSystemType::Windows :
					native.kind == EdenWindow::X11				  ? WindowSystemType::X11 :
																	WindowSystemType::Wayland;
				window_info.display_connection = native.display;
				window_info.render_surface = native.surface;
				Follow();
			}
			void Follow()
			{
				uint32_t width = 0, height = 0;
				m_host.size(&width, &height);
				m_shown = width && height;
				if (!m_shown || (width == m_width && height == m_height))
					return;
				m_width = width, m_height = height;
				NotifyClientAreaSizeChanged({width, height});
				UpdateCurrentFramebufferLayout(width, height);
				// the mouse is a finger on the Switch's own screen, where the game's picture is
				const auto& screen = GetFramebufferLayout().screen;
				m_host.touchScreen((float)screen.left / width, (float)screen.top / height, (float)screen.GetWidth() / width, (float)screen.GetHeight() / height);
			}
			std::unique_ptr<Core::Frontend::GraphicsContext> CreateSharedContext() const override { return std::make_unique<Context>(); }
			bool IsShown() const override { return m_shown; }

		private:
			const EdenHost& m_host;
			std::atomic<bool> m_shown{false};
			uint32_t m_width = 0, m_height = 0;
		};

		// The in-game menu's settings as Eden has them now, and its changes, at once
		ps5ingamenx::Settings MenuSettings(const Pads& pads)
		{
			using ::Settings::ScalingFilter;
			ps5ingamenx::Settings menu;
			const auto filter = values.scaling_filter.GetValue();
			menu.filter = filter == ScalingFilter::Fsr ? 1 : filter == ScalingFilter::Bicubic ? 2 : filter == ScalingFilter::NearestNeighbor ? 3 : 0;
			menu.antiAliasing = (int)values.anti_aliasing.GetValue();
			menu.sharpening = values.fsr_sharpening_slider.GetValue();
			menu.overlay = s_overlay;
			const int percent = values.use_speed_limit.GetValue() ? values.speed_limit.GetValue() : 0;
			menu.speedLimit = 4;
			for (int i = 0; i < (int)std::size(kSpeedLimits); i++)
				if (kSpeedLimits[i] == percent)
					menu.speedLimit = i;
			menu.volume = values.volume.GetValue();
			menu.docked = ::Settings::IsDockedMode();
			menu.controller = s_controller;
			menu.vibration = values.vibration_enabled.GetValue();
			menu.deadzone = (int)std::lround(pads.Deadzone() * 100);
			const Mapping mapping = pads.GetMapping();
			std::copy(mapping.begin(), mapping.end(), std::begin(menu.buttons));
			return menu;
		}

		void ApplyMenu(ps5ingamenx::Settings menu, Core::System& system, Pads& pads)
		{
			using ::Settings::AntiAliasing;
			using ::Settings::ScalingFilter;
			constexpr int kHandheld = 1;
			const ps5ingamenx::Settings was = MenuSettings(pads);
			static constexpr ScalingFilter kFilters[] = {ScalingFilter::Bilinear, ScalingFilter::Fsr, ScalingFilter::Bicubic, ScalingFilter::NearestNeighbor};
			values.scaling_filter.SetValue(kFilters[std::clamp(menu.filter, 0, 3)]);
			static constexpr AntiAliasing kSmoothing[] = {AntiAliasing::None, AntiAliasing::Fxaa, AntiAliasing::Smaa};
			values.anti_aliasing.SetValue(kSmoothing[std::clamp(menu.antiAliasing, 0, 2)]);
			values.fsr_sharpening_slider.SetValue(std::clamp(menu.sharpening, 0, 200));
			const int percent = kSpeedLimits[std::clamp(menu.speedLimit, 0, 4)];
			values.use_speed_limit.SetValue(percent > 0);
			values.speed_limit.SetValue((u16)(percent > 0 ? percent : 100));
			values.volume.SetValue((u8)std::clamp(menu.volume, 0, 100));
			values.vibration_enabled.SetValue(menu.vibration);
			s_overlay = menu.overlay;
			pads.SetDeadzone(std::clamp(menu.deadzone, 0, 50) / 100.0f);
			Mapping mapping;
			std::copy(std::begin(menu.buttons), std::end(menu.buttons), mapping.begin());
			if (Whole(mapping))
				pads.SetMapping(mapping);
			// the handheld and the dock do not go together: the one chosen last decides
			if (menu.controller != was.controller && menu.controller == kHandheld)
				menu.docked = false;
			if (menu.docked != was.docked && menu.docked && menu.controller == kHandheld)
				menu.controller = -1;
			if (menu.controller != was.controller)
			{
				s_controller = menu.controller;
				ChangeControllers(system, pads);
			}
			if (menu.docked != was.docked)
			{
				values.use_docked_mode.SetValue(menu.docked ? ::Settings::ConsoleMode::Docked : ::Settings::ConsoleMode::Handheld);
				system.GetAppletManager().OperationModeChanged(); // the game is told
			}
		}

		// An amiibo touched to player 1's controller, or the one there taken away: only while the game looks for one
		ps5ingamenx::AmiiboAnswer TouchAmiibo(InputCommon::VirtualAmiibo& amiibo, const std::string& path)
		{
			using ps5ingamenx::AmiiboAnswer;
			using State = InputCommon::VirtualAmiibo::State;
			using Info = InputCommon::VirtualAmiibo::Info;
			if (amiibo.GetCurrentState() == State::TagNearby)
				amiibo.CloseAmiibo();
			if (path.empty())
				return AmiiboAnswer::Removed;
			if (amiibo.GetCurrentState() != State::WaitingForAmiibo)
				return AmiiboAnswer::NotAsked;
			switch (amiibo.LoadAmiibo(path))
			{
			case Info::Success: return AmiiboAnswer::Touched;
			case Info::NotAnAmiibo: return AmiiboAnswer::NotAnAmiibo;
			case Info::WrongDeviceState: return AmiiboAnswer::NotAsked;
			default: return AmiiboAnswer::Unreadable;
			}
		}

		// Each of the window's frames as it is recorded: the app's loading screen and menu over it
		void RecordPresent(const Playtendeux::PresentTarget& frame)
		{
			ps5ingamenx::Target target{};
			target.getInstanceProcAddr = frame.get_instance_proc_addr;
			target.instance = frame.instance;
			target.physicalDevice = frame.physical_device;
			target.device = frame.device;
			target.queueFamily = frame.queue_family;
			target.renderPass = frame.render_pass;
			target.imageCount = 8; // more than any window's: a frame's buffers are not used again while it is shown
			target.commandBuffer = frame.command_buffer;
			target.width = frame.width, target.height = frame.height;
			target.insideRenderPass = frame.inside_render_pass;
			ps5ingamenx::Record(target);
		}

		// How a session of the game goes: what its threads ask of the main one
		struct Course
		{
			std::atomic<bool> over{false};
			std::mutex mutex;
			std::optional<size_t> next; // another program of the same game asked for
			std::string failure;
			void Fail(const std::string& why)
			{
				std::lock_guard lock(mutex);
				if (failure.empty())
					failure = why;
				over = true;
			}
		};

		// The loading screen until the game's first frame: nothing else draws then
		void ShowLoading(Core::System& system, const std::stop_token& stop)
		{
			Common::SetCurrentThreadName("Loading screen");
			auto& gpu = system.GPU();
			while (!stop.stop_requested() && !Playtendeux::game_shown)
			{
				gpu.RunOnGpuThread([&system] { system.Renderer().PresentLoading(); });
				gpu.WaitForIdle();
				std::this_thread::sleep_for(std::chrono::milliseconds(16));
			}
			if (Playtendeux::game_shown)
				ps5ingamenx::EndLoading();
		}

		void FollowInput(Core::System& system, Pads& pads, Course& course, const std::stop_token& stop)
		{
			Common::SetCurrentThreadName("Controllers");
			Common::SetCurrentThreadPriority(Common::ThreadPriority::High);
			for (unsigned turn = 0; !stop.stop_requested(); turn++)
			{
				if (turn % 32 == 0)
					FollowControllers(system, pads);
				pads.Poll();
				if (pads.TakeMenuToggle())
					ps5ingamenx::ToggleMenu();
				if (ps5ingamenx::Settings changed; ps5ingamenx::TakeChanges(changed))
					ApplyMenu(changed, system, pads);
				if (std::string amiibo; ps5ingamenx::TakeAmiiboRequest(amiibo))
					ps5ingamenx::SetAmiiboAnswer(TouchAmiibo(pads.Amiibo(), amiibo));
				if (ps5ingamenx::TakeLeaveRequest())
					course.over = true;
				std::this_thread::sleep_for(std::chrono::milliseconds(4));
			}
		}

		// Once in a process: what Eden keeps to its end
		void Prepare(const MenuFolders& folders)
		{
			using Common::FS::EdenPath;
			static bool done = false;
			Common::FS::CreateEdenPaths();
			const auto place = [](EdenPath path, const std::string& folder) {
				if (!folder.empty() && Common::FS::CreateDirs(folder))
					Common::FS::SetEdenPath(path, folder);
			};
			place(EdenPath::KeysDir, folders.keys);
			place(EdenPath::SaveDir, folders.saves);
			place(EdenPath::LoadDir, folders.mods);
			place(EdenPath::LogDir, folders.logs);
			if (std::exchange(done, true))
				return;
			Common::Log::Initialize();
			Common::Log::Start();
#ifdef _WIN32
			_setmaxstdio(8192); // a game folder's thousands of files stay open
#endif
		}


		void Play(const EdenHost& host, const Session& session)
		{
			const MenuFolders folders = SwitchFolders();
			Prepare(folders);
			Apply(session);
			s_overlay = session.Of("fps_overlay") == "1";
			values.external_content_dirs.clear();
			for (const std::string& folder : {folders.updates, folders.dlc})
				if (Common::FS::IsDir(folder))
					values.external_content_dirs.push_back(folder);
			::Settings::LogSettings();

			Pads pads(host); // before Eden, which asks for its controllers as it is made
			pads.SetDeadzone(std::clamp(session.Number("deadzone", 8), 0, 50) / 100.0f);
			if (const std::vector<int> chosen = ButtonsOf(session); chosen.size() == kButtons)
			{
				Mapping mapping;
				std::copy(chosen.begin(), chosen.end(), mapping.begin());
				pads.SetMapping(mapping);
			}
			s_controller = ControllerOf(session);
			StartControllers(pads);

			Window window(host);
			FileSys::ManualContentProvider contents; // Eden reads it to its end
			Core::System system;
			system.Initialize();
			system.ApplySettings();
#ifdef _WIN32
			Common::Windows::SetCurrentTimerResolutionToMaximum();
			system.CoreTiming().SetTimerResolutionNs(Common::Windows::GetCurrentTimerResolution());
#endif
			system.SetContentProvider(std::make_unique<FileSys::ContentProviderUnion>());
			system.SetFilesystem(std::make_shared<FileSys::RealVfsFilesystem>());
			system.GetUserChannel().clear();

			ps5ingamenx::Start(MenuSettings(pads));
			Playtendeux::record_present = RecordPresent;
			Playtendeux::present_ending = ps5ingamenx::EndDevice;

			for (std::optional<size_t> program = 0, before; program;)
			{
				Course course;
				system.RegisterExitCallback([&course] { course.over = true; });
				system.RegisterExecuteProgramCallback([&course](size_t index) {
					std::lock_guard lock(course.mutex);
					course.next = index;
					course.over = true;
				});
				SCOPE_EXIT {
					system.RegisterExitCallback({});
					system.RegisterExecuteProgramCallback({});
				};
				Playtendeux::game_shown = false;
				ps5ingamenx::SetLoading(ps5ingamenx::Step::Game);

				system.SetShuttingDown(false);
				auto& files = system.GetFileSystemController();
				files.CreateFactories(*system.GetFilesystem());
				if (std::vector<FileSys::VirtualFile> addOns; !session.addOns.empty())
				{
					for (const std::string& path : session.addOns)
						if (const auto file = system.GetFilesystem()->OpenFile(path, FileSys::OpenMode::Read))
							addOns.push_back(file);
					files.GetExternalContentProvider()->AddDirectory(
						std::make_shared<FileSys::VectorVfsDirectory>(std::move(addOns), std::vector<FileSys::VirtualDir>{}, "add-ons"));
				}
				contents.ClearAllEntries();
				if (const auto file = system.GetFilesystem()->OpenFile(session.rom, FileSys::OpenMode::Read))
					contents.AddEntriesFromContainer(file); // what the game's own file has beside the game
				system.RegisterContentProvider(FileSys::ContentProviderUnionSlot::FrontendManual, &contents);
				system.GetFrontendAppletHolder().SetFrontendAppletSet(Applets(system, pads));

				Service::AM::FrontendAppletParameters parameters{.applet_id = Service::AM::AppletId::Application};
				parameters.program_index = (s32)*program;
				if (before)
				{
					parameters.launch_type = Service::AM::LaunchType::ApplicationInitiated;
					parameters.previous_program_index = (s32)*before;
				}
				if (const auto status = system.Load(window, session.rom, parameters); status != Core::SystemResultStatus::Success)
					throw std::runtime_error(fmt::format("Loader status {}.", (u32)status)); // load_status.h reads it

				{
					std::jthread loading, input, boot;
					// they go before the game does, whatever ends it
					SCOPE_EXIT {
						for (std::jthread* thread : {&boot, &loading, &input})
							thread->request_stop();
						for (std::jthread* thread : {&boot, &loading, &input})
							if (thread->joinable())
								thread->join();
					};
					ps5ingamenx::SetLoading(ps5ingamenx::Step::Graphics);
					system.GPU().Start();
					system.GetCpuManager().OnGpuReady();
					loading = std::jthread([&](std::stop_token stop) { ShowLoading(system, stop); });
					input = std::jthread([&](std::stop_token stop) { FollowInput(system, pads, course, stop); });
					boot = std::jthread([&](std::stop_token stop) {
						Common::SetCurrentThreadName("Boot");
						try
						{
							system.RegisterHostThread();
							if (values.use_disk_shader_cache.GetValue())
							{
								ps5ingamenx::SetLoading(ps5ingamenx::Step::Shaders);
								system.Renderer().ReadRasterizer()->LoadDiskResources(system.GetApplicationProcessProgramID(), stop,
									[](VideoCore::LoadCallbackStage stage, size_t done, size_t of) {
										if (stage == VideoCore::LoadCallbackStage::Build)
											ps5ingamenx::SetShaders(done, of);
									});
							}
							if (stop.stop_requested())
								return;
							ps5ingamenx::SetLoading(ps5ingamenx::Step::Starting);
							system.Run();
						}
						catch (const std::exception& error)
						{
							course.Fail(error.what());
						}
					});
					while (!course.over && host.wait(4000))
						window.Follow();
				}
				LOG_INFO(Frontend, "the game is over");
				const u64 played = system.GetApplicationProcessProgramID();
				system.ShutdownMainProcess();
				std::lock_guard lock(course.mutex);
				if (!course.failure.empty())
					throw std::runtime_error(course.failure);
				before = (size_t)(played - FileSys::GetBaseTitleID(played));
				program = course.next;
			}
			system.GetUserChannel().clear();
			system.RegisterContentProvider(FileSys::ContentProviderUnionSlot::FrontendManual, nullptr);
		}
	}
}

EDEN_EXPORT uint32_t eden_version() { return kEdenHostVersion; }
EDEN_EXPORT const char* eden_error() { return pceden::s_error.c_str(); }

EDEN_EXPORT int eden_run(const EdenHost* host, int argc, const char* const* argv)
{
	pceden::s_error.clear();
	SetMenuHost(host);
	SCOPE_EXIT {
		host->touchScreen(0, 0, 0, 0);
		SetMenuHost(nullptr);
	};
	try
	{
		pceden::Play(*host, pceden::Read(argc, argv));
		ps5ingamenx::WriteResult("ended");
		return 0;
	}
	catch (const std::exception& error)
	{
		pceden::s_error = error.what();
		LOG_CRITICAL(Frontend, "the game could not go on: {}", error.what());
	}
	ps5ingamenx::WriteResult("failed", pceden::s_error);
	return 1;
}
