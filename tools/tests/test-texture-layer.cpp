// SPDX-License-Identifier: GPL-3.0-or-later
// The texture layer's ASTC to BC shader (port/texture/astc_to_bc.comp) on this PC's Vulkan (lavapipe
// in CI), held against ARM's reference codec, astcenc, and against stb_dxt, the BC encoder of Eden's
// CPU path (tools/tests/test-texture-layer.sh builds and runs it):
//
//   1. Its ASTC decoding is exact: every texel of every footprint, from textures astcenc made and
//      from random and bit-flipped blocks (reserved modes, HDR endpoints and malformed blocks
//      included), equals astcenc's decode_unorm8 output.
//   2. The Tegra block-linear input (GOB layouts, Switch 2 GOBs too), layers and offsets give the
//      same texels as the linear input.
//   3. Its BC1, BC1 with one-bit alpha, BC3, BC4 and BC5 decode within a hair of stb_dxt's quality
//      or better (PSNR against astcenc's decoding of the same ASTC), and say what the texture's
//      alpha is (the status word).
//
//   test-texture-layer SHADER.spv WORK_DIR REPO_ROOT    (ASTCENC: the astcenc program)

#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <random>
#include <string>
#include <vector>

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_DXT_IMPLEMENTATION
#include "stb_dxt.h"
#include "stb_image.h"
#include "stb_image_write.h"

#include "texture/astc_to_bc.h"

using ps5texture::BcFormat;
using ps5texture::Level;

namespace {

int failures = 0;

void Fail(const std::string& what) {
    std::fprintf(stderr, "FAIL: %s\n", what.c_str());
    ++failures;
}

[[noreturn]] void Die(const std::string& what) {
    std::fprintf(stderr, "test-texture-layer: %s\n", what.c_str());
    std::exit(2);
}

void Check(VkResult result, const char* what) {
    if (result != VK_SUCCESS) {
        Die(std::string(what) + " failed (" + std::to_string(result) + ")");
    }
}

std::vector<uint8_t> ReadFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        Die("cannot read " + path);
    }
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(file), {});
}

void WriteFile(const std::string& path, const std::vector<uint8_t>& data) {
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    if (!file) {
        Die("cannot write " + path);
    }
}

// ---------------------------------------------------------------------------------------------
// The GPU

struct Gpu {
    VkInstance instance{};
    VkPhysicalDevice physical{};
    VkDevice device{};
    VkQueue queue{};
    uint32_t family = 0;
    VkDescriptorSetLayout set_layout{};
    VkPipelineLayout layout{};
    VkPipeline pipeline{};
    VkCommandPool pool{};
    VkDescriptorPool descriptors{};
    VkPhysicalDeviceMemoryProperties memory{};
    std::string name;
};

struct Buffer {
    VkBuffer buffer{};
    VkDeviceMemory memory{};
    void* data = nullptr;
    VkDeviceSize size = 0;
};

Buffer MakeBuffer(Gpu& gpu, VkDeviceSize size) {
    Buffer b;
    b.size = std::max<VkDeviceSize>(size, 16);
    const VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, nullptr, 0, b.size,
                                  VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_SHARING_MODE_EXCLUSIVE, 0, nullptr};
    Check(vkCreateBuffer(gpu.device, &info, nullptr, &b.buffer), "vkCreateBuffer");
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(gpu.device, b.buffer, &req);
    const VkMemoryPropertyFlags want = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    uint32_t type = UINT32_MAX;
    for (uint32_t i = 0; i < gpu.memory.memoryTypeCount; ++i) {
        if ((req.memoryTypeBits & (1u << i)) && (gpu.memory.memoryTypes[i].propertyFlags & want) == want) {
            type = i;
            break;
        }
    }
    if (type == UINT32_MAX) {
        Die("no host-visible memory");
    }
    const VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, req.size, type};
    Check(vkAllocateMemory(gpu.device, &alloc, nullptr, &b.memory), "vkAllocateMemory");
    Check(vkBindBufferMemory(gpu.device, b.buffer, b.memory, 0), "vkBindBufferMemory");
    Check(vkMapMemory(gpu.device, b.memory, 0, VK_WHOLE_SIZE, 0, &b.data), "vkMapMemory");
    std::memset(b.data, 0, b.size);
    return b;
}

void FreeBuffer(Gpu& gpu, Buffer& b) {
    vkUnmapMemory(gpu.device, b.memory);
    vkDestroyBuffer(gpu.device, b.buffer, nullptr);
    vkFreeMemory(gpu.device, b.memory, nullptr);
}

