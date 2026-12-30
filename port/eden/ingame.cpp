// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
#include "ingame.h"
#include "../app/amiibo_list.h"
#include "../app/buttons_menu.h"
#include "../app/lang.h"
#include "../app/loading_screen.h"
#include "../app/menu_canvas.h"
#include "../app/side_menu.h"
#include "../app/tga.h"
#include "../ps5/log.h"
#include "../ps5/memory_free.h"
#include "../ui/text.h"

#include <imgui.h>
#include <imgui_impl_vulkan.h>
#include <imgui_internal.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <utility>
#include <vector>

namespace ps5ingamenx
{
	namespace
	{
		using ps5lang::Percent;
		using ps5lang::Tr;
		using ps5lang::TrC;
		using ps5lang::TrF;
		using ps5lang::TrMark;

		// the Switch's red in the launcher's theme, as the menus draw it (menu_canvas.h; the theme's colours are
		// the session's, Start)
		const ps5menu::Palette& Colours()
		{
			static ps5menu::Palette colours;
			colours = ps5menu::Themed(ui::tokens::kNx, ui::tokens::kNxInk);
			return colours;
		}

		// the game, from the session file (Start)
		std::mutex s_mutex;
		std::string s_title, s_details, s_coverPath;
		std::string s_wordmarkPath[2]; // Playtendeux's name: Play, tendeux (TGAs: port/eden/launch.cpp)
		std::string s_root;		// the app's data folder (its amiibo/)
		std::string s_game;		// the title ID the launcher keeps the game's settings under
		bool s_session = false; // a session file was there: this side's screens are drawn
		std::string s_watermark;  // a pre-release's words, drawn in the corner every frame (ps5menu::DrawWatermark)
		Settings s_settings;	// under s_mutex
		bool s_changed = false;
		bool s_everChanged = false; // for the result file: the launcher keeps what the menu changed
		Room s_room;				// under s_mutex

		// the amiibo dumps in the data folder's amiibo/, listed as the menu opens (the renderer's thread),
		// the one asked for (under s_mutex) and what came of the last one
		std::vector<ps5amiibo::Series> s_amiibo; // its folders a series each (app/amiibo_list.h)
		int s_amiiboSeries = 0, s_amiiboIndex = 0;
		std::string s_amiiboRequest;
		bool s_amiiboAsked = false;
		std::string s_amiiboName;
		std::atomic<int> s_amiiboAnswer{-1};

		std::atomic<int> s_step{(int)Step::None};
		std::atomic<size_t> s_shadersDone{0}, s_shadersOf{0};
		std::atomic<bool> s_loading{false};
		std::atomic<bool> s_drawsLoading{false};
		std::atomic<uint64_t> s_loadingEndedAt{0}; // Now(), as the game first drew: the screen fades into it

		std::atomic<bool> s_ready{false}; // the renderer's ImGui is up: the menu can open
		std::atomic<bool> s_open{false};
		// the menu just closed: the game's controller stays still until player 1 lets go of every button,
		// so the one that closed it (Cross on Resume, Circle) never reaches the game
		std::atomic<bool> s_release{false};

		void CloseMenu()
		{
			s_release = true;
			s_open = false;
		}
		std::atomic<bool> s_menuFresh{false};
		std::atomic<bool> s_leave{false};
		std::atomic<uint32_t> s_buttons{0};
		std::atomic<uint8_t> s_leftX{128}, s_leftY{128};

		// tr: the Switch side's upscaling filters, as the launcher names them (Eden's order: bilinear, FSR 1, bicubic, nearest)
		constexpr const char* kFilters[] = {TrMark("Bilinear"), TrMark("AMD FSR 1"), TrMark("Bicubic"), TrMark("Nearest neighbour")};
		constexpr int kFilterCount = 4;
		constexpr int kSpeedLimits[] = {100, 150, 200, 300, 0}; // percent; 0 is none
		// tr: anti-aliasing in the Switch's in-game menu: none, or Eden's two methods (FXAA and SMAA, their own names)
		constexpr const char* kAntiAliasing[] = {TrMark("Off"), "FXAA", "SMAA"};
		// FSR 1's sharpening, Eden's slider: each step of it halves the sharpening, shown as the share left
		// of the sharpest (100%, 84%, 71%, 50%, 25%)
		constexpr int kSharpening[] = {0, 25, 50, 100, 200};
		constexpr int kSharpeningCount = 5;
		// tr: the Switch's controller types, as the game sees the DualSense (Automatic: a Pro Controller)
		constexpr const char* kControllers[] = {TrMark("Automatic"), TrMark("Pro Controller"), TrMark("Handheld"), TrMark("Joy-Con pair"),
			TrMark("Left Joy-Con"), TrMark("Right Joy-Con")};
		constexpr int kHandheld = 1; // in Settings::controller
		constexpr int kDeadzoneStep = 2, kDeadzoneMost = 30;

		int SharpeningIndex(int value)
		{
			int best = 0;
			for (int i = 1; i < kSharpeningCount; i++)
				if (std::abs(kSharpening[i] - value) < std::abs(kSharpening[best] - value))
					best = i;
			return best;
		}

		std::string SharpeningName(int value)
		{
			return Percent((int)std::lround(100.0 * std::pow(2.0, -value / 100.0)));
		}

