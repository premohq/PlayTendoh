// SPDX-License-Identifier: GPL-3.0-or-later
// Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
// PS5-ECAM: a DS game's 3D drawn larger than the DS draws it (render3d.h). The rules of what a pixel
// becomes (the depth tests, the blending, the fog, the shadows) are melonDS's software renderer's
// (src/GPU3D_Soft.cpp, GPL-3.0-or-later), which knows the DS's hardware; how the pixels are reached is not.

// the texture cache's hashes, compiled in here: the app links another emulator's xxHash too
#define XXH_INLINE_ALL
#include "render3d.h"
#include "GPU.h"
#include "GPU3D_Texcache.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <functional>
#include <mutex>
#include <system_error>
#include <thread>
#include <vector>

namespace ps5melonds
{
	using melonDS::GPU;
	using melonDS::s32;
	using melonDS::u16;
	using melonDS::u32;
	using melonDS::u64;
	using melonDS::u8;

	namespace
	{
		constexpr int kWidth = 256, kHeight = 192;
		// the rows of the DS a band has: 24 bands, whatever the scale
		constexpr int kBandRows = 8, kBands = kHeight / kBandRows;
		// rows and columns around the picture, holding the clear plane, for the edge marking's neighbours
		constexpr int kBorder = 4;
		constexpr int kMaxWidth = kWidth * kScaleMax;
		// a frame of melonDS's 2D engines for an accelerated renderer: three layers and a word a line
		constexpr int kLayerStride = kWidth * 3 + 1;
		constexpr int kColourBuffers = 6; // the one being drawn, the one shown, four video memory banks' captures

		// a pixel's attributes, as melonDS's software renderer keeps them
		constexpr u32 kEdge = 0xF, kBackFacing = 1 << 4, kFog = 1 << 15, kTranslucent = 1 << 22;

		// The decoded textures' memory: melonDS's texture cache asks for arrays of one size
		struct TextureStore
		{
			u32* GenerateTexture(u32 width, u32 height, u32 layers) { return new u32[(size_t)width * height * layers]; }
			void UploadTexture(u32* texture, u32 width, u32 height, u32 layer, u32* pixels)
			{
				std::memcpy(texture + (size_t)width * height * layer, pixels, (size_t)width * height * 4);
			}
			void DeleteTexture(u32* texture) { delete[] texture; }
		};

		// A polygon as it is drawn: its corners in sixteenths of a drawn pixel
		struct Shape
		{
			int corners = 0;
			int x[10], y[10];
			float z[10], w[10], r[10], g[10], b[10], s[10], t[10];
			int top = 0, bottom = 0; // the rows it covers, bottom not among them
			const u32* texture = nullptr;
			int texWidth = 0, texHeight = 0;
			bool repeatS = false, repeatT = false, flipS = false, flipT = false;
			bool wBuffer = false, equal = false, front = false, shadowMask = false, shadow = false, wire = false, solid = false;
			bool depthWrite = false; // a translucent pixel's depth is kept
			u32 attr = 0;
			u32 alpha = 0;
			int blend = 0;
		};

		// Where a polygon crosses a row, and what it holds there
		struct Crossing
		{
			double x;
			float t;
			int from, to;
		};
		struct Row
		{
			int count = 0;
			Crossing left, right;
		};
		struct Ends
		{
			float x, z, w, r, g, b, s, t;
		};

		int CeilDiv16(int value)
		{
			return (value + 15) >> 4;
		}

		u32 Expand(u16 colour)
		{
			u32 r = (colour << 1) & 0x3E, g = (colour >> 4) & 0x3E, b = (colour >> 9) & 0x3E;
			return (r ? r + 1 : 0) | (g ? g + 1 : 0) << 8 | (b ? b + 1 : 0) << 16;
		}
		// a drawn pixel's colour as the DS's video memory keeps it, 5 bits each
		u32 Fifteen(u32 pixel)
		{
			return ((pixel >> 1) & 0x1F) | ((pixel >> 9) & 0x1F) << 5 | ((pixel >> 17) & 0x1F) << 10;
		}
		u32 Six(u16 colour)
		{
			return ((colour << 1) & 0x3E) | ((colour << 4) & 0x3E00) | ((colour << 7) & 0x3E0000);
		}
	}

	struct ScaledRenderer::Impl
	{
		const int scale, width, height, stride, bandRows;
		// how far a marked edge reaches: half a DS pixel, to look as thick beside the scene as on the DS
		const int edge;

		Impl(int scale_, int threads) :
			scale(std::clamp(scale_, 1, kScaleMax)), width(kWidth * scale), height(kHeight * scale), stride(width + 2 * kBorder), bandRows(kBandRows * scale),
			edge((scale + 1) / 2), textures(TextureStore{})
		{
			const size_t pixels = (size_t)stride * (height + 2 * kBorder);
			for (std::vector<u32>& buffer : colour)
				buffer.assign(pixels, 0);
			depth.assign(pixels, 0);
			attributes.assign(pixels, 0);
			for (std::vector<u32>& picture : screens)
				picture.assign((size_t)width * height, 0xFF000000);
			shapes.reserve(2048);
			for (int i = 0; i < std::max(0, threads); i++)
				try
				{
					workers.emplace_back([this] { Work(); });
				}
				catch (const std::system_error&)
				{
					break; // the ones there are, and the caller's own, draw all of it
				}
		}

		~Impl()
		{
			Wait(paint);
			Wait(draw);
			{
				std::lock_guard lock(mutex);
				stop = true;
			}
			wake.notify_all();
			for (std::thread& worker : workers)
				worker.join();
			textures.Reset();
		}

		// -- the threads ---------------------------------------------------------------------------------