Gpu MakeGpu(const std::string& spirv_path) {
    Gpu gpu;
    const VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO, nullptr, "test-texture-layer", 1, nullptr, 0,
                                VK_API_VERSION_1_1};
    const VkInstanceCreateInfo instance_info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, nullptr, 0, &app, 0, nullptr, 0,
                                             nullptr};
    Check(vkCreateInstance(&instance_info, nullptr, &gpu.instance), "vkCreateInstance");
    uint32_t count = 0;
    vkEnumeratePhysicalDevices(gpu.instance, &count, nullptr);
    std::vector<VkPhysicalDevice> devices(count);
    vkEnumeratePhysicalDevices(gpu.instance, &count, devices.data());
    if (devices.empty()) {
        Die("no Vulkan device (install mesa-vulkan-drivers for lavapipe)");
    }
    // TEXTURE_LAYER_DEVICE picks a device by part of its name; otherwise a CPU one (lavapipe), the
    // same as CI, when there is one.
    const char* wanted = std::getenv("TEXTURE_LAYER_DEVICE");
    gpu.physical = devices[0];
    for (VkPhysicalDevice device : devices) {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(device, &props);
        const bool match = wanted ? std::strstr(props.deviceName, wanted) != nullptr
                                  : props.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU;
        if (match) {
            gpu.physical = device;
            break;
        }
    }
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(gpu.physical, &props);
    gpu.name = props.deviceName;
    vkGetPhysicalDeviceMemoryProperties(gpu.physical, &gpu.memory);
    uint32_t families = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(gpu.physical, &families, nullptr);
    std::vector<VkQueueFamilyProperties> family_props(families);
    vkGetPhysicalDeviceQueueFamilyProperties(gpu.physical, &families, family_props.data());
    gpu.family = UINT32_MAX;
    for (uint32_t i = 0; i < families; ++i) {
        if (family_props[i].queueFlags & VK_QUEUE_COMPUTE_BIT) {
            gpu.family = i;
            break;
        }
    }
    if (gpu.family == UINT32_MAX) {
        Die("no compute queue on " + gpu.name);
    }
    const float priority = 1.0f;
    const VkDeviceQueueCreateInfo queue_info{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, nullptr, 0, gpu.family, 1,
                                             &priority};
    const VkDeviceCreateInfo device_info{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, nullptr, 0, 1, &queue_info, 0, nullptr,
                                         0, nullptr, nullptr};
    Check(vkCreateDevice(gpu.physical, &device_info, nullptr, &gpu.device), "vkCreateDevice");
    vkGetDeviceQueue(gpu.device, gpu.family, 0, &gpu.queue);

    const std::vector<uint8_t> code = ReadFile(spirv_path);
    const VkShaderModuleCreateInfo module_info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, code.size(),
                                               reinterpret_cast<const uint32_t*>(code.data())};
    VkShaderModule module;
    Check(vkCreateShaderModule(gpu.device, &module_info, nullptr, &module), "vkCreateShaderModule");
    std::array<VkDescriptorSetLayoutBinding, 3> bindings{};
    for (uint32_t i = 0; i < 3; ++i) {
        bindings[i] = {i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    }
    const VkDescriptorSetLayoutCreateInfo set_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, 3,
                                                   bindings.data()};
    Check(vkCreateDescriptorSetLayout(gpu.device, &set_info, nullptr, &gpu.set_layout), "set layout");
    const VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(ps5texture::PushConstants)};
    const VkPipelineLayoutCreateInfo layout_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1,
                                                 &gpu.set_layout, 1, &range};
    Check(vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &gpu.layout), "pipeline layout");
    const VkComputePipelineCreateInfo pipeline_info{
        VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, nullptr, 0,
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_COMPUTE_BIT, module, "main",
         nullptr},
        gpu.layout, VK_NULL_HANDLE, 0};
    Check(vkCreateComputePipelines(gpu.device, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &gpu.pipeline),
          "compute pipeline");
    vkDestroyShaderModule(gpu.device, module, nullptr);
    const VkCommandPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr,
                                            VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, gpu.family};
    Check(vkCreateCommandPool(gpu.device, &pool_info, nullptr, &gpu.pool), "command pool");
    const VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 3};
    const VkDescriptorPoolCreateInfo descriptor_info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr,
                                                     VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT, 1, 1, &size};
    Check(vkCreateDescriptorPool(gpu.device, &descriptor_info, nullptr, &gpu.descriptors), "descriptor pool");
    return gpu;
}

struct Result {
    std::vector<uint8_t> output;
    uint32_t status = 0;
};

// Runs the shader once per level over `input`, the levels' output in one buffer.
Result Run(Gpu& gpu, const std::vector<uint8_t>& input, const std::vector<Level>& levels) {
    uint64_t out_size = 0;
    for (const Level& level : levels) {
        out_size = std::max(out_size, level.out_offset + level.OutBytes());
    }
    Buffer in = MakeBuffer(gpu, input.size());
    Buffer out = MakeBuffer(gpu, out_size);
    Buffer status = MakeBuffer(gpu, 64);
    std::memcpy(in.data, input.data(), input.size());

    VkDescriptorSet set;
    const VkDescriptorSetAllocateInfo set_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, gpu.descriptors,
                                               1, &gpu.set_layout};
    Check(vkAllocateDescriptorSets(gpu.device, &set_info, &set), "descriptor set");
    const std::array<VkDescriptorBufferInfo, 3> infos{{{in.buffer, 0, VK_WHOLE_SIZE},
                                                       {out.buffer, 0, VK_WHOLE_SIZE},
                                                       {status.buffer, 0, VK_WHOLE_SIZE}}};
    std::array<VkWriteDescriptorSet, 3> writes{};
    for (uint32_t i = 0; i < 3; ++i) {
        writes[i] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set, i, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                     nullptr, &infos[i], nullptr};
    }
    vkUpdateDescriptorSets(gpu.device, 3, writes.data(), 0, nullptr);

    VkCommandBuffer cmd;
    const VkCommandBufferAllocateInfo cmd_info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, gpu.pool,
                                               VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
    Check(vkAllocateCommandBuffers(gpu.device, &cmd_info, &cmd), "command buffer");
    const VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, nullptr,
                                         VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, nullptr};
    vkBeginCommandBuffer(cmd, &begin);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, gpu.pipeline);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, gpu.layout, 0, 1, &set, 0, nullptr);
    for (const Level& level : levels) {
        const ps5texture::PushConstants pc = ps5texture::MakePushConstants(level);
        const ps5texture::Groups groups = ps5texture::DispatchGroups(level);
        vkCmdPushConstants(cmd, gpu.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(pc), &pc);
        vkCmdDispatch(cmd, groups.x, groups.y, groups.z);
    }
    const VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER, nullptr, VK_ACCESS_SHADER_WRITE_BIT,
                                  VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &barrier, 0,
                         nullptr, 0, nullptr);
    vkEndCommandBuffer(cmd);
    VkFence fence;
    const VkFenceCreateInfo fence_info{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, nullptr, 0};
    Check(vkCreateFence(gpu.device, &fence_info, nullptr, &fence), "fence");
    const VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr, 0, nullptr, nullptr, 1, &cmd, 0, nullptr};
    Check(vkQueueSubmit(gpu.queue, 1, &submit, fence), "vkQueueSubmit");
    Check(vkWaitForFences(gpu.device, 1, &fence, VK_TRUE, UINT64_MAX), "vkWaitForFences");

    Result result;
    result.output.assign(static_cast<uint8_t*>(out.data), static_cast<uint8_t*>(out.data) + out_size);
    std::memcpy(&result.status, status.data, 4);
    vkDestroyFence(gpu.device, fence, nullptr);
    vkFreeCommandBuffers(gpu.device, gpu.pool, 1, &cmd);
    vkFreeDescriptorSets(gpu.device, gpu.descriptors, 1, &set);
    FreeBuffer(gpu, in);
    FreeBuffer(gpu, out);
    FreeBuffer(gpu, status);
    return result;
}

