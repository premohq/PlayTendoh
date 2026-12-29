// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// Playtendeux's texture layer: ASTC textures kept as BC in the PS5's video memory, converted on
// its GPU in one dispatch (port/texture/astc_to_bc.comp). This header is what a renderer needs to
// run the shader: the push constants, how many workgroups, where each level's output goes, and
// which BC format a texture gets. It knows nothing of any emulator: Eden (patches/eden) and the
// Switch 2 side wire it into their own texture caches.
//
// Why: Switch and Switch 2 games keep their textures in ASTC, which the PS5's GPU cannot read. Kept
// decoded, a texture takes four bytes a texel; kept as BC1 it takes half a byte and BC3 one, and the
// GPU's texture units decompress BC for free as they sample. Converting on the CPU held frames of
// open-world games for hundreds of milliseconds as new scenery came in; on the GPU, decoding and
// encoding happen in one workgroup's registers and shared memory, with no decoded copy of the
// texture in between.
//
// Each texture gets the smallest format that holds it: BC1 when it is opaque, BC1 with its one-bit
// alpha when every texel is fully opaque or fully transparent, BC3 when alpha varies. BC4 and BC5
// (one and two channels) are there for masks and normal maps.

#pragma once

#include <algorithm>
#include <cstdint>

namespace ps5texture {

// The shader's output modes (MODE_* in astc_to_bc.comp).
enum class BcFormat : uint32_t {
    Bc1 = 0,       // opaque, 8 bytes a 4x4 block
    Bc1Alpha = 1,  // one-bit alpha (alpha under 128 is transparent), 8 bytes
    Bc3 = 2,       // eight-bit alpha, 16 bytes
    Bc4 = 3,       // red, 8 bytes
    Bc5 = 4,       // red and green, 16 bytes
    Rgba8 = 5,     // the decoded texels, 64 bytes a 4x4 block: for tests
};

// What the shader found in a texture, ORed into its status word.
inline constexpr uint32_t kStatusAlpha = 1;         // some texel's alpha is not 255
inline constexpr uint32_t kStatusGradualAlpha = 2;  // some texel's alpha is neither 0 nor 255
inline constexpr uint32_t kStatusErrorBlocks = 4;   // a block was HDR or malformed (magenta)

inline constexpr uint32_t BlockBytes(BcFormat format) {
    switch (format) {
    case BcFormat::Bc3:
    case BcFormat::Bc5:
        return 16;
    case BcFormat::Rgba8:
        return 64;
    default:
        return 8;
    }
}

// The format for a texture by what is known of its alpha: none (opaque), only fully opaque and
// fully transparent texels (binary), or anything else.
inline constexpr BcFormat ChooseFormat(bool opaque, bool binary_alpha) {
    return opaque ? BcFormat::Bc1 : (binary_alpha ? BcFormat::Bc1Alpha : BcFormat::Bc3);
}

// The format a texture's status word says it could have had: a texture first converted as BC3
// whose alpha turned out to be binary fits BC1 with one-bit alpha, at half the size.
inline constexpr BcFormat FormatFromStatus(uint32_t status) {
    return ChooseFormat((status & kStatusAlpha) == 0, (status & kStatusGradualAlpha) == 0);
}

// The ASTC blocks a workgroup takes across one dimension: as many as fit in 32 texels while the
// tile stays a whole number of 4x4 blocks, so no ASTC block is decoded twice.
inline constexpr uint32_t TileBlocks(uint32_t block_dim) {
    uint32_t span = block_dim;  // the least common multiple of block_dim and 4
    while (span % 4 != 0) {
        span += block_dim;
    }
    return (32 / span) * span / block_dim;
}

// Tegra's block-linear layout, as the guest GPU keeps textures: GOBs of 64 bytes by 8 rows, stacked
// 2^gob_height_log2 high into GOB blocks, which are laid out in rows.
struct BlockLinear {
    uint32_t gob_height_log2 = 0;
    uint32_t row_size = 0;     // bytes from one row of GOB blocks to the next
    bool switch2_gobs = false; // the Switch 2's GOBs, offset bits 5 and 6 swapped

    // A level of blocks_x ASTC blocks (16 bytes each) across: one GOB block row's size.
    static constexpr uint32_t RowSize(uint32_t blocks_x, uint32_t gob_height_log2) {
        const uint32_t gobs_across = (blocks_x * 16 + 63) / 64;
        return gobs_across * (512u << gob_height_log2);
    }
};

// One mip level of an ASTC texture (all its layers) and where its BC blocks go.
struct Level {
    uint32_t width = 0, height = 0, layers = 1;
    uint32_t block_w = 4, block_h = 4;  // the ASTC footprint
    bool srgb = false;
    BcFormat format = BcFormat::Bc3;
    // Input, in bytes from the start of the bound input buffer: multiples of 16. A linear
    // level's layer stride is its block count times 16 unless given.
    uint64_t in_offset = 0;
    uint64_t in_layer_stride = 0;
    bool block_linear = false;
    BlockLinear tiling{};
    // Output, in bytes from the start of the bound output buffer: multiples of 8. The layers'
    // blocks follow one another unless a stride is given.
    uint64_t out_offset = 0;
    uint64_t out_layer_stride = 0;
    uint32_t status_index = 0;