		// A frame's drawing, or the putting together of its screens: bands taken one after the other
		struct Job
		{
			std::function<void(int)> run;
			int next = 0, total = 0, left = 0;
		};

		std::mutex mutex;
		std::condition_variable wake, done;
		std::vector<std::thread> workers;
		Job draw, paint;
		bool stop = false;
		std::array<bool, kBands> drawn{}, taken{}, finished{};

		// One band of a job, with the lock held around it and let go while it runs
		void Take(Job& job, std::unique_lock<std::mutex>& lock)
		{
			const int band = job.next++;
			lock.unlock();
			job.run(band);
			lock.lock();
			if (--job.left == 0)
				done.notify_all();
		}

		void Work()
		{
			std::unique_lock lock(mutex);
			for (;;)
			{
				wake.wait(lock, [this] { return stop || paint.next < paint.total || draw.next < draw.total; });
				if (stop)
					return;
				Take(paint.next < paint.total ? paint : draw, lock);
			}
		}

		void Begin(Job& job, int total, std::function<void(int)> run)
		{
			Wait(job);
			{
				std::lock_guard lock(mutex);
				job.run = std::move(run);
				job.next = 0;
				job.total = job.left = total;
			}
			wake.notify_all();
		}

		// Until a job is done, taking its bands meanwhile
		void Wait(Job& job)
		{
			std::unique_lock lock(mutex);
			while (job.left > 0)
			{
				if (job.next < job.total)
					Take(job, lock);
				else
					done.wait(lock);
			}
		}

		// -- a frame's polygons --------------------------------------------------------------------------

		std::vector<Shape> shapes;
		melonDS::Texcache<TextureStore, u32*> textures;
		std::array<std::vector<u32>, kColourBuffers> colour; // 6 bits each of red, green and blue, then 5 of alpha
		std::vector<u32> depth, attributes;
		int drawing = 0; // the colour buffer the newest frame is in
		bool again = true; // the next frame is drawn though nothing changed

		// what the frame is drawn with, kept from its start
		u32 dispCnt = 0, alphaRef = 0, clearColour = 0, clearDepth = 0, clearAttr = 0;
		u32 fogColour = 0, fogOffset = 0, fogShift = 0;
		std::array<u8, 34> fogDensity{};
		std::array<u32, 32> toon{};
		std::array<u32, 8> edgeColour{};
		bool clearBitmap = false;
		std::vector<u32> bitmapColour, bitmapDepth; // 256 x 192, as the clear image's scroll places it

		size_t At(int x, int y) const { return (size_t)(y + kBorder) * stride + x + kBorder; }

		void Collect(GPU& gpu)
		{
			auto& gpu3d = gpu.GPU3D;
			dispCnt = gpu3d.RenderDispCnt;
			alphaRef = gpu3d.RenderAlphaRef;
			clearAttr = gpu3d.RenderClearAttr1 & 0x3F000000;
			clearDepth = (gpu3d.RenderClearAttr2 & 0x7FFF) * 0x200 + 0x1FF;
			clearColour = Expand((u16)gpu3d.RenderClearAttr1) | ((gpu3d.RenderClearAttr1 >> 16) & 0x1F) << 24;
			fogColour = Expand((u16)gpu3d.RenderFogColor) | ((gpu3d.RenderFogColor >> 16) & 0x1F) << 24;
			fogOffset = gpu3d.RenderFogOffset;
			fogShift = gpu3d.RenderFogShift;
			std::copy(std::begin(gpu3d.RenderFogDensityTable), std::end(gpu3d.RenderFogDensityTable), fogDensity.begin());
			for (size_t i = 0; i < toon.size(); i++)
				toon[i] = Expand(gpu3d.RenderToonTable[i]);
			for (size_t i = 0; i < edgeColour.size(); i++)
				edgeColour[i] = Expand(gpu3d.RenderEdgeTable[i]);
			clearBitmap = dispCnt & (1 << 14);
			if (clearBitmap)
			{
				bitmapColour.resize(kWidth * kHeight);
				bitmapDepth.resize(kWidth * kHeight); // the fog flag in its top bit
				const u32 left = (gpu3d.RenderClearAttr2 >> 16) & 0xFF, top = (gpu3d.RenderClearAttr2 >> 24) & 0xFF;
				for (u32 y = 0; y < kHeight; y++)
					for (u32 x = 0; x < kWidth; x++)
					{
						const u32 at = ((y + top) & 0xFF) << 9 | ((x + left) & 0xFF) << 1;
						const u16 pixel = gpu.ReadVRAMFlat_Texture<u16>(0x40000 + at), z = gpu.ReadVRAMFlat_Texture<u16>(0x60000 + at);
						bitmapColour[y * kWidth + x] = Expand(pixel) | (pixel & 0x8000 ? 0x1F000000 : 0);
						bitmapDepth[y * kWidth + x] = ((z & 0x7FFFu) * 0x200 + 0x1FF) | (z & 0x8000u) << 16;
					}
			}
			else
				clearAttr |= gpu3d.RenderClearAttr1 & kFog;

			shapes.clear();
			for (u32 i = 0; i < gpu3d.RenderNumPolygons; i++)
				if (const melonDS::Polygon* polygon = gpu3d.RenderPolygonRAM[i]; polygon && !polygon->Degenerate)
				{
					Shape shape;
					if (Read(gpu, *polygon, shape))
						shapes.push_back(shape);
				}
		}