// ---------------------------------------------------------------------------------------------
// Images

struct Image {
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> rgba;  // 4 bytes a texel
};

Image LoadPng(const std::string& path) {
    int w, h, n;
    uint8_t* data = stbi_load(path.c_str(), &w, &h, &n, 4);
    if (!data) {
        Die("cannot load " + path);
    }
    Image image{static_cast<uint32_t>(w), static_cast<uint32_t>(h), std::vector<uint8_t>(data, data + w * h * 4)};
    stbi_image_free(data);
    return image;
}

void SavePng(const std::string& path, const Image& image) {
    if (!stbi_write_png(path.c_str(), static_cast<int>(image.width), static_cast<int>(image.height), 4,
                        image.rgba.data(), static_cast<int>(image.width * 4))) {
        Die("cannot write " + path);
    }
}

Image Crop(const Image& image, uint32_t x0, uint32_t y0, uint32_t w, uint32_t h) {
    Image out{w, h, std::vector<uint8_t>(size_t{w} * h * 4)};
    for (uint32_t y = 0; y < h; ++y) {
        std::memcpy(&out.rgba[size_t{y} * w * 4], &image.rgba[(size_t{y0 + y} * image.width + x0) * 4], size_t{w} * 4);
    }
    return out;
}

// The synthetic ones: what game textures have that photos lack (flat areas, hard edges, cut-outs,
// one channel, soft alpha), each at a size no footprint divides.
std::map<std::string, Image> SyntheticImages() {
    std::map<std::string, Image> images;
    std::mt19937 rng(1234);
    std::uniform_int_distribution<int> noise(-12, 12);
    const auto make = [](uint32_t w, uint32_t h) { return Image{w, h, std::vector<uint8_t>(size_t{w} * h * 4)}; };
    const auto clamp8 = [](int v) { return static_cast<uint8_t>(std::clamp(v, 0, 255)); };
    {
        Image im = make(130, 98);
        for (uint32_t y = 0; y < im.height; ++y) {
            for (uint32_t x = 0; x < im.width; ++x) {
                uint8_t* p = &im.rgba[(size_t{y} * im.width + x) * 4];
                p[0] = clamp8(int(x * 255 / im.width) + noise(rng));
                p[1] = clamp8(int(y * 255 / im.height) + noise(rng));
                p[2] = clamp8(int(128 + 100 * std::sin(x * 0.11) * std::cos(y * 0.07)) + noise(rng));
                p[3] = 255;
            }
        }
        images["gradient"] = im;
    }
    {
        Image im = make(97, 83);
        for (uint32_t y = 0; y < im.height; ++y) {
            for (uint32_t x = 0; x < im.width; ++x) {
                uint8_t* p = &im.rgba[(size_t{y} * im.width + x) * 4];
                const bool stripe = ((x / 3) + (y / 5)) % 2 == 0;
                const bool flat = x > 60 && y > 40;
                p[0] = flat ? 200 : (stripe ? 230 : 20);
                p[1] = flat ? 120 : static_cast<uint8_t>((x * 7) ^ (y * 3));
                p[2] = flat ? 40 : (stripe ? 10 : 250);
                p[3] = 255;
            }
        }
        images["detail"] = im;
    }
    {
        Image im = make(110, 90);
        for (uint32_t y = 0; y < im.height; ++y) {
            for (uint32_t x = 0; x < im.width; ++x) {
                uint8_t* p = &im.rgba[(size_t{y} * im.width + x) * 4];
                const double dx = x - 55.0, dy = y - 45.0;
                p[0] = clamp8(200 + noise(rng));
                p[1] = clamp8(int(80 + x) + noise(rng));
                p[2] = clamp8(int(30 + y * 2));
                p[3] = clamp8(int(255 - std::sqrt(dx * dx + dy * dy) * 4.5));
            }
        }
        images["soft-alpha"] = im;
    }
    {
        Image im = make(101, 77);
        for (uint32_t y = 0; y < im.height; ++y) {
            for (uint32_t x = 0; x < im.width; ++x) {
                uint8_t* p = &im.rgba[(size_t{y} * im.width + x) * 4];
                const bool leaf = ((x * x / 40 + y * 3) % 23) < 13 && ((x + 2 * y) % 17) < 11;
                p[0] = clamp8(40 + int(x) + noise(rng));
                p[1] = clamp8(150 + noise(rng) * 3);
                p[2] = clamp8(30 + int(y));
                p[3] = leaf ? 255 : 0;
            }
        }
        images["cutout"] = im;
    }
    {
        Image im = make(66, 70);
        for (uint32_t y = 0; y < im.height; ++y) {
            for (uint32_t x = 0; x < im.width; ++x) {
                uint8_t* p = &im.rgba[(size_t{y} * im.width + x) * 4];
                const uint8_t l = clamp8(int(x * 3 + y) + noise(rng));
                p[0] = p[1] = p[2] = l;
                p[3] = clamp8(int(255 - y * 3));
            }
        }
        images["grey-alpha"] = im;
    }
    {
        Image im = make(64, 64);
        for (uint32_t y = 0; y < im.height; ++y) {
            for (uint32_t x = 0; x < im.width; ++x) {
                uint8_t* p = &im.rgba[(size_t{y} * im.width + x) * 4];
                const int region = int(x / 24) + int(y / 24) * 3;
                p[0] = static_cast<uint8_t>(region * 37);
                p[1] = static_cast<uint8_t>(255 - region * 23);
                p[2] = static_cast<uint8_t>(region * 91);
                p[3] = 255;
            }
        }
        images["flat"] = im;
    }
    {
        Image im = make(3, 5);
        for (size_t i = 0; i < im.rgba.size(); ++i) {
            im.rgba[i] = static_cast<uint8_t>(rng());
        }
        images["tiny"] = im;
    }
    return images;
}