    constexpr uint32_t BlocksX() const { return (width + block_w - 1) / block_w; }
    constexpr uint32_t BlocksY() const { return (height + block_h - 1) / block_h; }
    // The BC blocks of one layer, and their bytes.
    constexpr uint64_t OutBlocks() const { return uint64_t{(width + 3) / 4} * ((height + 3) / 4); }
    constexpr uint64_t OutLayerBytes() const { return OutBlocks() * BlockBytes(format); }
    constexpr uint64_t OutBytes() const {
        const uint64_t stride = out_layer_stride != 0 ? out_layer_stride : OutLayerBytes();
        return stride * (layers - 1) + OutLayerBytes();
    }
    // What the level would take decoded (RGBA8) and as ASTC.
    constexpr uint64_t DecodedBytes() const { return uint64_t{width} * height * layers * 4; }
    constexpr uint64_t AstcBytes() const { return uint64_t{BlocksX()} * BlocksY() * layers * 16; }
};

// The shader's push constants (Params in astc_to_bc.comp), 64 bytes.
struct PushConstants {
    uint32_t width, height, footprint, mode_flags;
    uint32_t in_offset, in_layer_stride, gob_row_size, gob_x_shift;
    uint32_t gob_height_log2, gob_height_mask, out_offset, out_layer_stride;
    uint32_t status_index, reserved0, reserved1, reserved2;
};
static_assert(sizeof(PushConstants) == 64);

inline PushConstants MakePushConstants(const Level& level) {
    const uint32_t tile_bx = TileBlocks(level.block_w);
    const uint32_t tile_by = TileBlocks(level.block_h);
    uint32_t flags = level.srgb ? 1u : 0u;
    if (level.block_linear) {
        flags |= 2u;
        if (level.tiling.switch2_gobs) {
            flags |= 4u;
        }
    }
    const uint64_t in_stride =
        level.in_layer_stride != 0 ? level.in_layer_stride : uint64_t{level.BlocksX()} * level.BlocksY() * 16;
    const uint64_t out_stride = level.out_layer_stride != 0 ? level.out_layer_stride : level.OutLayerBytes();
    PushConstants pc{};
    pc.width = level.width;
    pc.height = level.height;
    pc.footprint = level.block_w | (level.block_h << 8) | (tile_bx << 16) | (tile_by << 24);
    pc.mode_flags = static_cast<uint32_t>(level.format) | (flags << 8);
    pc.in_offset = static_cast<uint32_t>(level.in_offset / 16);
    pc.in_layer_stride = static_cast<uint32_t>(in_stride / 16);
    pc.gob_row_size = level.tiling.row_size;
    pc.gob_x_shift = 9 + level.tiling.gob_height_log2;
    pc.gob_height_log2 = level.tiling.gob_height_log2;
    pc.gob_height_mask = (1u << level.tiling.gob_height_log2) - 1;
    pc.out_offset = static_cast<uint32_t>(level.out_offset / 8);
    pc.out_layer_stride = static_cast<uint32_t>(out_stride / 8);
    pc.status_index = level.status_index;
    return pc;
}

// The workgroups of a level's dispatch: tiles across, tiles down, layers.
struct Groups {
    uint32_t x, y, z;
};

inline Groups DispatchGroups(const Level& level) {
    const uint32_t tile_w = TileBlocks(level.block_w) * level.block_w;
    const uint32_t tile_h = TileBlocks(level.block_h) * level.block_h;
    return Groups{(level.width + tile_w - 1) / tile_w, (level.height + tile_h - 1) / tile_h,
                  level.layers};
}

// The ASTC footprints the Switch's GPU has (2D, LDR or sRGB).
inline constexpr bool IsSupportedFootprint(uint32_t block_w, uint32_t block_h) {
    constexpr uint32_t kFootprints[][2] = {{4, 4},  {5, 4},  {5, 5},  {6, 5},   {6, 6},   {8, 5},   {8, 6},
                                           {8, 8},  {10, 5}, {10, 6}, {10, 8}, {10, 10}, {12, 10}, {12, 12}};
    for (const auto& footprint : kFootprints) {
        if (footprint[0] == block_w && footprint[1] == block_h) {
            return true;
        }
    }
    return false;
}

} // namespace ps5texture