		bool Read(GPU& gpu, const melonDS::Polygon& polygon, Shape& shape)
		{
			const int count = (int)std::min<u32>(polygon.NumVertices, 10);
			shape.attr = polygon.Attr & 0x3F008000;
			shape.front = polygon.FacingView;
			if (!shape.front)
				shape.attr |= kBackFacing;
			shape.alpha = (polygon.Attr >> 16) & 0x1F;
			shape.wire = shape.alpha == 0;
			if (shape.wire)
				shape.alpha = 31;
			shape.blend = (polygon.Attr >> 4) & 3;
			shape.wBuffer = polygon.WBuffer;
			shape.equal = polygon.Attr & (1 << 14);
			shape.depthWrite = polygon.Attr & (1 << 11);
			shape.shadowMask = polygon.IsShadowMask;
			shape.shadow = polygon.IsShadow;
			shape.solid = !polygon.Translucent && !shape.shadow && !shape.shadowMask;
			if (shape.shadowMask && shape.alpha <= alphaRef)
				return false;

			auto corner = [&](int to, int from) {
				const melonDS::Vertex& vertex = *polygon.Vertices[from];
				shape.x[to] = vertex.HiresPosition[0] * scale;
				shape.y[to] = vertex.HiresPosition[1] * scale;
				shape.z[to] = (float)polygon.FinalZ[from];
				shape.w[to] = (float)std::max(1, polygon.FinalW[from]);
				shape.r[to] = (float)vertex.FinalColor[0];
				shape.g[to] = (float)vertex.FinalColor[1];
				shape.b[to] = (float)vertex.FinalColor[2];
				shape.s[to] = (float)vertex.TexCoords[0];
				shape.t[to] = (float)vertex.TexCoords[1];
			};
			for (int i = 0; i < count; i++)
				corner(i, i);
			shape.corners = count;
			const auto [left, right] = std::minmax_element(shape.x, shape.x + count);
			const auto [top, bottom] = std::minmax_element(shape.y, shape.y + count);
			if (polygon.Type == 1 || *left == *right || *top == *bottom)
			{
				// a line, which the DS draws a pixel thick: one of its pixels here too, across the way it runs
				int a = 0, b = 0;
				long long longest = -1;
				for (int i = 0; i < count; i++)
					for (int j = i + 1; j < count; j++)
					{
						const long long dx = shape.x[i] - shape.x[j], dy = shape.y[i] - shape.y[j];
						if (dx * dx + dy * dy > longest)
							longest = dx * dx + dy * dy, a = i, b = j;
					}
				const bool flat = std::abs(shape.x[a] - shape.x[b]) >= std::abs(shape.y[a] - shape.y[b]);
				const int thick = 16 * scale;
				corner(0, a), corner(1, b), corner(2, b), corner(3, a);
				if (shape.x[0] == shape.x[1] && shape.y[0] == shape.y[1])
					shape.x[1] += thick, shape.x[2] += thick; // a point
				for (int i = 2; i < 4; i++)
					(flat ? shape.y[i] : shape.x[i]) += thick;
				shape.corners = 4;
				shape.wire = false;
			}
			const auto [first, last] = std::minmax_element(shape.y, shape.y + shape.corners);
			// a row is covered where the polygon has its middle
			shape.top = std::max(0, CeilDiv16(*first - 8));
			shape.bottom = std::min(height, CeilDiv16(*last - 8));
			if (shape.top >= shape.bottom)
				return false;

			if ((dispCnt & 1) && ((polygon.TexParam >> 26) & 7) != 0 && !shape.shadowMask)
			{
				u32* pixels = nullptr;
				u32 layer = 0;
				u32* variant = nullptr;
				textures.GetTexture(gpu, polygon.TexParam, polygon.TexPalette, pixels, layer, variant);
				shape.texWidth = (int)melonDS::TextureWidth(polygon.TexParam);
				shape.texHeight = (int)melonDS::TextureHeight(polygon.TexParam);
				shape.texture = pixels + (size_t)shape.texWidth * shape.texHeight * layer;
				shape.repeatS = polygon.TexParam & (1 << 16);
				shape.repeatT = polygon.TexParam & (1 << 17);
				shape.flipS = polygon.TexParam & (1 << 18);
				shape.flipT = polygon.TexParam & (1 << 19);
			}
			return true;
		}

		// -- drawing a band ------------------------------------------------------------------------------

		// What a thread needs for a band
		struct Scratch
		{
			std::array<Row, kBandRows * kScaleMax + 2 * kScaleMax> rows;
			std::vector<u8> stencil;
			std::array<bool, kBandRows * kScaleMax> maskBefore; // the last polygon on the row was a shadow's mask
			alignas(32) std::array<int, kMaxWidth> z;
			alignas(32) std::array<u32, kMaxWidth> pass;
			alignas(32) std::array<float, kMaxWidth> along;
			alignas(32) std::array<int, kMaxWidth> texel;
			alignas(32) std::array<u32, kMaxWidth> vertex; // the corners' colour there, 6 bits each
		};

		void ClearBand(int first, int last)
		{
			std::vector<u32>& pixels = colour[drawing];
			const int from = first == 0 ? -kBorder : first, to = last == height ? height + kBorder : last;
			for (int y = from; y < to; y++)
			{
				const size_t row = At(-kBorder, y);
				std::fill_n(&pixels[row], stride, clearColour);
				std::fill_n(&depth[row], stride, clearDepth);
				std::fill_n(&attributes[row], stride, clearAttr);
				if (!clearBitmap || y < 0 || y >= height)
					continue;
				const u32* fromColour = &bitmapColour[(size_t)(y / scale) * kWidth];
				const u32* fromDepth = &bitmapDepth[(size_t)(y / scale) * kWidth];
				const size_t start = At(0, y);
				for (int x = 0; x < width; x++)
				{
					pixels[start + x] = fromColour[x / scale];
					depth[start + x] = fromDepth[x / scale] & 0xFFFFFF;
					attributes[start + x] = clearAttr | (fromDepth[x / scale] >> 31 ? kFog : 0);
				}
			}
		}

