// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PlayTendeux for PC: what draws the in-game menu (port/app/ingame3ds.cpp). Dear ImGui's Vulkan backend as its
// project has it, read into this file, as what a lost device leaves in it is reached nowhere else; and the
// pictures the menu shows, each an image of its own.
#include "../../port/ps5/vulkan_display.h"

#include <backends/imgui_impl_vulkan.cpp>

#include "../compat/Cafe/HW/Latte/Renderer/Vulkan/VulkanAPI.h"
#include "../compat/imgui/imgui_impl_vulkan.h"
#include "../../port/ps5/log.h"

#include <fstream>
#include <iterator>
#include <mutex>

PFN_vkCreateDescriptorPool vkCreateDescriptorPool = nullptr;

bool InitializeGlobalVulkan()
{
	return ps5vk::GetInstanceProcAddr() != nullptr;
}

bool InitializeInstanceVulkan(VkInstance instance)
{
	vkCreateDescriptorPool = (PFN_vkCreateDescriptorPool)ps5vk::GetInstanceProcAddr()(instance, "vkCreateDescriptorPool");
	return vkCreateDescriptorPool && ImGui_ImplVulkan_LoadFunctions([](const char* name, void* from) {
		return ps5vk::GetInstanceProcAddr()((VkInstance)from, name);
	}, instance);
}

bool InitializeDeviceVulkan(VkDevice device)
{
	return device != VK_NULL_HANDLE; // the instance's commands serve its devices
}

// The menu's font when the app's own are missing: Cemu's on the console, one of the system's here
uint8* extractCafeDefaultFont(sint32* size)
{
	static std::vector<char> file;
	if (file.empty())
		for (const char* path : {"C:/Windows/Fonts/segoeui.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf"})
			if (std::ifstream in(path, std::ios::binary); in)
			{
				file.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
				break;
			}
	*size = (sint32)file.size();
	return (uint8*)file.data();
}

namespace
{
	struct Texture
	{
		VkImage image = VK_NULL_HANDLE;
		VkImageView view = VK_NULL_HANDLE;
		VkSampler sampler = VK_NULL_HANDLE;
		VkDeviceMemory memory = VK_NULL_HANDLE, uploadMemory = VK_NULL_HANDLE;
		VkBuffer upload = VK_NULL_HANDLE; // its pixels, kept as long: the copy runs with the frame it is drawn in
	};
	std::map<ImTextureID, Texture> s_textures; // by their descriptor set, which is how ImGui names them

	void Free(const ImGui_ImplVulkan_InitInfo& v, Texture& texture)
	{
		vkDestroySampler(v.Device, texture.sampler, nullptr);
		vkDestroyImageView(v.Device, texture.view, nullptr);
		vkDestroyImage(v.Device, texture.image, nullptr);
		vkDestroyBuffer(v.Device, texture.upload, nullptr);
		vkFreeMemory(v.Device, texture.memory, nullptr);
		vkFreeMemory(v.Device, texture.uploadMemory, nullptr);
		texture = {};
	}