// ---------------------------------------------------------------------------------------------
// ASTC files

struct Astc {
    uint32_t block_w = 0, block_h = 0, width = 0, height = 0;
    std::vector<uint8_t> blocks;  // linear, 16 bytes each
};

Astc ReadAstc(const std::string& path) {
    const std::vector<uint8_t> file = ReadFile(path);
    if (file.size() < 16 || file[0] != 0x13 || file[1] != 0xAB || file[2] != 0xA1 || file[3] != 0x5C) {
        Die(path + " is not an .astc file");
    }
    Astc astc;
    astc.block_w = file[4];
    astc.block_h = file[5];
    astc.width = file[7] | (file[8] << 8) | (file[9] << 16);
    astc.height = file[10] | (file[11] << 8) | (file[12] << 16);
    astc.blocks.assign(file.begin() + 16, file.end());
    return astc;
}

void WriteAstc(const std::string& path, const Astc& astc) {
    std::vector<uint8_t> file = {0x13, 0xAB, 0xA1, 0x5C, static_cast<uint8_t>(astc.block_w),
                                 static_cast<uint8_t>(astc.block_h), 1};
    for (uint32_t v : {astc.width, astc.height, 1u}) {
        file.push_back(v & 0xFF);
        file.push_back((v >> 8) & 0xFF);
        file.push_back((v >> 16) & 0xFF);
    }
    file.insert(file.end(), astc.blocks.begin(), astc.blocks.end());
    WriteFile(path, file);
}

std::string Astcenc() {
    const char* program = std::getenv("ASTCENC");
    return program ? program : "astcenc";
}

void RunAstcenc(const std::string& args) {
    const std::string command = Astcenc() + " " + args + " -silent > /dev/null";
    if (std::system(command.c_str()) != 0) {
        Die("astcenc failed: " + command);
    }
}

// ---------------------------------------------------------------------------------------------
// Reading the shader's output

// The RGBA8 mode's texels (64 bytes for each 4x4 block) as an image.
Image Untile(const std::vector<uint8_t>& out, uint64_t offset, uint32_t width, uint32_t height) {
    Image image{width, height, std::vector<uint8_t>(size_t{width} * height * 4)};
    const uint32_t bw = (width + 3) / 4;
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const size_t block = size_t{y / 4} * bw + x / 4;
            std::memcpy(&image.rgba[(size_t{y} * width + x) * 4], &out[offset + block * 64 + ((y % 4) * 4 + x % 4) * 4],
                        4);
        }
    }
    return image;
}

void Rgb565(uint32_t v, int c[3]) {
    const int r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
    c[0] = (r << 3) | (r >> 2);
    c[1] = (g << 2) | (g >> 4);
    c[2] = (b << 3) | (b >> 2);
}

// One BC1 block's texels (BC3's colour half always four-colour).
void DecodeBc1(const uint8_t* block, uint8_t out[16][4], bool always_four) {
    const uint32_t c0 = block[0] | (block[1] << 8), c1 = block[2] | (block[3] << 8);
    int p[4][4];
    Rgb565(c0, p[0]);
    Rgb565(c1, p[1]);
    p[0][3] = p[1][3] = p[2][3] = 255;
    p[3][3] = 255;
    for (int k = 0; k < 3; ++k) {
        if (c0 > c1 || always_four) {
            p[2][k] = (2 * p[0][k] + p[1][k] + 1) / 3;
            p[3][k] = (p[0][k] + 2 * p[1][k] + 1) / 3;
        } else {
            p[2][k] = (p[0][k] + p[1][k] + 1) / 2;
            p[3][k] = 0;
        }
    }
    if (!(c0 > c1 || always_four)) {
        p[3][3] = 0;
    }
    const uint32_t bits = block[4] | (block[5] << 8) | (block[6] << 16) | (uint32_t{block[7]} << 24);
    for (int i = 0; i < 16; ++i) {
        const int index = (bits >> (2 * i)) & 3;
        for (int k = 0; k < 4; ++k) {
            out[i][k] = static_cast<uint8_t>(p[index][k]);
        }
    }
}