		// The rows from first to last that the polygon crosses, and where
		void Cross(const Shape& shape, int first, int last, Row* rows) const
		{
			for (int i = 0; i < last - first; i++)
				rows[i].count = 0;
			for (int i = 0; i < shape.corners; i++)
			{
				int a = i, b = i + 1 == shape.corners ? 0 : i + 1;
				if (shape.y[a] == shape.y[b])
					continue;
				// always from its upper corner, so that two polygons that share an edge agree on it
				if (shape.y[a] > shape.y[b])
					std::swap(a, b);
				const int from = std::max(first, CeilDiv16(shape.y[a] - 8)), to = std::min(last, CeilDiv16(shape.y[b] - 8));
				if (from >= to)
					continue;
				const double tall = 1.0 / (shape.y[b] - shape.y[a]);
				const double slope = (shape.x[b] - shape.x[a]) * tall;
				for (int y = from; y < to; y++)
				{
					const int down = y * 16 + 8 - shape.y[a];
					const Crossing crossing{shape.x[a] + down * slope, (float)(down * tall), a, b};
					Row& row = rows[y - first];
					if (row.count == 0 || crossing.x < row.left.x)
						row.left = crossing;
					if (row.count == 0 || crossing.x > row.right.x)
						row.right = crossing;
					row.count++;
				}
			}
		}

		static int StartOf(double x)
		{
			return (int)std::ceil((x - 8.0) * 0.0625);
		}

		static Ends Interpolate(const Shape& shape, const Crossing& crossing)
		{
			const int a = crossing.from, b = crossing.to;
			// perspective: the DS weighs the way along the edge by the corners' W
			const float t = crossing.t, near = t * shape.w[a], far = (1.0f - t) * shape.w[b];
			const float f = shape.w[a] == shape.w[b] ? t : near / (near + far);
			auto mix = [](float from, float to, float by) { return from + (to - from) * by; };
			return {(float)(crossing.x * 0.0625), mix(shape.z[a], shape.z[b], shape.wBuffer ? f : t), mix(shape.w[a], shape.w[b], f), mix(shape.r[a], shape.r[b], f),
				mix(shape.g[a], shape.g[b], f), mix(shape.b[a], shape.b[b], f), mix(shape.s[a], shape.s[b], f), mix(shape.t[a], shape.t[b], f)};
		}

		u32 Blend(u32 source, u32 target, u32 alpha) const
		{
			const u32 under = target >> 24;
			if (under == 0)
				return source;
			u32 rgb = source & 0x3F3F3F;
			if (dispCnt & (1 << 3))
			{
				const u32 a = alpha + 1;
				rgb = (((source & 0x3F003F) * a + (target & 0x3F003F) * (32 - a)) >> 5 & 0x3F003F) |
					(((source & 0x3F00) * a + (target & 0x3F00) * (32 - a)) >> 5 & 0x3F00);
			}
			return rgb | std::max(alpha, under) << 24;
		}

		// A pixel of a polygon before it meets what is under it (melonDS's RenderPixel)
		template <bool kTexture, int kBlend>
		u32 Shade(const Shape& shape, u32 vertex, int texel) const
		{
			u32 r = vertex & 0x3F, g = (vertex >> 8) & 0x3F, b = (vertex >> 16) & 0x3F;
			const u32 toonColour = kBlend == 2 ? toon[r >> 1] : 0;
			const bool highlight = kBlend == 2 && (dispCnt & 2);
			if (highlight)
				g = b = r;
			else if (kBlend == 2)
				r = toonColour & 0x3F, g = (toonColour >> 8) & 0x3F, b = (toonColour >> 16) & 0x3F;
			u32 a = shape.alpha;
			if (kTexture)
			{
				const u32 pixel = shape.texture[texel];
				const u32 tr = pixel & 0x3F, tg = (pixel >> 8) & 0x3F, tb = (pixel >> 16) & 0x3F, ta = pixel >> 24;
				if (kBlend & 1)
				{
					// a decal: the texture over the corners' colour
					if (ta == 31)
						r = tr, g = tg, b = tb;
					else if (ta)
					{
						r = (tr * ta + r * (31 - ta)) >> 5;
						g = (tg * ta + g * (31 - ta)) >> 5;
						b = (tb * ta + b * (31 - ta)) >> 5;
					}
				}
				else
				{
					r = ((tr + 1) * (r + 1) - 1) >> 6;
					g = ((tg + 1) * (g + 1) - 1) >> 6;
					b = ((tb + 1) * (b + 1) - 1) >> 6;
					a = ((ta + 1) * (a + 1) - 1) >> 5;
				}
			}
			if (highlight)
			{
				r = std::min(63u, r + (toonColour & 0x3F));
				g = std::min(63u, g + ((toonColour >> 8) & 0x3F));
				b = std::min(63u, b + ((toonColour >> 16) & 0x3F));
			}
			return r | g << 8 | b << 16 | (shape.wire ? 31 : a) << 24;
		}