	bool Allocate(const ImGui_ImplVulkan_InitInfo& v, const VkMemoryRequirements& needs, VkMemoryPropertyFlags kind, VkDeviceMemory& memory)
	{
		VkMemoryAllocateInfo info{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
		info.allocationSize = needs.size;
		info.memoryTypeIndex = ImGui_ImplVulkan_MemoryType(kind, needs.memoryTypeBits);
		return info.memoryTypeIndex != 0xffffffff && vkAllocateMemory(v.Device, &info, nullptr, &memory) == VK_SUCCESS;
	}

	bool Make(const ImGui_ImplVulkan_InitInfo& v, Texture& texture, const std::vector<uint8_t>& pixels, const Vector2i& size)
	{
		VkImageCreateInfo image{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
		image.imageType = VK_IMAGE_TYPE_2D;
		image.format = VK_FORMAT_R8G8B8A8_UNORM;
		image.extent = {(uint32_t)size.x, (uint32_t)size.y, 1};
		image.mipLevels = image.arrayLayers = 1;
		image.samples = VK_SAMPLE_COUNT_1_BIT;
		image.tiling = VK_IMAGE_TILING_OPTIMAL;
		image.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
		if (vkCreateImage(v.Device, &image, nullptr, &texture.image) != VK_SUCCESS)
			return false;
		VkMemoryRequirements needs;
		vkGetImageMemoryRequirements(v.Device, texture.image, &needs);
		if (!Allocate(v, needs, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, texture.memory) || vkBindImageMemory(v.Device, texture.image, texture.memory, 0) != VK_SUCCESS)
			return false;
		VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
		view.image = texture.image;
		view.viewType = VK_IMAGE_VIEW_TYPE_2D;
		view.format = image.format;
		view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
		VkSamplerCreateInfo sampler{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
		sampler.magFilter = sampler.minFilter = VK_FILTER_LINEAR;
		sampler.addressModeU = sampler.addressModeV = sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
		VkBufferCreateInfo buffer{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
		buffer.size = pixels.size();
		buffer.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
		if (vkCreateImageView(v.Device, &view, nullptr, &texture.view) != VK_SUCCESS || vkCreateSampler(v.Device, &sampler, nullptr, &texture.sampler) != VK_SUCCESS ||
			vkCreateBuffer(v.Device, &buffer, nullptr, &texture.upload) != VK_SUCCESS)
			return false;
		vkGetBufferMemoryRequirements(v.Device, texture.upload, &needs);
		void* mapped = nullptr;
		if (!Allocate(v, needs, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, texture.uploadMemory) ||
			vkBindBufferMemory(v.Device, texture.upload, texture.uploadMemory, 0) != VK_SUCCESS ||
			vkMapMemory(v.Device, texture.uploadMemory, 0, VK_WHOLE_SIZE, 0, &mapped) != VK_SUCCESS)
			return false;
		std::memcpy(mapped, pixels.data(), pixels.size());
		vkUnmapMemory(v.Device, texture.uploadMemory);
		return true;
	}
}

ImTextureID ImGui_ImplVulkan_GenerateTexture(VkCommandBuffer commands, const std::vector<uint8_t>& pixels, const Vector2i& size)
{
	const ImGui_ImplVulkan_InitInfo& v = ImGui_ImplVulkan_GetBackendData()->VulkanInitInfo;
	Texture texture;
	if (size.x <= 0 || size.y <= 0 || pixels.size() < (size_t)size.x * size.y * 4 || !Make(v, texture, pixels, size))
	{
		ps5log::Line("[menu] a picture of {}x{} could not be made", size.x, size.y);
		Free(v, texture);
		return nullptr;
	}
	VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
	barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
	barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
	barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = texture.image;
	barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
	vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
	VkBufferImageCopy region{};
	region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
	region.imageExtent = {(uint32_t)size.x, (uint32_t)size.y, 1};
	vkCmdCopyBufferToImage(commands, texture.upload, texture.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
	barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
	barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
	barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
	barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
	const ImTextureID id = (ImTextureID)ImGui_ImplVulkan_AddTexture(texture.sampler, texture.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
	s_textures[id] = texture;
	return id;
}

void ImGui_ImplVulkan_DeleteTexture(ImTextureID id)
{
	const auto found = s_textures.find(id);
	if (found == s_textures.end())
		return;
	const ImGui_ImplVulkan_InitInfo& v = ImGui_ImplVulkan_GetBackendData()->VulkanInitInfo;
	ImGui_ImplVulkan_RemoveTexture((VkDescriptorSet)id);
	Free(v, found->second);
	s_textures.erase(found);
}

void ImGui_ImplVulkan_LetGo()
{
	const ImGui_ImplVulkan_Data* data = ImGui_ImplVulkan_GetBackendData();
	if (!data)
		return;
	const ImGui_ImplVulkan_InitInfo v = data->VulkanInitInfo;
	vkDeviceWaitIdle(v.Device);
	while (!s_textures.empty())
		ImGui_ImplVulkan_DeleteTexture(s_textures.begin()->first);
	ImGui_ImplVulkan_Shutdown();
	((PFN_vkDestroyDescriptorPool)ps5vk::GetInstanceProcAddr()(v.Instance, "vkDestroyDescriptorPool"))(v.Device, v.DescriptorPool, nullptr);
	ImGui::GetIO().Fonts->SetTexID(nullptr);
}

void ImGui_ImplVulkan_ForgetDeviceObjects()
{
	s_textures.clear();
	ImGuiIO& io = ImGui::GetIO();
	if (ImGui_ImplVulkan_Data* data = ImGui_ImplVulkan_GetBackendData())
	{
		IM_FREE(data->MainWindowRenderBuffers.FrameRenderBuffers);
		IM_DELETE(data);
	}
	io.BackendRendererUserData = nullptr;
	io.BackendRendererName = nullptr;
	io.Fonts->SetTexID(nullptr); // its descriptor set went with the device's pool
}