// One BC4 block's values.
void DecodeBc4(const uint8_t* block, uint8_t out[16]) {
    const int a0 = block[0], a1 = block[1];
    int v[8] = {a0, a1};
    for (int i = 2; i < 8; ++i) {
        if (a0 > a1) {
            v[i] = ((8 - i) * a0 + (i - 1) * a1 + 3) / 7;
        } else if (i < 6) {
            v[i] = ((6 - i) * a0 + (i - 1) * a1 + 2) / 5;
        } else {
            v[i] = i == 6 ? 0 : 255;
        }
    }
    uint64_t bits = 0;
    for (int i = 0; i < 6; ++i) {
        bits |= uint64_t{block[2 + i]} << (8 * i);
    }
    for (int i = 0; i < 16; ++i) {
        out[i] = static_cast<uint8_t>(v[(bits >> (3 * i)) & 7]);
    }
}

// A BC texture back to RGBA8 (BC4: red only; BC5: red and green; the rest 0, alpha 255).
Image DecodeBc(const std::vector<uint8_t>& data, uint64_t offset, BcFormat format, uint32_t width, uint32_t height) {
    Image image{width, height, std::vector<uint8_t>(size_t{width} * height * 4)};
    const uint32_t bw = (width + 3) / 4, bh = (height + 3) / 4;
    const uint32_t bytes = ps5texture::BlockBytes(format);
    for (uint32_t by = 0; by < bh; ++by) {
        for (uint32_t bx = 0; bx < bw; ++bx) {
            const uint8_t* block = &data[offset + (size_t{by} * bw + bx) * bytes];
            uint8_t texels[16][4] = {};
            uint8_t channel[16];
            switch (format) {
            case BcFormat::Bc1:
            case BcFormat::Bc1Alpha:
                DecodeBc1(block, texels, false);
                break;
            case BcFormat::Bc3:
                DecodeBc1(block + 8, texels, true);
                DecodeBc4(block, channel);
                for (int i = 0; i < 16; ++i) {
                    texels[i][3] = channel[i];
                }
                break;
            case BcFormat::Bc4:
            case BcFormat::Bc5:
                DecodeBc4(block, channel);
                for (int i = 0; i < 16; ++i) {
                    texels[i][0] = channel[i];
                    texels[i][3] = 255;
                }
                if (format == BcFormat::Bc5) {
                    DecodeBc4(block + 8, channel);
                    for (int i = 0; i < 16; ++i) {
                        texels[i][1] = channel[i];
                    }
                }
                break;
            default:
                Die("not a BC format");
            }
            for (int i = 0; i < 16; ++i) {
                const uint32_t x = bx * 4 + i % 4, y = by * 4 + i / 4;
                if (x < width && y < height) {
                    std::memcpy(&image.rgba[(size_t{y} * width + x) * 4], texels[i], 4);
                }
            }
        }
    }
    return image;
}

// PSNR over the channels in `mask` (bit 0 red ... bit 3 alpha).
double Psnr(const Image& a, const Image& b, uint32_t mask) {
    double sum = 0;
    size_t n = 0;
    for (size_t i = 0; i < a.rgba.size(); ++i) {
        if ((mask >> (i % 4)) & 1) {
            const double d = double(a.rgba[i]) - double(b.rgba[i]);
            sum += d * d;
            ++n;
        }
    }
    if (n == 0 || sum == 0) {
        return 99.0;
    }
    return 10.0 * std::log10(255.0 * 255.0 * double(n) / sum);
}

// stb_dxt's BC1 (Eden's CPU path: alpha under 128 black, any such texel the three-colour mode is
// not available in this stb, so it stays opaque) or BC3, normal or high quality.
std::vector<uint8_t> StbEncode(const Image& image, bool bc3, int mode) {
    const uint32_t bw = (image.width + 3) / 4, bh = (image.height + 3) / 4;
    const uint32_t bytes = bc3 ? 16 : 8;
    std::vector<uint8_t> out(size_t{bw} * bh * bytes);
    for (uint32_t by = 0; by < bh; ++by) {
        for (uint32_t bx = 0; bx < bw; ++bx) {
            uint8_t block[64];
            for (int i = 0; i < 16; ++i) {
                const uint32_t x = std::min(bx * 4 + i % 4, image.width - 1);
                const uint32_t y = std::min(by * 4 + i / 4, image.height - 1);
                std::memcpy(&block[i * 4], &image.rgba[(size_t{y} * image.width + x) * 4], 4);
            }
            stb_compress_dxt_block(&out[(size_t{by} * bw + bx) * bytes], block, bc3 ? 1 : 0, mode);
        }
    }
    return out;
}

// The texels where two images differ, for a failure's message.
size_t CountDifferences(const Image& a, const Image& b, std::string& first) {
    size_t count = 0;
    for (size_t i = 0; i < a.rgba.size() / 4; ++i) {
        if (std::memcmp(&a.rgba[i * 4], &b.rgba[i * 4], 4) != 0) {
            if (count == 0) {
                char text[160];
                std::snprintf(text, sizeof(text), "texel (%zu, %zu): %d %d %d %d, astcenc %d %d %d %d", i % a.width,
                              i / a.width, a.rgba[i * 4], a.rgba[i * 4 + 1], a.rgba[i * 4 + 2], a.rgba[i * 4 + 3],
                              b.rgba[i * 4], b.rgba[i * 4 + 1], b.rgba[i * 4 + 2], b.rgba[i * 4 + 3]);
                first = text;
            }
            ++count;
        }
    }
    return count;
}