		template <bool kTexture, int kBlend>
		void Plot(const Shape& shape, Scratch& scratch, size_t row, int start, int end, int innerStart, int innerEnd)
		{
			u32* pixels = &colour[drawing][row];
			u32* depths = &depth[row];
			u32* attrs = &attributes[row];
			for (int x = start; x < end; x++)
			{
				if (!scratch.pass[x])
					continue;
				const u32 shaded = Shade<kTexture, kBlend>(shape, scratch.vertex[x], scratch.texel[x]);
				const u32 alpha = shaded >> 24;
				if (alpha <= alphaRef)
					continue;
				if (alpha == 31)
				{
					pixels[x] = shaded;
					depths[x] = (u32)scratch.z[x];
					attrs[x] = shape.attr | (x < innerStart || x >= innerEnd ? kEdge : 0);
					continue;
				}
				const u32 before = attrs[x];
				u32 attr = (shape.attr & 0xE0F0) | ((shape.attr >> 8) & 0xFF0000) | kTranslucent | (before & 0xFF00000F);
				if (shape.shadow && !(before & kTranslucent))
				{
					// a shadow does not fall on its own polygon
					if ((before & 0x3F000000) == (shape.attr & 0x3F000000))
						continue;
				}
				else if ((before & 0x7F0000) == (attr & 0x7F0000))
					continue; // nor is one translucent polygon drawn over itself
				if (!(before & kFog))
					attr &= ~kFog;
				pixels[x] = Blend(shaded, pixels[x], alpha);
				if (shape.depthWrite)
					depths[x] = (u32)scratch.z[x];
				attrs[x] = attr;
			}
		}

		// One row of a polygon, from start to end; between innerStart and innerEnd it is not its edge
		void Span(const Shape& shape, Scratch& scratch, int y, int bandFirst, const Row& crossed, int start, int end, int innerStart, int innerEnd)
		{
			const Ends l = Interpolate(shape, crossed.left), r = Interpolate(shape, crossed.right);
			const float wide = r.x - l.x;
			const float step = wide > 0.0f ? 1.0f / wide : 0.0f;
			const float begin = wide > 0.0f ? ((float)start + 0.5f - l.x) * step : 0.0f;
			float* along = scratch.along.data();
			int* z = scratch.z.data();
			u32* pass = scratch.pass.data();
			const bool perspective = l.w != r.w;
			for (int x = start; x < end; x++)
				along[x] = std::min(1.0f, std::max(0.0f, begin + (float)(x - start) * step));
			if (!shape.wBuffer)
				for (int x = start; x < end; x++)
					z[x] = (int)(l.z + (r.z - l.z) * along[x]);
			if (perspective)
				for (int x = start; x < end; x++)
					along[x] = along[x] * l.w / (r.w + along[x] * (l.w - r.w));
			if (shape.wBuffer)
				for (int x = start; x < end; x++)
					z[x] = (int)(l.z + (r.z - l.z) * along[x]);

			const size_t row = At(0, y);
			const u32* depths = &depth[row];
			const u32* attrs = &attributes[row];
			if (shape.equal)
			{
				// near enough: the DS's own margins
				const int margin = shape.wBuffer ? 0xFF : 0x200;
				for (int x = start; x < end; x++)
					pass[x] = (u32)((int)depths[x] - z[x] + margin) <= (u32)(2 * margin);
			}
			else if (shape.front) // over an opaque back face, one as near passes too
				for (int x = start; x < end; x++)
					pass[x] = z[x] < (int)depths[x] + ((attrs[x] & (kTranslucent | kBackFacing)) == kBackFacing ? 1 : 0);
			else
				for (int x = start; x < end; x++)
					pass[x] = z[x] < (int)depths[x];

			const int line = y - bandFirst;
			u8* stencil = &scratch.stencil[(size_t)line * width];
			if (shape.shadowMask)
			{
				// a shadow falls where its volume's back is behind something
				if (!scratch.maskBefore[line])
					std::memset(stencil, 0, width);
				scratch.maskBefore[line] = true;
				for (int x = start; x < end; x++)
					if (!pass[x] && (x < innerStart || x >= innerEnd || !shape.wire))
						stencil[x] = 1;
				return;
			}
			scratch.maskBefore[line] = false;
			if (shape.shadow)
				for (int x = start; x < end; x++)
					pass[x] &= stencil[x];
			if (shape.wire)
				for (int x = std::max(start, innerStart); x < std::min(end, innerEnd); x++)
					pass[x] = 0;

			u32 any = 0;
			for (int x = start; x < end; x++)
				any |= pass[x];
			if (!any)
				return;

			// the corners' colours, 9 bits of them, to 6
			if (l.r == r.r && l.g == r.g && l.b == r.b)
				std::fill(scratch.vertex.begin() + start, scratch.vertex.begin() + end, (u32)((int)l.r >> 3) | (u32)((int)l.g >> 3) << 8 | (u32)((int)l.b >> 3) << 16);
			else
				for (int x = start; x < end; x++)
				{
					const int red = (int)(l.r + (r.r - l.r) * along[x]) >> 3, green = (int)(l.g + (r.g - l.g) * along[x]) >> 3,
							  blue = (int)(l.b + (r.b - l.b) * along[x]) >> 3;
					scratch.vertex[x] = (u32)(red | green << 8 | blue << 16);
				}
			if (shape.texture)
			{
				// sixteenths of a texel; the texture repeated, turned over each time, or held at its border
				const int across = shape.texWidth, down = shape.texHeight;
				auto wrap = [](int at, int size, bool repeat, bool flip) {
					const int turned = at & (2 * size - 1), over = turned & size ? 2 * size - 1 - turned : turned;
					return repeat ? (flip ? over : at & (size - 1)) : std::min(size - 1, std::max(0, at));
				};
				constexpr float kUp = 65536.0f; // above zero, where cutting the fraction off rounds down
				for (int x = start; x < end; x++)
				{
					const int s = ((int)(l.s + (r.s - l.s) * along[x] + kUp) - 65536) >> 4, t = ((int)(l.t + (r.t - l.t) * along[x] + kUp) - 65536) >> 4;
					scratch.texel[x] = wrap(t, down, shape.repeatT, shape.flipT) * across + wrap(s, across, shape.repeatS, shape.flipS);
				}
				switch (shape.blend)
				{
				case 0: return Plot<true, 0>(shape, scratch, row, start, end, innerStart, innerEnd);
				case 2: return Plot<true, 2>(shape, scratch, row, start, end, innerStart, innerEnd);
				default: return Plot<true, 1>(shape, scratch, row, start, end, innerStart, innerEnd);
				}
			}
			if (shape.blend == 2)
				return Plot<false, 2>(shape, scratch, row, start, end, innerStart, innerEnd);
			return Plot<false, 0>(shape, scratch, row, start, end, innerStart, innerEnd);
		}