		uint64_t Now()
		{
			return (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
		}

		// -- Vulkan, through Eden's device -----------------------------------------------------------

		struct Vk
		{
			PFN_vkGetDeviceProcAddr getDeviceProcAddr = nullptr;
			PFN_vkGetPhysicalDeviceMemoryProperties memoryProperties = nullptr;
			PFN_vkGetDeviceQueue getDeviceQueue = nullptr;
			PFN_vkCreateDescriptorPool createDescriptorPool = nullptr;
			PFN_vkCreateImage createImage = nullptr;
			PFN_vkGetImageMemoryRequirements imageRequirements = nullptr;
			PFN_vkAllocateMemory allocateMemory = nullptr;
			PFN_vkBindImageMemory bindImageMemory = nullptr;
			PFN_vkCreateImageView createImageView = nullptr;
			PFN_vkCreateSampler createSampler = nullptr;
			PFN_vkCreateBuffer createBuffer = nullptr;
			PFN_vkGetBufferMemoryRequirements bufferRequirements = nullptr;
			PFN_vkBindBufferMemory bindBufferMemory = nullptr;
			PFN_vkMapMemory mapMemory = nullptr;
			PFN_vkUnmapMemory unmapMemory = nullptr;
			PFN_vkCmdPipelineBarrier pipelineBarrier = nullptr;
			PFN_vkCmdCopyBufferToImage copyBufferToImage = nullptr;
#ifdef PLAYTENDEUX_DESKTOP
			PFN_vkDestroyDescriptorPool destroyDescriptorPool = nullptr;
			PFN_vkDestroySampler destroySampler = nullptr;
			PFN_vkDestroyImageView destroyImageView = nullptr;
			PFN_vkDestroyImage destroyImage = nullptr;
			PFN_vkDestroyBuffer destroyBuffer = nullptr;
			PFN_vkFreeMemory freeMemory = nullptr;
#endif
		};

		// A picture for ImGui: its image, and the staging buffer it came through (kept: a few, small)
		struct Texture
		{
			ImTextureID id = nullptr;
			int width = 0, height = 0;
		};

		// The rest belongs to Eden's renderer thread, which records the present pass
		struct Gpu
		{
			bool ready = false, failed = false;
			Target target{};
			Vk vk;
			VkPhysicalDeviceMemoryProperties memory{};
			VkDescriptorPool pool = VK_NULL_HANDLE;
			VkSampler sampler = VK_NULL_HANDLE;
			ImGuiContext* context = nullptr;
			ImFontAtlas* atlas = nullptr;
			ImFont *head = nullptr, *body = nullptr, *row = nullptr, *small = nullptr, *chip = nullptr, *big = nullptr;
			bool fontsUploaded = false;
			int uploadAge = -1;
			bool pending = false; // a frame's draw data waits for the render pass
			bool picturesTried = false;
			Texture cover, blur, pad; // pad: the Buttons page's DualSense (assets/ui/dualsense.tga)
			Texture wordmarkPlay, wordmarkLetters; // Playtendeux's name, as TGAs the launcher left beside the session
			uint64_t firstAt = 0;				   // Now(), at its first frame
#ifdef PLAYTENDEUX_DESKTOP
			// the pictures' own, which go with Eden's device: the app stays, and plays another game
			std::vector<VkImage> images;
			std::vector<VkImageView> views;
			std::vector<VkBuffer> buffers;
			std::vector<VkDeviceMemory> memories;
			float scale = 0;		// what the fonts were made at
			uint64_t resizedAt = 0; // when the window last changed size
			int age = 0;			// of one put away (s_retired): the frames since
#endif
		};
		Gpu g;
#ifdef PLAYTENDEUX_DESKTOP
		std::vector<Gpu> s_retired; // of the window's earlier sizes, until no frame is drawn with them
#endif
		ps5menu::SideMenu s_side;
		uint32_t s_menuButtons = 0;

		// The menu's Buttons (app/buttons_menu.h): the Switch's buttons and the DualSense's, as Settings'
		// buttons number them, in English as the launcher's list has them (port/eden/controls.cpp)
		ps5menu::ButtonsMenu s_buttonsMenu;
		constexpr const char* kSwitchButtons[Settings::kButtons] = {"A", "B", "X", "Y", "L", "R", "ZL", "ZR", "+ (Start)", "- (Select)",
			"Left stick click", "Right stick click"};
		constexpr int kPadInputs[Settings::kPadButtons] = {ps5menu::kInputCross, ps5menu::kInputCircle, ps5menu::kInputSquare,
			ps5menu::kInputTriangle, ps5menu::kInputL1, ps5menu::kInputR1, ps5menu::kInputL2, ps5menu::kInputR2, ps5menu::kInputL3,
			ps5menu::kInputR3, ps5menu::kInputOptions, ps5menu::kInputCreate, ps5menu::kInputTouchPad};

		// Eden's number for a DualSense input, or -1 for one it gives no button (the D-pad, the sticks)
		int PadButton(int input)
		{
			for (int pad = 0; pad < Settings::kPadButtons; pad++)
				if (kPadInputs[pad] == input)
					return pad;
			return -1;
		}

		std::vector<ps5menu::ButtonRow> ButtonRows(const Settings& settings)
		{
			std::vector<ps5menu::ButtonRow> rows;
			for (int game = 0; game < Settings::kButtons; game++)
			{
				const int pad = settings.buttons[game];
				rows.push_back({kSwitchButtons[game], pad >= 0 && pad < Settings::kPadButtons ? ps5menu::kInputNames[kPadInputs[pad]] : ""});
			}
			return rows;
		}

		// The Switch's button takes the DualSense's; the one that had it gets this one's (Eden's Assign)
		void SetButton(Settings& settings, int game, int pad)
		{
			if (game < 0 || game >= Settings::kButtons || pad < 0 || pad >= Settings::kPadButtons)
				return;
			for (int other = 0; other < Settings::kButtons; other++)
				if (other != game && settings.buttons[other] == pad)
					settings.buttons[other] = settings.buttons[game];
			settings.buttons[game] = pad;
		}

		template<typename F>
		bool Load(F& to, const char* name, bool device)
		{
			to = device ? (F)g.vk.getDeviceProcAddr(g.target.device, name) : (F)g.target.getInstanceProcAddr(g.target.instance, name);
			if (!to)
				ps5log::Line("[ingamenx] no {} on Eden's device", name);
			return to != nullptr;
		}

		bool LoadVulkan()
		{
			Vk& v = g.vk;
			v.getDeviceProcAddr = (PFN_vkGetDeviceProcAddr)g.target.getInstanceProcAddr(g.target.instance, "vkGetDeviceProcAddr");
			if (!v.getDeviceProcAddr)
				return false;
			bool ok = Load(v.memoryProperties, "vkGetPhysicalDeviceMemoryProperties", false);
			ok &= Load(v.getDeviceQueue, "vkGetDeviceQueue", true);
			ok &= Load(v.createDescriptorPool, "vkCreateDescriptorPool", true);
			ok &= Load(v.createImage, "vkCreateImage", true);
			ok &= Load(v.imageRequirements, "vkGetImageMemoryRequirements", true);
			ok &= Load(v.allocateMemory, "vkAllocateMemory", true);
			ok &= Load(v.bindImageMemory, "vkBindImageMemory", true);
			ok &= Load(v.createImageView, "vkCreateImageView", true);
			ok &= Load(v.createSampler, "vkCreateSampler", true);
			ok &= Load(v.createBuffer, "vkCreateBuffer", true);
			ok &= Load(v.bufferRequirements, "vkGetBufferMemoryRequirements", true);
			ok &= Load(v.bindBufferMemory, "vkBindBufferMemory", true);
			ok &= Load(v.mapMemory, "vkMapMemory", true);
			ok &= Load(v.unmapMemory, "vkUnmapMemory", true);
			ok &= Load(v.pipelineBarrier, "vkCmdPipelineBarrier", true);
			ok &= Load(v.copyBufferToImage, "vkCmdCopyBufferToImage", true);
#ifdef PLAYTENDEUX_DESKTOP
			ok &= Load(v.destroyDescriptorPool, "vkDestroyDescriptorPool", true);
			ok &= Load(v.destroySampler, "vkDestroySampler", true);
			ok &= Load(v.destroyImageView, "vkDestroyImageView", true);
			ok &= Load(v.destroyImage, "vkDestroyImage", true);
			ok &= Load(v.destroyBuffer, "vkDestroyBuffer", true);
			ok &= Load(v.freeMemory, "vkFreeMemory", true);
#endif
			if (ok)
				v.memoryProperties(g.target.physicalDevice, &g.memory);
			return ok;
		}

		int MemoryType(uint32_t bits, VkMemoryPropertyFlags wanted)
		{
			for (uint32_t i = 0; i < g.memory.memoryTypeCount; i++)
				if ((bits & (1u << i)) && (g.memory.memoryTypes[i].propertyFlags & wanted) == wanted)
					return (int)i;
			return -1;
		}

		bool Allocate(const VkMemoryRequirements& needs, VkMemoryPropertyFlags wanted, VkDeviceMemory& memory)
		{
			int type = MemoryType(needs.memoryTypeBits, wanted);
			if (type < 0 && (wanted & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))
				type = MemoryType(needs.memoryTypeBits, 0);
			if (type < 0)
				return false;
			VkMemoryAllocateInfo info{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
			info.allocationSize = needs.size;
			info.memoryTypeIndex = (uint32_t)type;
#ifdef PLAYTENDEUX_DESKTOP
			if (g.vk.allocateMemory(g.target.device, &info, nullptr, &memory) != VK_SUCCESS)
				return false;
			g.memories.push_back(memory);
			return true;
#else
			return g.vk.allocateMemory(g.target.device, &info, nullptr, &memory) == VK_SUCCESS;
#endif
		}

#ifdef PLAYTENDEUX_DESKTOP
		// All of what was made on Eden's device, and the menu's own beside it; no frame is drawn with it any more
		void Destroy(Gpu& gpu)
		{
			if (gpu.context)
			{
				ImGui::SetCurrentContext(gpu.context);
				if (ImGui::GetIO().BackendRendererUserData)
					ImGui_ImplVulkan_Shutdown();
				ImGui::DestroyContext(gpu.context);
			}
			delete gpu.atlas;
			const VkDevice device = gpu.target.device;
			for (const VkImageView view : gpu.views)
				gpu.vk.destroyImageView(device, view, nullptr);
			for (const VkImage image : gpu.images)
				gpu.vk.destroyImage(device, image, nullptr);
			for (const VkBuffer buffer : gpu.buffers)
				gpu.vk.destroyBuffer(device, buffer, nullptr);
			for (const VkDeviceMemory memory : gpu.memories)
				gpu.vk.freeMemory(device, memory, nullptr);
			if (gpu.sampler)
				gpu.vk.destroySampler(device, gpu.sampler, nullptr);
			if (gpu.pool)
				gpu.vk.destroyDescriptorPool(device, gpu.pool, nullptr);
			gpu = {};
		}
#endif

		// An RGBA picture (top row first) on the GPU: its copy recorded into the frame's command buffer,
		// outside the render pass, and a descriptor for ImGui
		Texture MakeTexture(VkCommandBuffer cmd, const std::vector<uint8_t>& rgba, int width, int height)
		{
			Texture texture;
			const VkDevice device = g.target.device;
			const Vk& v = g.vk;
			VkImageCreateInfo image{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
			image.imageType = VK_IMAGE_TYPE_2D;
			image.format = VK_FORMAT_R8G8B8A8_UNORM;
			image.extent = {(uint32_t)width, (uint32_t)height, 1};
			image.mipLevels = 1;
			image.arrayLayers = 1;
			image.samples = VK_SAMPLE_COUNT_1_BIT;
			image.tiling = VK_IMAGE_TILING_OPTIMAL;
			image.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
			image.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
			image.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
			VkImage handle = VK_NULL_HANDLE;
			VkDeviceMemory memory = VK_NULL_HANDLE;
			VkMemoryRequirements needs{};
			if (v.createImage(device, &image, nullptr, &handle) != VK_SUCCESS)
				return texture;
#ifdef PLAYTENDEUX_DESKTOP
			g.images.push_back(handle);
#endif
			v.imageRequirements(device, handle, &needs);
			if (!Allocate(needs, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, memory) || v.bindImageMemory(device, handle, memory, 0) != VK_SUCCESS)
				return texture;
			VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
			view.image = handle;
			view.viewType = VK_IMAGE_VIEW_TYPE_2D;
			view.format = VK_FORMAT_R8G8B8A8_UNORM;
			view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
			VkImageView viewHandle = VK_NULL_HANDLE;
			if (v.createImageView(device, &view, nullptr, &viewHandle) != VK_SUCCESS)
				return texture;
#ifdef PLAYTENDEUX_DESKTOP
			g.views.push_back(viewHandle);
#endif
			// the pixels, through a buffer the CPU writes
			VkBufferCreateInfo buffer{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
			buffer.size = rgba.size();
			buffer.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
			buffer.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
			VkBuffer staging = VK_NULL_HANDLE;
			VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
			if (v.createBuffer(device, &buffer, nullptr, &staging) != VK_SUCCESS)
				return texture;
#ifdef PLAYTENDEUX_DESKTOP
			g.buffers.push_back(staging);
#endif
			v.bufferRequirements(device, staging, &needs);
			void* mapped = nullptr;
			if (!Allocate(needs, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, stagingMemory) ||
				v.bindBufferMemory(device, staging, stagingMemory, 0) != VK_SUCCESS || v.mapMemory(device, stagingMemory, 0, rgba.size(), 0, &mapped) != VK_SUCCESS)
				return texture;
			std::memcpy(mapped, rgba.data(), rgba.size());
			v.unmapMemory(device, stagingMemory);
			VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
			barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			barrier.image = handle;
			barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
			barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
			barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
			barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
			v.pipelineBarrier(cmd, VK_PIPELINE_STAGE_HOST_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
			VkBufferImageCopy region{};
			region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
			region.imageExtent = {(uint32_t)width, (uint32_t)height, 1};
			v.copyBufferToImage(cmd, staging, handle, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
			barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
			barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
			barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
			v.pipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
			texture.id = (ImTextureID)ImGui_ImplVulkan_AddTexture(g.sampler, viewHandle, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
			texture.width = width;
			texture.height = height;
			return texture;
		}

		// The cover, and a small copy of it (each pixel the average of those it covers) that drawn large is
		// its colours blurred, for the loading screen's ground
		void MakePictures(VkCommandBuffer cmd)
		{
			g.picturesTried = true;
			std::string path;
			{
				std::lock_guard lock(s_mutex);
				path = s_coverPath;
			}
			std::vector<uint8_t> rgba;
			int width = 0, height = 0;
			if (ps5tga::Load(ps5paths::Assets() + "/ui/dualsense.tga", 1000, 700, rgba, width, height))
				g.pad = MakeTexture(cmd, rgba, width, height);
			for (int part = 0; part < 2; part++)
			{
				std::string file;
				{
					std::lock_guard lock(s_mutex);
					file = s_wordmarkPath[part];
				}
				if (!file.empty() && ps5tga::Load(file, ps5menu::kWordmarkWidth, ps5menu::kWordmarkHeight, rgba, width, height))
					(part ? g.wordmarkLetters : g.wordmarkPlay) = MakeTexture(cmd, rgba, width, height);
			}
			if (path.empty() || !ps5tga::Load(path, ps5menu::kLoadingCoverWidth, ps5menu::kLoadingCoverHeight, rgba, width, height))
			{
				ps5log::Line("[ingamenx] no cover for the menu ({})", path.empty() ? "none given" : path);
				return;
			}
			g.cover = MakeTexture(cmd, rgba, width, height);
			std::vector<uint8_t> small;
			int sw = 0, sh = 0;
			if (ps5tga::Load(path, ps5menu::kLoadingBlurSize, ps5menu::kLoadingBlurSize, small, sw, sh))
				g.blur = MakeTexture(cmd, small, sw, sh);
		}

		bool Initialize(const Target& target, float scale)
		{
			g.target = target;
			if (!target.getInstanceProcAddr || !target.instance || !LoadVulkan())
			{
				ps5log::Line("[ingamenx] Eden's Vulkan device gave no functions: Eden's own screens instead");
				return false;
			}
			VkQueue queue = VK_NULL_HANDLE;
			g.vk.getDeviceQueue(target.device, target.queueFamily, 0, &queue);
			const VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 16};
			VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
			poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
			poolInfo.maxSets = 16; // the font, the cover and its blur
			poolInfo.poolSizeCount = 1;
			poolInfo.pPoolSizes = &size;
			VkSamplerCreateInfo sampler{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
			sampler.magFilter = sampler.minFilter = VK_FILTER_LINEAR;
			sampler.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
			sampler.addressModeU = sampler.addressModeV = sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			sampler.maxLod = 1.0f;
			if (!queue || g.vk.createDescriptorPool(target.device, &poolInfo, nullptr, &g.pool) != VK_SUCCESS ||
				g.vk.createSampler(target.device, &sampler, nullptr, &g.sampler) != VK_SUCCESS)
			{
				ps5log::Line("[ingamenx] no descriptor pool or sampler: Eden's own screens instead");
				return false;
			}
			if (!ImGui_ImplVulkan_LoadFunctions([](const char* name, void* user) -> PFN_vkVoidFunction {
					const Gpu& gpu = *(const Gpu*)user;
					PFN_vkVoidFunction function = gpu.vk.getDeviceProcAddr(gpu.target.device, name);
					return function ? function : gpu.target.getInstanceProcAddr(gpu.target.instance, name);
				}, &g))
			{
				ps5log::Line("[ingamenx] ImGui's Vulkan functions did not load: Eden's own screens instead");
				return false;
			}

			// Lexend's weights at the menu's sizes, with the console's font for what Lexend lacks (a Russian
			// menu, a Japanese title), cut to the characters the language's words and the game's name have
			std::string title;
			{
				std::lock_guard lock(s_mutex);
				title = s_title + s_watermark; // the watermark's letters too
			}
			const ImWchar* ranges = ps5menu::GlyphRanges(title);
			int mergeFace = 0;
			const auto& merge = ps5menu::MergeFont(mergeFace);
			g.atlas = new ImFontAtlas();
			bool fonts = true;
#ifdef PLAYTENDEUX_DESKTOP
			// the controllers' buttons and the keys in the words too: every font has them
			static const ImWchar kPrompts[] = {0xf0000, 0xf0600, 0};
			const std::string prompts = ps5paths::Assets() + "/ui/fonts/prompts.ttf";
			g.scale = scale;
#endif
			auto add = [&](ps5menu::Weight weight, float size) -> ImFont* {
				ImFontConfig config{};
				config.FontDataOwnedByAtlas = false;
				config.OversampleH = 2;
				const auto& file = ps5menu::FontFile(weight);
				if (file.empty())
				{
					fonts = false;
					return nullptr;
				}
				ImFont* font = g.atlas->AddFontFromMemoryTTF((void*)file.data(), (int)file.size(), ps5menu::Grown(size) * scale, &config, ranges);
				if (!merge.empty())
				{
					ImFontConfig second{};
					second.FontDataOwnedByAtlas = false;
					second.MergeMode = true;
					second.FontNo = mergeFace;
					second.OversampleH = 2;
					g.atlas->AddFontFromMemoryTTF((void*)merge.data(), (int)merge.size(), ps5menu::Grown(size) * scale, &second, ranges);
				}
#ifdef PLAYTENDEUX_DESKTOP
				ImFontConfig third{};
				third.MergeMode = true;
				g.atlas->AddFontFromFileTTF(prompts.c_str(), ps5menu::Grown(size) * scale, &third, kPrompts);
#endif
				return font;
			};
			using ps5menu::Weight;
			g.head = add(Weight::SemiBold, ps5menu::kHeading);
			g.body = add(Weight::Medium, ps5menu::kBody);
			g.row = add(Weight::Regular, ps5menu::kLabel);
			g.small = add(Weight::Regular, ps5menu::kCaption);
			g.chip = add(Weight::SemiBold, ps5menu::kChip);
			g.big = add(Weight::SemiBold, ps5menu::kLoadingTitle);
			if (!fonts)
			{
				ps5log::Line("[ingamenx] the menu's fonts are not in {}/ui/fonts: Eden's own screens instead", ps5paths::Assets());
				return false;
			}
#ifdef PLAYTENDEUX_DESKTOP
			ps5menu::s_promptFont = g.atlas->AddFontFromFileTTF(prompts.c_str(), ps5menu::kPromptSize * scale, nullptr, kPrompts);
#endif
			g.context = ImGui::CreateContext(g.atlas);
			ImGui::SetCurrentContext(g.context);
			ImGuiIO& io = ImGui::GetIO();
			io.IniFilename = nullptr;

			ImGui_ImplVulkan_InitInfo info{};
			info.Instance = target.instance;
			info.PhysicalDevice = target.physicalDevice;
			info.Device = target.device;
			info.QueueFamily = target.queueFamily;
			info.Queue = queue;
			info.DescriptorPool = g.pool;
			info.MinImageCount = std::max(2u, target.imageCount);
			info.ImageCount = info.MinImageCount;
			if (!ImGui_ImplVulkan_Init(&info, target.renderPass))
			{
				ps5log::Line("[ingamenx] ImGui's Vulkan backend did not start: Eden's own screens instead");
				return false;
			}
			ps5log::Line("[ingamenx] ready: {}x{}, {} images{}", target.width, target.height, info.ImageCount,
				merge.empty() ? std::string() : fmt::format(", second font {}", ps5lang::GetMenuFont().path));
			return true;
		}

		// -- the loading screen ----------------------------------------------------------------------

		// the system it names: the Switch 2 side's program is built with PS5ECAM_SWITCH2 (its ecam.cmake)
#ifdef PS5ECAM_SWITCH2
		constexpr const char* kSystemName = "Nintendo Switch 2";
#else
		constexpr const char* kSystemName = "Nintendo Switch";
#endif

		std::string StepText()
		{
			switch ((Step)s_step.load())
			{
			case Step::Shaders:
				if (const size_t of = s_shadersOf; of > 0)
					return ps5menu::ShaderStep(s_shadersDone, of);
				return ps5menu::LoadingStep();
			case Step::Starting: return ps5menu::StartingStep();
			default: return ps5menu::LoadingStep();
			}
		}

		// Playtendeux's loading screen (app/loading_screen.h), as every side draws it; alpha falls as it
		// fades into the game
		void DrawLoading(float scale, float time, float alpha)
		{
			ps5menu::Loading loading;
			loading.system = kSystemName;
			{
				std::lock_guard lock(s_mutex);
				loading.title = s_title;
				loading.details = s_details;
			}
			loading.step = StepText();
			if (const size_t of = s_shadersOf; (Step)s_step.load() == Step::Shaders && of > 0)
				loading.progress = (float)s_shadersDone / of;
			loading.cover = {g.cover.id, g.cover.width, g.cover.height};
			loading.blur = {g.blur.id, g.blur.width, g.blur.height};
			loading.wordmark = {g.wordmarkPlay.id, g.wordmarkLetters.id};
			ps5menu::DrawLoading(ImGui::GetBackgroundDrawList(), ImGui::GetIO().DisplaySize, scale, ps5menu::kRed, // (dark on every theme)
				{g.big, g.chip, g.body, g.row, g.small}, loading, time, alpha);
			// this program starts on a black screen, to which the launcher went: it comes out of it
			if (const float dark = ps5menu::LoadingFadeAlpha(time); dark > 0 && alpha >= 1)
				ImGui::GetBackgroundDrawList()->AddRectFilled({0, 0}, ImGui::GetIO().DisplaySize, ps5menu::Colour(0, (uint8_t)(dark * 255 + 0.5f)));
		}

		// -- the menu --------------------------------------------------------------------------------

		std::string FilterName(int filter)
		{
			return Tr(kFilters[std::clamp(filter, 0, kFilterCount - 1)]);
		}

		std::string SpeedName(int index)
		{
			const int percent = kSpeedLimits[std::clamp(index, 0, 4)];
			// tr: no speed limit
			return percent ? Percent(percent) : std::string(TrC("speed limit", "None"));
		}

		std::string ControllerName(int controller)
		{
			return Tr(kControllers[std::clamp(controller + 1, 0, 5)]);
		}

		std::string AmiiboValue()
		{
			if (s_amiibo.empty())
				return Tr("None");
			const std::string& file = s_amiibo[s_amiiboSeries].files[s_amiiboIndex];
			const std::string name = ps5amiibo::FigureName(file);
			std::string answered;
			{
				std::lock_guard lock(s_mutex);
				answered = s_amiiboName;
			}
			// what came of the last one, while it is the one shown
			if (answered == file)
				switch ((AmiiboAnswer)s_amiiboAnswer.load())
				{
				// tr: {0} is an amiibo dump's file name
				case AmiiboAnswer::Touched: return TrF("Scanned {0}", name);
				// tr: the amiibo taken away from the controller, as from the Switch's NFC reader
				case AmiiboAnswer::Removed: return TrF("{0} removed", name);
				case AmiiboAnswer::NotAsked: return Tr("The game is not asking for one");
				case AmiiboAnswer::NotAnAmiibo: return Tr("Not an amiibo dump");
				case AmiiboAnswer::Unreadable: return Tr("Could not be read");
				default: break;
				}
			return name;
		}

		std::vector<ps5menu::Row> MenuRows(const Settings& settings, bool exitAfterGame)
		{
			using Row = ps5menu::Row;
			const std::string on = Tr("On"), off = Tr("Off");
			std::vector<Row> rows;
			Row graphics{"graphics", Tr("Graphics"), FilterName(settings.filter), false,
				Tr("Upscaling, anti-aliasing, frame generation and the performance overlay. Applies to all games."), {
				{"filter", TrF("Upscaling to {0}", g.target.height >= 2160 ? std::string("4K") : fmt::format("{}p", g.target.height)), FilterName(settings.filter), true,
					Tr("Bicubic is sharp, Bilinear softer, AMD FSR 1 keeps edges clean.")},
			}};
			// FSR 1's own setting, while it is the filter
			if (settings.filter == 1)
				graphics.rows.push_back({"sharpening", Tr("FSR sharpening"), SharpeningName(settings.sharpening), true,
					Tr("How much AMD FSR 1 sharpens the picture. 100% is the most.")});
			graphics.rows.push_back({"aa", Tr("Anti-aliasing"), Tr(kAntiAliasing[std::clamp(settings.antiAliasing, 0, 2)]), true,
				Tr("Smooths jagged edges. FXAA is lighter, SMAA cleaner but a little heavier.")});
			if (settings.canGenerate)
				graphics.rows.push_back({"framegen", Tr("Frame generation"), settings.frameGeneration ? on : off, true,
					Tr("Adds a frame between each pair, so 30 fps games play at 60.")});
			graphics.rows.push_back({"overlay", Tr("Performance overlay"), settings.overlay ? on : off, true,
				Tr("Shows frame rate and speed in a corner.")});
			rows.push_back(graphics);
			rows.push_back({"pace", Tr("Speed"), SpeedName(settings.speedLimit), false, Tr("How fast the game may run."), {
				{"speed", Tr("Speed limit"), SpeedName(settings.speedLimit), true,
					Tr("Above 100% speeds through slow parts. None runs as fast as possible. This game only.")},
			}});
			Row volume{"volume", Tr("Volume"), Percent(settings.volume), true, Tr("The game's sound. Left and Right change it by 10%.")};
			volume.slider = settings.volume / 100.0f;
			rows.push_back(volume);
			// tr: the emulated Switch's console mode: in its dock, or handheld
			const std::string mode = settings.docked ? TrC("switch mode", "Docked") : TrC("switch mode", "Handheld");
			rows.push_back({"controls", Tr("Controls"), fmt::format("{} · {}", mode, ControllerName(settings.controller)), false,
				Tr("Docked or handheld, controller type, vibration and stick deadzone."), {
				{"docked", Tr("Console mode"), mode, true,
					Tr("Docked looks sharpest. Handheld draws at a lower resolution and runs lighter. It switches at once.")},
				{"controller", Tr("Controller type"), ControllerName(settings.controller), true,
					Tr("The controller the game sees. Automatic is a Pro Controller. Handheld needs Handheld mode and is player 1 only. With a Left or Right Joy-Con, player 2 gets the other one. Some games ask you to press a button to confirm.")},
				{"vibration", Tr("Vibration"), settings.vibration ? on : off, true,
					Tr("DualSense rumble. Applies to every system, as in Settings > Controls.")},
				{"deadzone", Tr("Stick deadzone"), Percent(settings.deadzone), true,
					Tr("How far a stick moves before the game sees it. Raise it if a character or the camera drifts.")},
			}});
			// every button, as Settings > Controls > Buttons has them, set here without leaving the game
			rows.push_back(s_buttonsMenu.Category(ButtonRows(settings), ps5menu::HeldInput(s_buttons.load()), Now(), false,
				Tr("Puts every button back to default. Hold Cross to confirm.")));
			// tr: amiibo is Nintendo's name for its figures, as it writes it in the language
			Row amiibo{"amiibo", Tr("Amiibo"), AmiiboValue(), true,
				// tr: {0} is the app's data folder: /data/playtendeux, or the Playtendeux-data folder on the drive the app is installed on
				s_amiibo.empty() ? TrF("Put amiibo dumps (.bin) in {0}/amiibo to scan them here.", s_root) :
								   Tr("Left and Right choose an amiibo. Cross scans it when the game asks; press again to remove it.")};
			if (s_amiibo.size() > 1)
				// dumps in folders, a series each: the series, then the figures in it
				rows.push_back({"amiibo-page", Tr("Amiibo"), amiibo.value, false, amiibo.help, {
					// tr: a folder of amiibo dumps, as they are shared: Kirby, Metroid...
					{"amiibo-series", Tr("Amiibo series"), ps5amiibo::SeriesName(s_amiibo[s_amiiboSeries]), true,
						TrF("Left and Right choose a series (a folder in {0}/amiibo).", s_root)},
					amiibo,
				}});
			else
				rows.push_back(amiibo);
			// the room joined for the game (the launcher's Multiplayer page), and who is in it
			Room room;
			{
				std::lock_guard lock(s_mutex);
				room = s_room;
			}
			if (room.joined || room.lost)
			{
				Row players{"room", Tr("Room"), room.lost ? std::string(Tr("Connection lost")) : room.name, false,
					Tr("The room for this game. Choose Local Wireless (or local play) in the game to play with others.")};
				for (size_t i = 0; i < room.members.size(); i++)
					players.rows.push_back({fmt::format("member{}", i), room.members[i], "", false, Tr("In the room.")});
				if (players.rows.empty())
					players.rows.push_back({"nomembers", Tr("Nobody else yet"), "", false, Tr("Players appear here as they join.")});
				else if (!room.lost)
					// tr: how many players are in the room
					players.value = fmt::format("{} · {}", room.name, ps5lang::TrP((int)room.members.size(), "{0} player", "{0} players"));
				rows.push_back(players);
			}
			// a home screen tile's game closes the app instead, as the row says (#48)
			Row leave = exitAfterGame ?
				Row{"leave", Tr("Quit to the home screen"), "", false,
					Tr("Closes the game and Playtendeux. Unsaved progress is lost. Hold Cross.")} :
				Row{"leave", Tr("Quit to the library"), "", false,
					Tr("Closes the game and goes to the library. Unsaved progress is lost. Hold Cross.")};
			leave.apart = true;
			leave.hold = true;
			rows.push_back(leave);
			return rows;
		}

		// The quick actions above the list: back to the game, docked or handheld, and the amiibo chosen in
		// the list touched to the controller
		std::vector<ps5menu::Tile> Tiles(const Settings& settings)
		{
			// tr: the quick actions: big tiles at the top of the in-game menu, a word or two each
			return {{"resume", Tr("Resume"), "resume"},
				{"docked", Tr("Console mode"), "swap", settings.docked ? TrC("switch mode", "Docked") : TrC("switch mode", "Handheld")},
				{"amiibo", Tr("Amiibo"), "amiibo", s_amiibo.empty() ? Tr("None") : Tr("Scan")}};
		}

		void FindAmiibo()
		{
			s_amiibo = ps5amiibo::Find(s_root + "/amiibo");
			s_amiiboSeries = s_amiibo.empty() ? 0 : std::clamp(s_amiiboSeries, 0, (int)s_amiibo.size() - 1);
			s_amiiboIndex = s_amiibo.empty() ? 0 : std::clamp(s_amiiboIndex, 0, (int)s_amiibo[s_amiiboSeries].files.size() - 1);
		}

		// a step through count choices: Left and Right, or Cross onwards
		int Cycle(int index, int count, const ps5menu::Action& action)
		{
			return (std::clamp(index, 0, count - 1) + (action.change ? action.change : 1) + count) % count;
		}

		void Act(const ps5menu::Action& action, const Settings& settings)
		{
			const std::string& id = action.id;
			Settings next = settings;
			if (id == "resume")
			{
				CloseMenu();
				return;
			}
			if (id == "leave")
			{
				s_leave = true; // held to here
				CloseMenu();
				return;
			}
			if (ps5menu::ButtonsMenu::Asked asked; s_buttonsMenu.Act(action, Now(), asked))
			{
				if (!asked.reset)
					return;
				const Settings defaults;
				std::copy(std::begin(defaults.buttons), std::end(defaults.buttons), std::begin(next.buttons));
				std::lock_guard lock(s_mutex);
				s_settings = next;
				s_changed = true;
				s_everChanged = true;
				return;
			}
			if (id == "amiibo-series")
			{
				if (!s_amiibo.empty())
				{
					s_amiiboSeries = ps5amiibo::Step(s_amiiboSeries, action.change ? action.change : 1, (int)s_amiibo.size());
					s_amiiboIndex = 0;
				}
				return;
			}
			if (id == "amiibo")
			{
				if (s_amiibo.empty())
					return;
				const std::vector<std::string>& files = s_amiibo[s_amiiboSeries].files;
				if (!action.chosen)
				{
					s_amiiboIndex = ps5amiibo::Step(s_amiiboIndex, action.change, (int)files.size());
					return;
				}
				// the one shown, touched; touched again (it is still on the controller), taken away
				const std::string& name = files[s_amiiboIndex];
				std::lock_guard lock(s_mutex);
				const bool there = s_amiiboName == name && (AmiiboAnswer)s_amiiboAnswer.load() == AmiiboAnswer::Touched;
				s_amiiboRequest = there ? std::string() : s_root + "/amiibo/" + name;
				s_amiiboName = name;
				s_amiiboAnswer = -1;
				s_amiiboAsked = true;
				return;
			}
			if (id == "filter")
				next.filter = Cycle(settings.filter, kFilterCount, action);
			else if (id == "sharpening")
				next.sharpening = kSharpening[Cycle(SharpeningIndex(settings.sharpening), kSharpeningCount, action)];
			else if (id == "aa")
				next.antiAliasing = Cycle(settings.antiAliasing, 3, action);
			else if (id == "framegen")
				next.frameGeneration = !settings.frameGeneration;
			else if (id == "overlay")
				next.overlay = !settings.overlay;
			else if (id == "speed")
				next.speedLimit = Cycle(settings.speedLimit, 5, action);
			else if (id == "volume")
				next.volume = action.chosen && settings.volume >= 100 ? 0 : std::clamp(settings.volume + action.change * 10, 0, 100);
			else if (id == "docked")
			{
				// the handheld controller is not played docked: a Pro Controller then
				next.docked = !settings.docked;
				if (next.docked && settings.controller == kHandheld)
					next.controller = -1;
			}
			else if (id == "controller")
			{
				next.controller = Cycle(settings.controller + 1, 6, action) - 1;
				if (next.controller == kHandheld)
					next.docked = false;
			}
			else if (id == "vibration")
				next.vibration = !settings.vibration;
			else if (id == "deadzone")
				next.deadzone = action.chosen && settings.deadzone >= kDeadzoneMost ? 0 :
					std::clamp(settings.deadzone + (action.change ? action.change : 1) * kDeadzoneStep, 0, kDeadzoneMost);
			else
				return;
			std::lock_guard lock(s_mutex);
			s_settings = next;
			s_changed = true;
			s_everChanged = true;
		}

		bool s_exitAfterGame = false;

		void DrawMenu(float scale)
		{
			Settings settings;
			std::string title, details;
			{
				std::lock_guard lock(s_mutex);
				settings = s_settings;
				title = s_title;
				details = s_details;
			}
			if (s_menuFresh.exchange(false))
			{
#ifdef PS5ECAM_SWITCH2
				s_side.Reset(ps5menu::Machine::Switch2);
#else
				s_side.Reset(ps5menu::Machine::Switch);
#endif
				s_buttonsMenu.Reset();
				FindAmiibo();
			}
			// Buttons: while one waits for its press, the controller is that wait's and the sheet's is still.
			// The touchpad's click counts, as - has it; the D-pad and the sticks stay the Switch's own.
			uint32_t menuButtons = s_menuButtons;
			if (s_buttonsMenu.Busy())
			{
				menuButtons = 0;
				const uint32_t buttons = s_buttons;
				const bool touchpad = buttons & ps5pad::kTouchPad;
				const int held = ps5menu::HeldInput(buttons);
				const auto asked = s_buttonsMenu.Capture(held, held == ps5menu::kInputNone && !touchpad, touchpad, false,
					PadButton(touchpad ? ps5menu::kInputTouchPad : held) >= 0, Now());
				if (asked.index >= 0)
				{
					SetButton(settings, asked.index, PadButton(asked.input));
					std::lock_guard lock(s_mutex);
					s_settings = settings;
					s_changed = true;
					s_everChanged = true;
				}
			}
			bool close = false;
			const ps5menu::Action action = s_side.Update(MenuRows(settings, s_exitAfterGame), Tiles(settings), menuButtons, Now(), close);
			if (close)
			{
				CloseMenu();
				return;
			}
			if (!action.id.empty())
			{
				Act(action, settings);
				std::lock_guard lock(s_mutex);
				settings = s_settings;
			}
			ImGuiIO& io = ImGui::GetIO();
			const ImVec2 origin{(io.DisplaySize.x - 1920.0f * scale) * 0.5f, (io.DisplaySize.y - 1080.0f * scale) * 0.5f};
			const ps5menu::Canvas canvas{ImGui::GetForegroundDrawList(), scale, origin, Colours()};
			ps5menu::Header header;
#ifdef PS5ECAM_SWITCH2
			header.system = "Switch 2";
#else
			header.system = "Switch";
#endif
			header.status = Tr("Running"); // the game runs on behind the menu, as Cemu's does (ingame.h)
			header.title = title;
			header.details = details;
			header.cover = g.cover.id;
			header.coverWidth = (float)g.cover.width;
			header.coverHeight = (float)g.cover.height;
			header.pad = g.pad.id;
			header.wordmark = {g.wordmarkPlay.id, g.wordmarkLetters.id};
			s_side.Draw(canvas, {g.head, g.body, g.row, g.small, g.chip}, header, MenuRows(settings, s_exitAfterGame), Tiles(settings),
				{{"cross", Tr("Choose")}, {"leftright", Tr("Change")}, {"circle", s_side.Open().empty() ? Tr("Back to the game") : Tr("Back")}});
		}

		// The controller as the menu reads it: the left stick's directions as the D-pad's
		void Input()
		{
			uint32_t buttons = s_buttons;
			const uint8_t x = s_leftX, y = s_leftY;
			if (y < 64)
				buttons |= ps5pad::kUp;
			else if (y > 192)
				buttons |= ps5pad::kDown;
			if (x < 64)
				buttons |= ps5pad::kLeft;
			else if (x > 192)
				buttons |= ps5pad::kRight;
			s_menuButtons = buttons & ps5pad::kTouchPad ? 0 : buttons; // a shortcut's buttons are not the menu's
			ImGuiIO& io = ImGui::GetIO();
			io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
			io.MouseDown[0] = false;
		}
	}

	void Start(const Settings& settings)
	{
		std::ifstream in(SessionFile());
		std::string title, details, cover, language, font, game, watermark, root = ps5paths::kDefaultRoot;
		std::string wordmark[2];
		int face = 0;
		bool exitAfterGame = false;
		for (std::string line; std::getline(in, line);)
		{
			const size_t equals = line.find('=');
			if (equals == std::string::npos)
				continue;
			const std::string key = line.substr(0, equals), value = line.substr(equals + 1);
			if (key == "title")
				title = value;
			else if (key == "details")
				details = value;
			else if (key == "cover")
				cover = value;
			else if (key == "wordmark")
				wordmark[0] = value;
			else if (key == "wordmark_colour")
				wordmark[1] = value;
			else if (key == "language")
				language = value;
			else if (key == "font")
				font = value;
			else if (key == "face")
				face = std::atoi(value.c_str());
			else if (key == "exit")
				exitAfterGame = value == "1";
			else if (key == "game")
				game = value;
			else if (key == "root" && !value.empty())
				root = value;
			else if (key == "menu")
				ps5menu::s_design = ps5menu::DesignOf(0, std::atoi(value.c_str())); // as the launcher has it (menu_design.h)
			else if (key == "corners")
				ps5menu::s_corners = std::clamp((float)std::atof(value.c_str()), 0.0f, 1.5f);
			else if (key == "festive")
				ps5festive::FromSession(std::atoi(value.c_str()));
			else if (key.rfind("colour.", 0) == 0)
			{
				// the launcher's theme's colours (menu_theme.h): the menus are drawn in them, as the launcher was
				if (uint32_t* colour = ps5menu::ThemeColour(std::string_view(key).substr(7)))
					*colour = (uint32_t)std::strtoul(value.c_str(), nullptr, 16);
			}
			else if (key == "watermark")
				watermark = value; // a pre-release's (app/prerelease.h), in the menus' language; none in a release
			else if (key == "access" && value.size() >= 3) // Settings > Accessibility (app/menu_access.h)
				ps5menu::CurrentAccess() = {value[0] == '1', value[1] == '1', value[2] == '1'};
		}
		const bool session = in.is_open() && !title.empty();
		in.close();
		std::remove(SessionFile().c_str()); // this game's: the next one leaves its own
		ps5lang::Load(language);
		ps5lang::SetMenuFont({font, face});
		{
			std::lock_guard lock(s_mutex);
			s_title = title;
			s_details = details;
			s_coverPath = cover;
			s_wordmarkPath[0] = wordmark[0];
			s_wordmarkPath[1] = wordmark[1];
			s_game = game;
			s_root = root;
			s_watermark = watermark;
			s_session = session;
			s_settings = settings;
			s_everChanged = false;
			s_exitAfterGame = exitAfterGame;
			s_loading = session;
		}
		ps5log::Line("[ingamenx] {}: {}", session ? title : std::string("no session file"),
			session ? "Playtendeux's loading screen and menu" : "Eden's own loading screen, no menu");
		// from here until Eden's program says otherwise, a session that never ends was a crash
		if (session)
			WriteResult("running");
	}

	void WriteResult(const char* state, const std::string& error)
	{
		Settings settings;
		std::string game;
		bool changed;
		{
			std::lock_guard lock(s_mutex);
			settings = s_settings;
			game = s_game;
			changed = s_everChanged;
		}
		const std::string file = ResultFile(), staged = file + ".new";
		{
			std::ofstream out(staged, std::ios::trunc);
			std::string why = error;
			std::replace(why.begin(), why.end(), '\n', ' ');
			out << "state=" << state << '\n';
			if (!why.empty())
				out << "error=" << why << '\n';
			if (!game.empty())
				out << "game=" << game << '\n';
			if (changed)
				out << "changed=1\nfilter=" << settings.filter << "\nantiAliasing=" << settings.antiAliasing << "\nsharpening="
					<< settings.sharpening << "\nframeGeneration=" << settings.frameGeneration << "\noverlay=" << settings.overlay
					<< "\nspeedLimit=" << settings.speedLimit << "\nvolume=" << settings.volume << "\ndocked=" << settings.docked
					<< "\ncontroller=" << settings.controller << "\nvibration=" << settings.vibration << "\ndeadzone=" << settings.deadzone
					<< '\n';
			if (changed)
			{
				// each Switch button's DualSense button, by Eden's numbers (Settings' buttons)
				out << "buttons=";
				for (int game = 0; game < Settings::kButtons; game++)
					out << (game ? "," : "") << settings.buttons[game];
				out << '\n';
			}
			if (!out)
			{
				ps5log::Line("[ingamenx] {} could not be written", staged);
				return;
			}
		}
		std::rename(staged.c_str(), file.c_str());
		ps5log::Line("[ingamenx] result: {}{}", state, error.empty() ? std::string() : ": " + error);
	}

	void SetRoom(const Room& room)
	{
		std::lock_guard lock(s_mutex);
		s_room = room;
	}

	bool TakeAmiiboRequest(std::string& path)
	{
		std::lock_guard lock(s_mutex);
		if (!s_amiiboAsked)
			return false;
		s_amiiboAsked = false;
		path = s_amiiboRequest;
		return true;
	}

	void SetAmiiboAnswer(AmiiboAnswer answer)
	{
		s_amiiboAnswer = (int)answer;
		ps5log::Line("[ingamenx] amiibo: answer {}", (int)answer);
	}

	void SetLoading(Step step)
	{
		s_step = (int)step;
	}

	void SetShaders(size_t done, size_t of)
	{
		s_shadersDone = done;
		s_shadersOf = of;
	}

	void EndLoading()
	{
		if (s_drawsLoading)
		{
			s_loadingEndedAt = Now();
			ps5memory::LogFirstFrame("ingamenx");
		}
		s_loading = false;
		s_drawsLoading = false;
	}

	bool DrawsLoading()
	{
		return s_drawsLoading;
	}

	bool Controller(uint32_t buttons, uint8_t leftX, uint8_t leftY)
	{
		s_buttons = buttons;
		s_leftX = leftX;
		s_leftY = leftY;
		if (s_open)
			return true;
		if (s_release && buttons == 0)
			s_release = false;
		return s_release;
	}

	void ToggleMenu()
	{
		if (!s_ready || s_loading)
			return; // nothing to draw it with yet, or the game is still loading
		const bool open = !s_open;
		if (open)
		{
			s_menuFresh = true;
			s_open = true;
		}
		else
			CloseMenu();
		ps5log::Line("[ingamenx] the menu {}", open ? "opens" : "closes");
	}

	bool MenuOpen()
	{
		return s_open || s_release;
	}

	bool TakeChanges(Settings& settings)
	{
		std::lock_guard lock(s_mutex);
		if (!s_changed)
			return false;
		s_changed = false;
		settings = s_settings;
		return true;
	}

	bool TakeLeaveRequest()
	{
		return s_leave.exchange(false);
	}

#ifdef PLAYTENDEUX_DESKTOP
	void EndDevice()
	{
		s_ready = false;
		if (s_open)
			CloseMenu();
		ps5menu::s_promptFont = nullptr;
		for (Gpu& old : s_retired)
			Destroy(old);
		s_retired.clear();
		Destroy(g);
		std::lock_guard lock(s_mutex);
		s_loadingEndedAt = 0;
		s_loading = s_session; // a game of several programs starts the next on a new device
	}
#endif

	void Record(const Target& target)
	{
#ifdef PLAYTENDEUX_DESKTOP
		// the window at another size: the menu's words made again for it, once it has held still
		if (g.ready && !target.insideRenderPass)
		{
			std::erase_if(s_retired, [](Gpu& old) {
				if (++old.age < 32)
					return false;
				Destroy(old);
				return true;
			});
			if (target.width != g.target.width || target.height != g.target.height)
				g.resizedAt = Now();
			else if (g.resizedAt && Now() - g.resizedAt > 250000)
			{
				g.resizedAt = 0;
				if (target.height / 1080.0f != g.scale)
				{
					const uint64_t firstAt = g.firstAt;
					s_retired.push_back(std::exchange(g, {}));
					g.firstAt = firstAt;
				}
			}
		}
#endif
		if (g.failed)
			return;
		if (!target.insideRenderPass)
		{
			g.pending = false;
			bool session;
			{
				std::lock_guard lock(s_mutex);
				session = s_session;
			}
			if (!session)
				return; // started without the launcher's word: Eden's own screens, no menu
			const bool loading = s_loading;
			// the game's first frames, the loading screen fading over them
			const uint64_t endedAt = s_loadingEndedAt;
			const float sinceEnd = endedAt ? (Now() - endedAt) / 1e6f : ps5menu::kLoadingFade;
			const bool fading = !loading && sinceEnd < ps5menu::kLoadingFade;
			const bool open = s_open;
			// made ready at the first frame, loading screen or not: the menu needs it later
			if (!g.ready)
			{
				if (!Initialize(target, target.height / 1080.0f))
				{
					g.failed = true;
					s_drawsLoading = false;
					return;
				}
				g.ready = true;
				s_ready = true;
			}
			// Eden makes its window pass again when the filter or the swapchain's image count changes (the
			// game's first frame after the loading screen, a filter chosen in the menu). Each one has the
			// same single attachment, in the swapchain's format, so ImGui's pipeline draws in any of them
			if (target.renderPass != g.target.renderPass || target.width != g.target.width || target.height != g.target.height)
			{
				ps5log::Line("[ingamenx] Eden's window pass made again ({}x{}): drawn in the new one", target.width, target.height);
				g.target.renderPass = target.renderPass;
				g.target.width = target.width;
				g.target.height = target.height;
			}
			ImGui::SetCurrentContext(g.context);
			if (!g.fontsUploaded)
			{
				ImGui_ImplVulkan_CreateFontsTexture(target.commandBuffer);
				g.fontsUploaded = true;
				g.uploadAge = 0;
			}
			else if (g.uploadAge >= 0 && ++g.uploadAge > 16)
			{
				ImGui_ImplVulkan_DestroyFontUploadObjects();
				g.uploadAge = -1;
			}
			if (!g.picturesTried)
				MakePictures(target.commandBuffer);
			std::string watermark;
			{
				std::lock_guard lock(s_mutex);
				watermark = s_watermark;
			}
			if (!loading && !open && !fading && watermark.empty())
				return; // made ready for the menu, nothing to draw
			ImGuiIO& io = ImGui::GetIO();
			io.DisplaySize = {(float)target.width, (float)target.height};
			static uint64_t last = 0;
			const uint64_t now = Now();
			if (!g.firstAt)
				g.firstAt = now;
			io.DeltaTime = last && now > last ? std::min((now - last) / 1e6f, 0.25f) : 1.0f / 60.0f;
			last = now;
			Input();
			ImGui_ImplVulkan_NewFrame();
			ImGui::NewFrame();
			const float drawScale = target.height / 1080.0f;
			if (loading)
			{
				DrawLoading(drawScale, (now - g.firstAt) / 1e6f, 1.0f);
				s_drawsLoading = true;
			}
			else if (open)
				DrawMenu(drawScale);
			else if (fading)
				DrawLoading(drawScale, (now - g.firstAt) / 1e6f, ps5menu::LoadingFadeAlpha(sinceEnd));
			ps5menu::DrawWatermark(ImGui::GetForegroundDrawList(), g.chip, drawScale, watermark);
			ImGui::Render();
			g.pending = true;
			return;
		}
		if (!g.pending || target.renderPass != g.target.renderPass)
			return;
		g.pending = false;
		ImGui::SetCurrentContext(g.context);
		ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), target.commandBuffer);
	}
}