// The linear blocks in Tegra's block-linear layout (as BlockAddress in the shader reads it, the
// layout written out here from the GOB's definition).
std::vector<uint8_t> ToBlockLinear(const Astc& astc, uint32_t gob_height_log2, bool switch2, uint32_t& row_size,
                                   uint32_t& layer_bytes) {
    const uint32_t bx_count = (astc.width + astc.block_w - 1) / astc.block_w;
    const uint32_t by_count = (astc.height + astc.block_h - 1) / astc.block_h;
    row_size = ps5texture::BlockLinear::RowSize(bx_count, gob_height_log2);
    const uint32_t gob_rows = (by_count + 7) / 8;
    const uint32_t block_rows = (gob_rows + (1u << gob_height_log2) - 1) >> gob_height_log2;
    layer_bytes = row_size * block_rows;
    std::vector<uint8_t> out(layer_bytes);
    for (uint32_t by = 0; by < by_count; ++by) {
        for (uint32_t bx = 0; bx < bx_count; ++bx) {
            const uint32_t x = bx * 16;
            // Within a GOB of 64x8 bytes: 512 bytes as two 256-byte halves across x (bit 5 of x),
            // each four 64-byte row pairs (rows 2..1), each two 32-byte columns (x bit 4), each two
            // 16-byte rows (row bit 0), each 16 bytes across.
            uint32_t in_gob = ((x / 32) % 2) * 256 + ((by % 8) / 2) * 64 + ((x / 16) % 2) * 32 + (by % 2) * 16 + x % 16;
            if (switch2) {
                const uint32_t b5 = (in_gob >> 5) & 1, b6 = (in_gob >> 6) & 1;
                in_gob = (in_gob & ~0x60u) | (b5 << 6) | (b6 << 5);
            }
            const uint32_t gob_x = x / 64, gob_y = by / 8;
            const uint32_t offset = (gob_y >> gob_height_log2) * row_size +
                                    gob_x * (512u << gob_height_log2) + (gob_y & ((1u << gob_height_log2) - 1)) * 512 +
                                    in_gob;
            std::memcpy(&out[offset], &astc.blocks[(size_t{by} * bx_count + bx) * 16], 16);
        }
    }
    return out;
}

Level BaseLevel(const Astc& astc, BcFormat format, bool srgb) {
    Level level;
    level.width = astc.width;
    level.height = astc.height;
    level.block_w = astc.block_w;
    level.block_h = astc.block_h;
    level.srgb = srgb;
    level.format = format;
    return level;
}

const std::array<std::array<uint32_t, 2>, 14> kFootprints{{{4, 4}, {5, 4}, {5, 5}, {6, 5}, {6, 6}, {8, 5}, {8, 6},
                                                          {8, 8}, {10, 5}, {10, 6}, {10, 8}, {10, 10}, {12, 10},
                                                          {12, 12}}};

std::string Footprint(uint32_t w, uint32_t h) {
    return std::to_string(w) + "x" + std::to_string(h);
}

// 1. The decoded texels against astcenc's.
bool CheckDecode(Gpu& gpu, const std::string& name, const Astc& astc, const Image& reference, bool srgb) {
    const Result result = Run(gpu, astc.blocks, {BaseLevel(astc, BcFormat::Rgba8, srgb)});
    const Image ours = Untile(result.output, 0, astc.width, astc.height);
    std::string first;
    const size_t differ = CountDifferences(ours, reference, first);
    if (differ != 0) {
        Fail(name + ": " + std::to_string(differ) + " texels differ from astcenc's, first " + first);
        return false;
    }
    // The status word says what the texels are.
    bool alpha = false, gradual = false;
    for (size_t i = 3; i < reference.rgba.size(); i += 4) {
        alpha = alpha || reference.rgba[i] != 255;
        gradual = gradual || (reference.rgba[i] != 255 && reference.rgba[i] != 0);
    }
    const bool status_alpha = (result.status & ps5texture::kStatusAlpha) != 0;
    const bool status_gradual = (result.status & ps5texture::kStatusGradualAlpha) != 0;
    if (status_alpha != alpha || status_gradual != gradual) {
        Fail(name + ": status " + std::to_string(result.status) + " does not match the texels' alpha");
    }
    return true;
}

// 2. Block-linear input, layers and offsets: the same texels as the linear input.
void CheckAddressing(Gpu& gpu, const std::string& name, const Astc& astc, const Image& reference, bool srgb) {
    for (const auto& [gob_log2, switch2] : std::array<std::pair<uint32_t, bool>, 3>{{{0, false}, {2, false}, {4, true}}}) {
        uint32_t row_size, layer_bytes;
        const std::vector<uint8_t> tiled = ToBlockLinear(astc, gob_log2, switch2, row_size, layer_bytes);
        // Two layers, after 512 bytes of something else, into an output that starts at 64 bytes.
        std::vector<uint8_t> input(512, 0xEE);
        input.insert(input.end(), tiled.begin(), tiled.end());
        input.insert(input.end(), tiled.begin(), tiled.end());
        Level level = BaseLevel(astc, BcFormat::Rgba8, srgb);
        level.block_linear = true;
        level.tiling = {gob_log2, row_size, switch2};
        level.layers = 2;
        level.in_offset = 512;
        level.in_layer_stride = layer_bytes;
        level.out_offset = 64;
        const Result result = Run(gpu, input, {level});
        for (uint32_t layer = 0; layer < 2; ++layer) {
            const Image ours = Untile(result.output, 64 + layer * level.OutLayerBytes(), astc.width, astc.height);
            std::string first;
            const size_t differ = CountDifferences(ours, reference, first);
            if (differ != 0) {
                Fail(name + " block-linear (GOB blocks 2^" + std::to_string(gob_log2) + (switch2 ? ", Switch 2" : "") +
                     ", layer " + std::to_string(layer) + "): " + std::to_string(differ) + " texels differ, first " + first);
            }
        }
    }
}