		void DrawShape(const Shape& shape, Scratch& scratch, int first, int last)
		{
			const int top = std::max(first, shape.top), bottom = std::min(last, shape.bottom);
			if (top >= bottom)
				return;
			// the polygon's own edge: what edge marking may colour, and all there is of a wireframe
			const bool edges = shape.wire || (dispCnt & (1 << 5));
			const int reach = !edges ? 0 : shape.wire ? scale : edge;
			Row* rows = scratch.rows.data();
			Cross(shape, top - reach, bottom + reach, rows);
			for (int y = top; y < bottom; y++)
			{
				const Row& row = rows[y - top + reach];
				if (row.count < 2)
					continue;
				int start = std::max(0, StartOf(row.left.x)), end = std::min(width, StartOf(row.right.x));
				if (start >= end)
				{
					// thinner than a pixel: the DS draws one all the same, so a rope or a mast does not break up
					if (!shape.solid)
						continue;
					start = (int)std::floor(row.left.x * 0.0625);
					if (start < 0 || start >= width)
						continue;
					end = start + 1;
				}
				int innerStart = 0, innerEnd = width;
				if (edges)
				{
					const Row &above = rows[y - top], &below = rows[y - top + 2 * reach];
					if (above.count < 2 || below.count < 2)
						innerStart = innerEnd = 0;
					else
					{
						innerStart = StartOf(std::max({above.left.x, row.left.x, below.left.x})) + reach;
						innerEnd = StartOf(std::min({above.right.x, row.right.x, below.right.x})) - reach;
						if (innerStart >= innerEnd)
							innerStart = innerEnd = 0;
					}
				}
				Span(shape, scratch, y, first, row, start, end, innerStart, innerEnd);
			}
		}

		void DrawBand(int band)
		{
			thread_local std::unique_ptr<Scratch> scratch;
			if (!scratch)
				scratch = std::make_unique<Scratch>();
			scratch->stencil.assign((size_t)bandRows * width, 0);
			scratch->maskBefore.fill(false);
			const int first = band * bandRows, last = first + bandRows;
			ClearBand(first, last);
			for (const Shape& shape : shapes)
				if (shape.top < last && shape.bottom > first)
					DrawShape(shape, *scratch, first, last);
			// the band, and those beside it, have their edges and their fog once their neighbours are drawn
			for (;;)
			{
				int ready = -1;
				{
					std::lock_guard lock(mutex);
					drawn[band] = true;
					for (int i = std::max(0, band - 1); i <= std::min(kBands - 1, band + 1) && ready < 0; i++)
						if (!taken[i] && drawn[i] && (i == 0 || drawn[i - 1]) && (i == kBands - 1 || drawn[i + 1]))
							ready = i;
					if (ready < 0)
						return;
					taken[ready] = true;
				}
				FinishBand(ready * bandRows, (ready + 1) * bandRows);
				{
					std::lock_guard lock(mutex);
					finished[ready] = true;
				}
				done.notify_all();
			}
		}

		// The edges marked, and the fog
		void FinishBand(int first, int last)
		{
			std::vector<u32>& pixels = colour[drawing];
			if (dispCnt & (1 << 5))
				for (int y = first; y < last; y++)
				{
					const size_t row = At(0, y);
					for (int x = 0; x < width; x++)
					{
						const size_t at = row + x;
						const u32 attr = attributes[at];
						if (!(attr & kEdge))
							continue;
						const u32 id = attr >> 24, z = depth[at];
						const size_t down = (size_t)stride * edge;
						for (const size_t beside : {at - edge, at + edge, at - down, at + down})
							if (attributes[beside] >> 24 != id && z < depth[beside])
							{
								pixels[at] = edgeColour[id >> 3] | (pixels[at] & 0xFF000000);
								break;
							}
					}
				}
			if (dispCnt & (1 << 7))
			{
				const bool coloured = !(dispCnt & (1 << 6));
				const u32 fogAlpha = fogColour >> 24;
				for (size_t row = At(0, first); row < At(0, last); row += stride)
					for (size_t at = row; at < row + width; at++)
					{
						if (!(attributes[at] & kFog))
							continue;
						const u32 thick = Density(depth[at]), thin = 128 - thick;
						u32 pixel = pixels[at];
						const u32 alpha = (fogAlpha * thick + (pixel >> 24) * thin) >> 7;
						if (coloured)
							pixel = (((fogColour & 0x3F003F) * thick + (pixel & 0x3F003F) * thin) >> 7 & 0x3F003F) |
								(((fogColour & 0x3F00) * thick + (pixel & 0x3F00) * thin) >> 7 & 0x3F00);
						pixels[at] = (pixel & 0x3F3F3F) | alpha << 24;
					}
			}
		}

		u32 Density(u32 z) const
		{
			u32 id = 0, fraction = 0;
			if (z >= fogOffset)
			{
				z = ((z - fogOffset) >> 2) << fogShift;
				id = z >> 17;
				if (id >= 32)
					id = 32;
				else
					fraction = z & 0x1FFFF;
			}
			const u32 density = (fogDensity[id] * (0x20000 - fraction) + fogDensity[id + 1] * fraction) >> 17;
			return density >= 127 ? 128 : density;
		}

		// -- the frames ----------------------------------------------------------------------------------

		void Render(GPU& gpu)
		{
			Wait(draw);
			const bool changed = textures.Update(gpu);
			if (!changed && !again && gpu.GPU3D.RenderFrameIdentical)
				return;
			again = false;
			// into a buffer that neither a screen being put together nor a capture still wants
			int next = (drawing + 1) % kColourBuffers;
			auto wanted = [this](int buffer) {
				return buffer == drawing || std::any_of(captures.begin(), captures.end(), [&](const Capture& c) { return c.buffer == buffer; });
			};
			for (int i = 0; i < kColourBuffers && wanted(next); i++)
				next = (next + 1) % kColourBuffers;
			if (next == shown) // the screens are still being put together from it
				Wait(paint);
			Collect(gpu);
			{
				std::lock_guard lock(mutex);
				drawing = next;
				drawn.fill(false);
				taken.fill(false);
				finished.fill(false);
			}
			Begin(draw, kBands, [this](int band) { DrawBand(band); });
		}

		// Where in a DS pixel's square the one the DS is shown of it is
		int Middle() const { return (scale - 1) / 2; }

		std::array<u32, kWidth> line{};
		u32* Line(int y)
		{
			if (y < 0 || y >= kHeight)
				y = kHeight - 1;
			const int band = y / kBandRows;
			{
				std::unique_lock lock(mutex);
				while (!finished[band] && draw.left > 0)
				{
					if (draw.next < draw.total)
						Take(draw, lock);
					else
						done.wait(lock);
				}
			}
			const u32* row = &colour[drawing][At(Middle(), y * scale + Middle())];
			for (int x = 0; x < kWidth; x++)
				line[x] = row[x * scale];
			return line.data();
		}

		// -- the captures --------------------------------------------------------------------------------

		// A frame the DS put in its video memory, and the larger picture of it
		struct Capture
		{
			int buffer = -1;
			int scroll = 0;
			u64 frame = 0;
			std::vector<u16> pixels; // as video memory has it
		};
		std::array<Capture, 4> captures; // by video memory bank
		u64 frames = 0;

		void Captured(GPU& gpu)
		{
			const auto& engine = gpu.GPU2D_A;
			const u32 control = engine.CaptureCnt;
			Wait(paint); // which reads the captures there are
			// a whole screen's, of what the 3D is part of
			if (!engine.CaptureLatch || ((control >> 20) & 3) != 3 || ((control >> 29) & 3) == 1)
				return;
			const u32 bank = (control >> 16) & 3, from = ((control >> 18) & 3) << 14;
			if (!(gpu.VRAMMap_LCDC & (1 << bank)))
				return;
			Capture& capture = captures[bank];
			const u16* memory = (const u16*)gpu.VRAM[bank];
			capture.pixels.resize(kWidth * kHeight);
			for (u32 i = 0; i < kWidth * kHeight; i++)
				capture.pixels[i] = memory[(from + i) & 0xFFFF] & 0x7FFF;
			capture.buffer = drawing;
			capture.scroll = Scroll(gpu.GPU3D.GetRenderXPos());
			capture.frame = frames;
		}

		static int Scroll(u32 position)
		{
			return position & 0x100 ? (int)(position & 0x1FF) - 512 : (int)(position & 0x1FF);
		}

		// -- the screens ---------------------------------------------------------------------------------

		std::array<std::vector<u32>, 2> screens;
		std::array<const u32*, 2> layers{};
		int shown = 0; // the colour buffer the screens are put together from

		void Compose(const GPU& gpu)
		{
			Wait(paint);
			const int back = gpu.FrontBuffer ^ 1;
			layers = {gpu.Framebuffer[back][0].get(), gpu.Framebuffer[back][1].get()};
			shown = drawing;
			frames++;
			Begin(paint, 2 * kBands, [this](int band) {
				for (int y = 0; y < kBandRows; y++)
					ComposeLine(band / kBands, band % kBands * kBandRows + y);
			});
		}

		// The capture a line of a screen shows, if it does; most of it, or any of it from a capture just made
		const Capture* CaptureOn(const u32* pixels, int y) const
		{
			const Capture* best = nullptr;
			int most = 0;
			for (const Capture& capture : captures)
			{
				if (capture.buffer < 0)
					continue;
				const u16* kept = &capture.pixels[(size_t)y * kWidth];
				int same = 0;
				for (int x = 0; x < kWidth; x++)
					same += (pixels[x] & 0x3F3F3F) == Six(kept[x]);
				if (same > most && same >= (frames - capture.frame <= 4 ? kWidth / 4 : kWidth - kWidth / 8))
					best = &capture, most = same;
			}
			return best;
		}