struct Quality {
    double ours = 0, stb = 0, stb_high = 0;
};

std::map<std::string, std::vector<Quality>> quality_by_format;

// 3. The BC output's quality against stb_dxt's, from the same decoded texels.
void CheckQuality(Gpu& gpu, const std::string& name, const Astc& astc, const Image& reference, bool srgb) {
    bool alpha = false, gradual = false;
    for (size_t i = 3; i < reference.rgba.size(); i += 4) {
        alpha = alpha || reference.rgba[i] != 255;
        gradual = gradual || (reference.rgba[i] != 255 && reference.rgba[i] != 0);
    }
    std::vector<BcFormat> formats = {BcFormat::Bc3, BcFormat::Bc4, BcFormat::Bc5};
    if (!alpha) {
        formats.push_back(BcFormat::Bc1);
    } else if (!gradual) {
        formats.push_back(BcFormat::Bc1Alpha);
    }
    for (BcFormat format : formats) {
        const Result result = Run(gpu, astc.blocks, {BaseLevel(astc, format, srgb)});
        const Image ours = DecodeBc(result.output, 0, format, astc.width, astc.height);
        char line[200];
        switch (format) {
        case BcFormat::Bc1:
        case BcFormat::Bc3: {
            const bool bc3 = format == BcFormat::Bc3;
            const Image stb = DecodeBc(StbEncode(reference, bc3, STB_DXT_NORMAL), 0, format, astc.width, astc.height);
            const Image stb_high = DecodeBc(StbEncode(reference, bc3, STB_DXT_HIGHQUAL), 0, format, astc.width, astc.height);
            const Quality colour{Psnr(ours, reference, 7), Psnr(stb, reference, 7), Psnr(stb_high, reference, 7)};
            quality_by_format[bc3 ? "BC3 colour" : "BC1"].push_back(colour);
            std::snprintf(line, sizeof(line), "%-28s %-4s colour %6.2f dB, stb_dxt %6.2f (high quality %6.2f)",
                          name.c_str(), bc3 ? "BC3" : "BC1", colour.ours, colour.stb, colour.stb_high);
            std::puts(line);
            // Within a tenth of a decibel of stb_dxt's normal mode, which Eden's CPU path uses.
            if (colour.ours < colour.stb - 0.1) {
                Fail(name + ": " + line);
            }
            if (bc3) {
                const Quality a{Psnr(ours, reference, 8), Psnr(stb, reference, 8), Psnr(stb_high, reference, 8)};
                quality_by_format["BC3 alpha"].push_back(a);
                if (a.ours < a.stb - 0.1) {
                    Fail(name + ": BC3 alpha " + std::to_string(a.ours) + " dB, stb_dxt " + std::to_string(a.stb));
                }
            }
            break;
        }
        case BcFormat::Bc1Alpha: {
            // Alpha is kept exactly (0 or 255, as astcenc decoded it), and colour where opaque.
            size_t wrong = 0;
            for (size_t i = 3; i < ours.rgba.size(); i += 4) {
                wrong += (ours.rgba[i] >= 128) != (reference.rgba[i] >= 128);
            }
            if (wrong != 0) {
                Fail(name + ": BC1 with one-bit alpha has " + std::to_string(wrong) + " texels' alpha wrong");
            }
            Image opaque_ours = ours, opaque_reference = reference;
            for (size_t i = 0; i < ours.rgba.size(); i += 4) {
                if (reference.rgba[i + 3] < 128) {
                    std::memset(&opaque_ours.rgba[i], 0, 4);
                    std::memset(&opaque_reference.rgba[i], 0, 4);
                }
            }
            const double psnr = Psnr(opaque_ours, opaque_reference, 7);
            quality_by_format["BC1 one-bit alpha (opaque texels)"].push_back({psnr, 0, 0});
            std::snprintf(line, sizeof(line), "%-28s BC1A colour %6.2f dB where opaque, alpha exact", name.c_str(), psnr);
            std::puts(line);
            break;
        }
        default: {
            // BC4 and BC5: one and two channels, against stb_dxt's BC4 and BC5.
            const bool two = format == BcFormat::Bc5;
            const uint32_t bw = (astc.width + 3) / 4, bh = (astc.height + 3) / 4;
            std::vector<uint8_t> stb(size_t{bw} * bh * (two ? 16 : 8));
            for (uint32_t by = 0; by < bh; ++by) {
                for (uint32_t bx = 0; bx < bw; ++bx) {
                    uint8_t r[16], rg[32];
                    for (int i = 0; i < 16; ++i) {
                        const uint32_t x = std::min(bx * 4 + i % 4, astc.width - 1);
                        const uint32_t y = std::min(by * 4 + i / 4, astc.height - 1);
                        const uint8_t* p = &reference.rgba[(size_t{y} * astc.width + x) * 4];
                        r[i] = p[0];
                        rg[i * 2] = p[0];
                        rg[i * 2 + 1] = p[1];
                    }
                    uint8_t* dest = &stb[(size_t{by} * bw + bx) * (two ? 16 : 8)];
                    if (two) {
                        stb_compress_bc5_block(dest, rg);
                    } else {
                        stb_compress_bc4_block(dest, r);
                    }
                }
            }
            const Image theirs = DecodeBc(stb, 0, format, astc.width, astc.height);
            const uint32_t mask = two ? 3 : 1;
            const Quality q{Psnr(ours, reference, mask), Psnr(theirs, reference, mask), 0};
            quality_by_format[two ? "BC5" : "BC4"].push_back(q);
            if (q.ours < q.stb - 0.1) {
                Fail(name + (two ? ": BC5 " : ": BC4 ") + std::to_string(q.ours) + " dB, stb_dxt " +
                     std::to_string(q.stb));
            }
            break;
        }
        }
    }
}

// Blocks that are random, or astcenc's with bits flipped: every block mode, endpoint mode,
// quantization and partition the bits allow, the reserved and malformed ones too.
Astc MutatedBlocks(const Astc& from, uint32_t seed, bool random) {
    Astc astc = from;
    std::mt19937 rng(seed);
    for (size_t i = 0; i < astc.blocks.size(); i += 16) {
        if (random) {
            for (size_t k = 0; k < 16; ++k) {
                astc.blocks[i + k] = static_cast<uint8_t>(rng());
            }
        } else {
            const int flips = 1 + int(rng() % 3);
            for (int f = 0; f < flips; ++f) {
                const uint32_t bit = rng() % 128;
                astc.blocks[i + bit / 8] ^= static_cast<uint8_t>(1u << (bit % 8));
            }
        }
    }
    return astc;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 4) {
        std::fprintf(stderr, "usage: test-texture-layer SHADER.spv WORK_DIR REPO_ROOT\n");
        return 2;
    }
    const std::string work = argv[2];
    const std::string root = argv[3];
    Gpu gpu = MakeGpu(argv[1]);
    std::printf("Vulkan device: %s\n", gpu.name.c_str());

    std::map<std::string, Image> images = SyntheticImages();
    // The repository's own pictures: painted art and console renders with soft edges.
    images["aurora"] = Crop(LoadPng(root + "/port/azahar/borders/aurora.png"), 352, 180, 256, 160);
    images["waves"] = Crop(LoadPng(root + "/port/azahar/borders/waves.png"), 100, 300, 200, 150);
    images["console-switch"] = LoadPng(root + "/port/ui/consoles/switch.png");
    images["banner"] = Crop(LoadPng(root + "/docs/banner.png"), 900, 200, 240, 200);

    size_t cases = 0;
    for (const auto& [name, image] : images) {
        const std::string png = work + "/" + name + ".png";
        SavePng(png, image);
        for (const auto& [bw, bh] : kFootprints) {
            // sRGB for a few, to check its endpoint widening.
            for (const bool srgb : {false, true}) {
                if (srgb && name != "gradient" && name != "soft-alpha" && name != "aurora") {
                    continue;
                }
                const std::string id = name + " " + Footprint(bw, bh) + (srgb ? " sRGB" : "");
                const std::string base = work + "/" + name + "-" + Footprint(bw, bh) + (srgb ? "-srgb" : "");
                RunAstcenc(std::string(srgb ? "-cs " : "-cl ") + png + " " + base + ".astc " + Footprint(bw, bh) +
                           " -medium");
                RunAstcenc(std::string(srgb ? "-ds " : "-dl ") + base + ".astc " + base + "-ref.png");
                const Astc astc = ReadAstc(base + ".astc");
                const Image reference = LoadPng(base + "-ref.png");
                ++cases;
                if (!CheckDecode(gpu, id, astc, reference, srgb)) {
                    continue;
                }
                if (name == "gradient" || name == "tiny") {
                    CheckAddressing(gpu, id, astc, reference, srgb);
                }
                if (!srgb) {
                    CheckQuality(gpu, id, astc, reference, srgb);
                }
                if (name == "gradient" || name == "soft-alpha" || name == "detail") {
                    for (const bool random : {false, true}) {
                        const Astc mutated = MutatedBlocks(astc, bw * 100 + bh, random);
                        const std::string mutated_base = base + (random ? "-random" : "-flipped");
                        WriteAstc(mutated_base + ".astc", mutated);
                        RunAstcenc(std::string(srgb ? "-ds " : "-dl ") + mutated_base + ".astc " + mutated_base +
                                   "-ref.png");
                        ++cases;
                        CheckDecode(gpu, id + (random ? " random blocks" : " flipped bits"), mutated,
                                    LoadPng(mutated_base + "-ref.png"), srgb);
                    }
                }
            }
        }
    }

    std::puts("\nAverage PSNR (dB): ours, stb_dxt normal (Eden's CPU path), stb_dxt high quality");
    for (const auto& [format, list] : quality_by_format) {
        Quality sum;
        for (const Quality& q : list) {
            sum.ours += q.ours;
            sum.stb += q.stb;
            sum.stb_high += q.stb_high;
        }
        const double n = double(list.size());
        std::printf("  %-34s %6.2f  %6.2f  %6.2f  (%zu textures)\n", format.c_str(), sum.ours / n, sum.stb / n,
                    sum.stb_high / n, list.size());
    }
    if (failures != 0) {
        std::printf("\n%d check(s) failed over %zu cases\n", failures, cases);
        return 1;
    }
    std::printf("\nASTC to BC: PASS, %zu cases (14 footprints; decoding exact against astcenc)\n", cases);
    return 0;
}