		void ComposeLine(int screen, int y)
		{
			const u32* pixels = layers[screen] + (size_t)y * kLayerStride;
			const u32 control = pixels[kWidth * 3];
			const u32 mode = (control >> 16) & 3;
			u32* out = &screens[screen][(size_t)y * scale * width];

			// the screen's own brightness, then 6 bits to 8
			std::array<u8, 64> level;
			const int factor = std::min<u32>(16, control & 0x1F), way = mode ? (control >> 14) & 3 : 0;
			for (int i = 0; i < 64; i++)
			{
				const int lit = way == 1 ? i + ((63 - i) * factor >> 4) : way == 2 ? i - ((i * factor + 15) >> 4) : i;
				level[i] = (u8)(lit << 2 | lit >> 4);
			}
			auto show = [&level](u32 pixel) {
				return 0xFF000000 | (u32)level[pixel & 0x3F] << 16 | (u32)level[(pixel >> 8) & 0x3F] << 8 | level[(pixel >> 16) & 0x3F];
			};

			const u32 *over = pixels + kWidth, *how = pixels + 2 * kWidth;
			bool scene = false;
			if (mode == 1)
				for (int x = 0; x < kWidth && !scene; x++)
					scene = (how[x] >> 24 & 0xF) <= 4;
			const Capture* capture = CaptureOn(pixels, y);
			if (!scene && !capture)
			{
				for (int x = 0; x < kWidth; x++)
					std::fill_n(out + x * scale, scale, show(pixels[x]));
				for (int i = 1; i < scale; i++)
					std::memcpy(out + (size_t)i * width, out, (size_t)width * 4);
				return;
			}
			const int scroll = Scroll((control >> 24) | ((control & 0x800000) >> 15));
			for (int i = 0; i < scale; i++, out += width)
			{
				const u32* row = &colour[shown][At(0, y * scale + i)];
				const u32* kept = capture ? &colour[capture->buffer][At(0, y * scale + i)] : nullptr;
				const u32* middle = capture ? &colour[capture->buffer][At(Middle(), y * scale + Middle())] : nullptr;
				for (int x = 0; x < kWidth; x++)
				{
					const u32 pixel = pixels[x], blend = scene ? how[x] >> 24 & 0xF : 7;
					u32* square = out + x * scale;
					if (blend > 4)
					{
						const u32 flat = show(pixel);
						const int from = capture ? x + capture->scroll : -1;
						if (from >= 0 && from < kWidth && (pixel & 0x3F3F3F) == Six(capture->pixels[(size_t)y * kWidth + x]) && middle[from * scale] >> 24 &&
							Fifteen(middle[from * scale]) == capture->pixels[(size_t)y * kWidth + x])
							for (int j = 0; j < scale; j++)
							{
								const u32 larger = kept[from * scale + j];
								square[j] = larger >> 24 ? show(larger) : flat;
							}
						else
							std::fill_n(square, scale, flat);
						continue;
					}
					const int from = x + scroll;
					const u32 under = show(over[x]);
					if (from < 0 || from >= kWidth)
					{
						std::fill_n(square, scale, under);
						continue;
					}
					for (int j = 0; j < scale; j++)
					{
						const u32 drawn3d = row[from * scale + j];
						square[j] = drawn3d >> 24 ? show(Mix(blend, pixel, how[x], drawn3d)) : under;
					}
				}
			}
		}

		// The 3D's pixel among the 2D's (melonDS's compositor)
		static u32 Mix(u32 blend, u32 pixel, u32 how, u32 drawn3d)
		{
			auto each = [](auto&& f) { return f(0) | f(8) << 8 | f(16) << 16; };
			auto of = [](u32 value, int shift) { return (value >> shift) & 0x3F; };
			switch (blend)
			{
			case 4: // over the 2D, as see-through as it is
			{
				const u32 a = ((drawn3d >> 24) & 0x1F) + 1;
				return each([&](int i) { return std::min(63u, (of(drawn3d, i) * a + of(pixel, i) * (32 - a) + 16) >> 5); });
			}
			case 1: // under it
			{
				const u32 a = (how >> 8) & 0x1F, b = (how >> 16) & 0x1F;
				return each([&](int i) { return std::min(63u, (of(pixel, i) * a + of(drawn3d, i) * b + 8) >> 4); });
			}
			case 2: // over it, brighter
			{
				const u32 by = (how >> 8) & 0x1F;
				return each([&](int i) { return of(drawn3d, i) + (((63 - of(drawn3d, i)) * by + 8) >> 4); });
			}
			case 3: // or darker
			{
				const u32 by = (how >> 8) & 0x1F;
				return each([&](int i) { return of(drawn3d, i) - ((of(drawn3d, i) * by + 7) >> 4); });
			}
			default: return drawn3d;
			}
		}
	};

	ScaledRenderer::ScaledRenderer(int scale, int threads) :
		Renderer3D(true), m(std::make_unique<Impl>(scale, threads))
	{
	}

	ScaledRenderer::~ScaledRenderer() = default;

	void ScaledRenderer::Reset(GPU& gpu)
	{
		Settle();
		m->textures.Reset();
		for (Impl::Capture& capture : m->captures)
			capture = {};
		for (std::vector<u32>& buffer : m->colour)
			std::fill(buffer.begin(), buffer.end(), 0);
		m->finished.fill(true);
		m->again = true;
	}

	void ScaledRenderer::Stop(const GPU& gpu)
	{
		Settle();
	}

	void ScaledRenderer::RenderFrame(GPU& gpu)
	{
		m->Render(gpu);
	}

	void ScaledRenderer::RestartFrame(GPU& gpu)
	{
		m->again = true;
		m->Render(gpu);
	}

	void ScaledRenderer::VCount144(GPU& gpu)
	{
		// the DS's own memory may change from here: the frame is whole first
		m->Wait(m->draw);
		m->Captured(gpu);
	}

	u32* ScaledRenderer::GetLine(int line)
	{
		return m->Line(line);
	}

	void ScaledRenderer::Blit(const GPU& gpu)
	{
		m->Compose(gpu);
	}

	int ScaledRenderer::Scale() const
	{
		return m->scale;
	}

	const uint32_t* ScaledRenderer::Screen(int which)
	{
		m->Wait(m->paint);
		return m->screens[which & 1].data();
	}

	void ScaledRenderer::Settle()
	{
		m->Wait(m->paint);
		m->Wait(m->draw);
	}

	void ScaledRenderer::Reload(GPU& gpu)
	{
		Settle();
		// a state holds another moment's video memory: no capture of before is any of its
		for (Impl::Capture& capture : m->captures)
			capture = {};
		RestartFrame(gpu);
	}
}
