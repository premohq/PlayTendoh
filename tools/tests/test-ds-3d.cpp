// The DS's 3D drawn larger than the DS draws it (port/melonds/render3d.h), beside melonDS's own renderer:
// melonDS's whole core runs a DS whose processors stand still, its 3D is given the drawing commands a game
// gives it, and the frames are compared. What the larger picture shrinks to is the DS's own; the 2D is the
// same to the pixel; a screen that shows what the DS captured is as fine as the 3D it was made from.
//   test-ds-3d [FOLDER]   with a folder, the pictures are kept there as PPMs
#include "melonds/render3d.h"

#include "Args.h"
#include "GPU3D_Soft.h"
#include "NDS.h"
#include "Platform.h"
#include "Savestate.h"

#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace melonDS;

namespace
{
	int s_failed = 0;
	std::string s_folder;

	void Check(bool good, const std::string& what)
	{
		std::printf("%s %s\n", good ? "ok  " : "FAIL", what.c_str());
		s_failed += !good;
	}

	struct Picture
	{
		int width = 0, height = 0;
		std::vector<u32> pixels;
	};

	void Keep(const Picture& picture, const std::string& name)
	{
		if (s_folder.empty())
			return;
		std::FILE* file = std::fopen((s_folder + "/" + name + ".ppm").c_str(), "wb");
		if (!file)
			return;
		std::fprintf(file, "P6 %d %d 255\n", picture.width, picture.height);
		for (const u32 pixel : picture.pixels)
			for (const int shift : {16, 8, 0})
				std::fputc((pixel >> shift) & 0xFF, file);
		std::fclose(file);
	}

	// A DS with nothing in it, its processors standing still
	struct Console
	{
		std::unique_ptr<NDS> nds;
		ps5melonds::ScaledRenderer* scaled = nullptr;

		Console(int scale, int threads)
		{
			NDSArgs args;
			args.JIT = std::nullopt;
			if (scale > 1)
				args.Renderer3D = std::make_unique<ps5melonds::ScaledRenderer>(scale, threads);
			nds = std::make_unique<NDS>(std::move(args), nullptr);
			nds->Reset();
			if (scale > 1)
				scaled = static_cast<ps5melonds::ScaledRenderer*>(&nds->GetRenderer3D());
			nds->ARM9Write32(0x02000000, 0xEAFFFFFE); // a branch to itself
			nds->ARM7Write32(0x02000100, 0xEAFFFFFE);
			nds->ARM9.JumpTo(0x02000000);
			nds->ARM7.JumpTo(0x02000100);
			nds->Start();
			Write16(0x04000304, 0x820F); // both screens on, the first engine's on top
		}

		void Write8(u32 at, u8 value) { nds->ARM9Write8(at, value); }
		void Write16(u32 at, u16 value) { nds->ARM9Write16(at, value); }
		void Write32(u32 at, u32 value) { nds->ARM9Write32(at, value); }
		void Frame() { nds->RunFrame(); }

		int m_queued = 0;
		// A drawing command, its queue given a frame to empty before it is full
		void Gx(u32 at, std::initializer_list<u32> values)
		{
			if (m_queued + (int)values.size() > 200)
			{
				Frame();
				m_queued = 0;
			}
			for (const u32 value : values)
				nds->GPU.GPU3D.Write32(at, value);
			m_queued += (int)std::max<size_t>(1, values.size());
		}

		Picture Screen(int which)
		{
			if (scaled)
			{
				const int width = 256 * scaled->Scale(), height = 192 * scaled->Scale();
				const uint32_t* pixels = scaled->Screen(which);
				return {width, height, {pixels, pixels + (size_t)width * height}};
			}
			const u32* pixels = nds->GPU.Framebuffer[nds->GPU.FrontBuffer][which].get();
			return {256, 192, {pixels, pixels + 256 * 192}};
		}
	};

	u32 Fixed(double value) { return (u32)(s32)std::lround(value * 4096.0); }
	u32 Vertex10(double x, double y) { return ((u32)(s32)std::lround(x * 4096) & 0xFFFF) | ((u32)(s32)std::lround(y * 4096) & 0xFFFF) << 16; }

	enum Command : u32
	{
		kMatrixMode = 0x04000440, kMatrixIdentity = 0x04000454, kMatrixLoad = 0x04000458, kTranslate = 0x04000470, kScale = 0x0400046C, kMultiply3 = 0x04000468,
		kColour = 0x04000480, kTexCoord = 0x04000488, kVertex = 0x0400048C, kAttributes = 0x040004A4, kTexture = 0x040004A8, kPalette = 0x040004AC,
		kBegin = 0x04000500, kEnd = 0x04000504, kSwap = 0x04000540, kViewport = 0x04000580,
	};

	constexpr u32 kBothSides = 0xC0;
	u32 Attributes(int mode, int alpha, int id, u32 more = 0) { return kBothSides | (u32)mode << 4 | (u32)alpha << 16 | (u32)id << 24 | more; }

	struct Corner
	{
		double x, y, z, s = 0, t = 0;
		u16 colour = 0x7FFF;
	};
	void Polygon3d(Console& ds, std::initializer_list<Corner> corners)
	{
		ds.Gx(kBegin, {corners.size() == 4 ? 1u : 0u});
		for (const Corner& c : corners)
		{
			ds.Gx(kColour, {c.colour});
			ds.Gx(kTexCoord, {((u32)(s32)(c.s * 16) & 0xFFFF) | ((u32)(s32)(c.t * 16) & 0xFFFF) << 16});
			ds.Gx(kVertex, {Vertex10(c.x, c.y), (u32)(s32)std::lround(c.z * 4096) & 0xFFFF});
		}
		ds.Gx(kEnd, {0});
	}

	void Box(Console& ds, double x, double y, double z, double half, double turn, u16 a, u16 b)
	{
		const double c = std::cos(turn) * half, s = std::sin(turn) * half;
		auto at = [&](double u, double v, double w, double ts, double tt, u16 colour) { return Corner{x + u * c - w * s, y + v * half, z + u * s + w * c, ts, tt, colour}; };
		Polygon3d(ds, {at(-1, -1, 1, 0, 64, a), at(1, -1, 1, 64, 64, a), at(1, 1, 1, 64, 0, b), at(-1, 1, 1, 0, 0, b)});
		Polygon3d(ds, {at(1, -1, -1, 0, 64, a), at(-1, -1, -1, 64, 64, a), at(-1, 1, -1, 64, 0, b), at(1, 1, -1, 0, 0, b)});
		Polygon3d(ds, {at(1, -1, 1, 0, 64, b), at(1, -1, -1, 64, 64, b), at(1, 1, -1, 64, 0, a), at(1, 1, 1, 0, 0, a)});
		Polygon3d(ds, {at(-1, -1, -1, 0, 64, b), at(-1, -1, 1, 64, 64, b), at(-1, 1, 1, 64, 0, a), at(-1, 1, -1, 0, 0, a)});
		Polygon3d(ds, {at(-1, 1, 1, 0, 64, b), at(1, 1, 1, 64, 64, b), at(1, 1, -1, 64, 0, b), at(-1, 1, -1, 0, 0, b)});
	}

	constexpr u32 kDirect = 7u << 26, kSize64 = 3u << 20 | 3u << 23, kRepeat = 3u << 16;

	// The textures and the 2D's tiles: what a scene is drawn with
	void Load(Console& ds)
	{
		ds.Write8(0x04000240, 0x80); // bank A to the processor
		for (int y = 0; y < 64; y++)
			for (int x = 0; x < 64; x++)
			{
				// stone tiles with a seam, and then the same with holes
				const bool seam = x % 16 == 0 || y % 16 == 0;
				const int shade = seam ? 8 : 20 + ((x / 16 + y / 16) & 1) * 8 + ((x * 7 + y * 13) % 4);
				const u16 colour = (u16)(shade | (shade * 3 / 4) << 5 | (shade / 2) << 10);
				ds.Write16(0x06800000 + (y * 64 + x) * 2, colour | 0x8000);
				const int dx = x - 32, dy = y - 32;
				ds.Write16(0x06802000 + (y * 64 + x) * 2, (u16)((x / 2) | (31 - y / 2) << 5 | 12 << 10 | (dx * dx + dy * dy < 900 ? 0x8000 : 0)));
			}
		ds.Write8(0x04000240, 0x83); // to the 3D's textures
		ds.Write8(0x04000241, 0x81); // bank B to the first engine's backgrounds
		ds.Write8(0x04000242, 0x84); // bank C to the second's
		for (u32 engine = 0; engine < 2; engine++)
		{
			const u32 memory = 0x06000000 + engine * 0x200000, palette = 0x05000000 + engine * 0x400;
			ds.Write16(palette, 0x2C63);
			ds.Write16(palette + 2, 0x03FF);
			ds.Write16(palette + 4, 0x7C1F);
			for (int line = 0; line < 8; line++)
			{
				ds.Write32(memory + 0x20 + line * 4, line & 1 ? 0x11111111 : 0x12121212); // tile 1
				ds.Write32(memory + 0x40 + line * 4, line < 4 ? 0x00002222 : 0x22220000); // tile 2
			}
			for (int y = 0; y < 32; y++)
				for (int x = 0; x < 32; x++)
				{
					const bool bar = engine ? (x + y) % 3 == 0 : y == 1 || y == 22 || (x > 26 && y > 3 && y < 8);
					ds.Write16(memory + 0x4000 + (y * 32 + x) * 2, bar ? (y & 1 ? 1 : 2) : 0);
				}
		}
		// BG0 the 3D on the first engine, BG1 the tiles over it; the tiles alone on the second
		ds.Write16(0x04000008, 1);
		ds.Write16(0x0400000A, 8 << 8);
		ds.Write16(0x0400100A, 8 << 8);
		ds.Write32(0x04000000, 1 << 16 | 0x100 | 0x200 | 8);
		ds.Write32(0x04001000, 1 << 16 | 0x200);
	}

	struct Look
	{
		u32 control = 1 | 1 << 2 | 1 << 3; // textures, the alpha test, blending
		bool shadow = false, wBuffer = false;
		int clearAlpha = 31;
	};

	void Scene(Console& ds, const Look& look, double turn = 0.6)
	{
		ds.Write32(0x04000060, look.control);
		ds.Write16(0x04000340, 1);
		ds.Write32(0x04000350, (u32)look.clearAlpha << 16 | 63u << 24 | (look.control & 0x80 ? 0x8000 : 0) | 12 << 10 | 9 << 5 | 6);
		ds.Write16(0x04000354, 0x7FFF);
		ds.Write32(0x04000358, 31 << 16 | 20 << 10 | 18 << 5 | 16); // the fog's colour
		ds.Write16(0x0400035C, 0x6000);
		for (int i = 0; i < 8; i++)
			ds.Write16(0x04000330 + i * 2, (u16)(i * 3 | (31 - i * 3) << 5));
		for (int i = 0; i < 32; i++)
		{
			ds.Write8(0x04000360 + i, (u8)(i * 4));
			ds.Write16(0x04000380 + i * 2, (u16)(i < 12 ? 6 | 4 << 5 | 14 << 10 : i < 24 ? 16 | 12 << 5 | 28 << 10 : 31 | 28 << 5 | 31 << 10));
		}
		ds.Gx(kViewport, {0 | 0 << 8 | 255u << 16 | 191u << 24});
		// a perspective of 60 degrees, 0.25 to 32
		const double f = 1.0 / std::tan(0.5236), near = 0.25, far = 32;
		ds.Gx(kMatrixMode, {0});
		ds.Gx(kMatrixLoad, {Fixed(f * 0.75), 0, 0, 0, 0, Fixed(f), 0, 0, 0, 0, Fixed((far + near) / (near - far)), Fixed(-1), 0, 0, Fixed(2 * far * near / (near - far)), 0});
		ds.Gx(kMatrixMode, {2});
		ds.Gx(kMatrixIdentity, {0});
		ds.Gx(kTranslate, {0, Fixed(-0.35), Fixed(-3.2)});

		const u32 fog = 1 << 15;
		// the floor, its texture repeated
		ds.Gx(kTexture, {kDirect | kSize64 | kRepeat | 0});
		ds.Gx(kAttributes, {Attributes(0, 31, 1, fog)});
		Polygon3d(ds, {{-6, -1, 2, 0, 0}, {6, -1, 2, 192, 0}, {6, -1, -3, 192, 80, 0x5EF7}, {-6, -1, -3, 0, 80, 0x5EF7}});
		// boxes: lit by their corners, toon shaded, and plain
		ds.Gx(kAttributes, {Attributes(0, 31, 9, fog)});
		Box(ds, -1.4, -0.4, -0.6, 0.55, turn, 0x56B5, 0x7FFF);
		ds.Gx(kTexture, {0});
		ds.Gx(kAttributes, {Attributes(2, 31, 17, fog)});
		Box(ds, 0.2, -0.3, -1.6, 0.6, turn + 0.5, 0x0008, 0x001F);
		ds.Gx(kAttributes, {Attributes(0, 31, 25, fog)});
		Box(ds, 1.6, -0.5, -0.4, 0.45, -turn, 0x001F, 0x7FE0);
		// a disc cut out by its texture, a line, and a sliver
		ds.Gx(kTexture, {kDirect | kSize64 | 0x2000 / 8});
		ds.Gx(kAttributes, {Attributes(0, 31, 33)});
		Polygon3d(ds, {{-0.7, 0.2, 0.2, 0, 64}, {0.3, 0.2, 0.2, 64, 64}, {0.3, 1.2, 0.2, 64, 0}, {-0.7, 1.2, 0.2, 0, 0}});
		ds.Gx(kTexture, {0});
		ds.Gx(kAttributes, {Attributes(0, 31, 41)});
		Polygon3d(ds, {{-2, 1.0, 0, 0, 0, 0x03FF}, {-0.9, 1.5, 0, 0, 0, 0x03FF}, {-0.9, 1.5, 0, 0, 0, 0x03FF}});
		Polygon3d(ds, {{1.2, -1, -1, 0, 0, 0x7C1F}, {1.206, -1, -1, 0, 0, 0x7C1F}, {1.206, 1.6, -1, 0, 0, 0x7C1F}, {1.2, 1.6, -1, 0, 0, 0x7C1F}});
		if (look.shadow)
		{
			// a shadow's volume, then the shadow
			auto volume = [&ds](int id, int alpha) {
				ds.Gx(kAttributes, {(3u << 4) | (u32)alpha << 16 | (u32)id << 24 | (id ? 0x80u : 0x40u)});
				const double x0 = -0.6, x1 = 0.9, z0 = 0.9, z1 = -0.2, y0 = -1.3, y1 = -0.8;
				Polygon3d(ds, {{x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0}});
				Polygon3d(ds, {{x1, y0, z1}, {x0, y0, z1}, {x0, y1, z1}, {x1, y1, z1}});
				Polygon3d(ds, {{x0, y1, z0}, {x1, y1, z0}, {x1, y1, z1}, {x0, y1, z1}});
				Polygon3d(ds, {{x0, y0, z1}, {x1, y0, z1}, {x1, y0, z0}, {x0, y0, z0}});
				Polygon3d(ds, {{x1, y0, z0}, {x1, y0, z1}, {x1, y1, z1}, {x1, y1, z0}});
				Polygon3d(ds, {{x0, y0, z1}, {x0, y0, z0}, {x0, y1, z0}, {x0, y1, z1}});
			};
			ds.Gx(kColour, {0});
			volume(0, 12);
			volume(50, 12);
		}
		// glass, over all of it and over itself
		ds.Gx(kAttributes, {Attributes(0, 14, 5)});
		Polygon3d(ds, {{0.7, -0.6, 0.6, 0, 0, 0x7E10}, {2.0, -0.6, 0.6, 0, 0, 0x7E10}, {2.0, 0.6, 0.6, 0, 0, 0x7FFF}, {0.7, 0.6, 0.6, 0, 0, 0x7FFF}});
		ds.Gx(kAttributes, {Attributes(0, 10, 6)});
		Polygon3d(ds, {{1.3, -0.2, 0.7, 0, 0, 0x03E0}, {2.2, -0.1, 0.7, 0, 0, 0x03E0}, {1.6, 0.9, 0.7, 0, 0, 0x03E0}});
		ds.Gx(kSwap, {look.wBuffer ? 2u : 0u});
		ds.m_queued = 0;
		ds.Frame();
		ds.Frame();
		ds.Frame();
	}

	Picture Shrunk(const Picture& large)
	{
		const int by = large.width / 256;
		Picture small{256, 192, std::vector<u32>(256 * 192)};
		for (int y = 0; y < 192; y++)
			for (int x = 0; x < 256; x++)
			{
				u32 sum[3]{};
				for (int j = 0; j < by; j++)
					for (int i = 0; i < by; i++)
						for (int c = 0; c < 3; c++)
							sum[c] += (large.pixels[(size_t)(y * by + j) * large.width + x * by + i] >> (c * 8)) & 0xFF;
				u32 pixel = 0xFF000000;
				for (int c = 0; c < 3; c++)
					pixel |= sum[c] / (by * by) << (c * 8);
				small.pixels[y * 256 + x] = pixel;
			}
		return small;
	}

	int Apart(u32 a, u32 b)
	{
		int most = 0;
		for (int c = 0; c < 3; c++)
			most = std::max(most, std::abs((int)((a >> (c * 8)) & 0xFF) - (int)((b >> (c * 8)) & 0xFF)));
		return most;
	}

	// How much of a picture is far from another, away from the edges of what is in it: within a pixel, the
	// other has nothing like it
	double Far(const Picture& a, const Picture& b, int margin)
	{
		int count = 0;
		for (int y = 0; y < 192; y++)
			for (int x = 0; x < 256; x++)
			{
				int nearest = 255;
				for (int j = std::max(0, y - 1); j <= std::min(191, y + 1); j++)
					for (int i = std::max(0, x - 1); i <= std::min(255, x + 1); i++)
						nearest = std::min(nearest, Apart(a.pixels[y * 256 + x], b.pixels[j * 256 + i]));
				count += nearest > margin;
			}
		return 100.0 * count / (256 * 192);
	}

	// How many of the squares of a larger picture are not of one colour: what it shows beyond the DS's pixels
	double Finer(const Picture& large)
	{
		const int by = large.width / 256;
		int count = 0;
		for (int y = 0; y < 192; y++)
			for (int x = 0; x < 256; x++)
			{
				const u32 first = large.pixels[(size_t)(y * by) * large.width + x * by];
				bool same = true;
				for (int j = 0; j < by; j++)
					for (int i = 0; i < by; i++)
						same &= large.pixels[(size_t)(y * by + j) * large.width + x * by + i] == first;
				count += !same;
			}
		return 100.0 * count / (256 * 192);
	}

	constexpr double kEdges = 2.5;

	std::string Percent(double value)
	{
		char text[32];
		std::snprintf(text, sizeof(text), "%.2f%%", value);
		return text;
	}
}

// melonDS's side of the computer: only what a DS without a card, a network or a sound card asks for
namespace melonDS::Platform
{
	struct Semaphore
	{
		std::mutex mutex;
		std::condition_variable changed;
		int count = 0;
	};
	struct Thread
	{
		std::thread thread;
	};
	struct Mutex
	{
		std::mutex mutex;
	};
	void SignalStop(StopReason, void*) {}
	std::string GetLocalFilePath(const std::string& name) { return name; }
	FileHandle* OpenFile(const std::string&, FileMode) { return nullptr; }
	FileHandle* OpenLocalFile(const std::string&, FileMode) { return nullptr; }
	bool FileExists(const std::string&) { return false; }
	bool LocalFileExists(const std::string&) { return false; }
	bool CheckFileWritable(const std::string&) { return false; }
	bool CheckLocalFileWritable(const std::string&) { return false; }
	bool CloseFile(FileHandle*) { return true; }
	bool IsEndOfFile(FileHandle*) { return true; }
	bool FileReadLine(char*, int, FileHandle*) { return false; }
	u64 FilePosition(FileHandle*) { return 0; }
	bool FileSeek(FileHandle*, s64, FileSeekOrigin) { return false; }
	void FileRewind(FileHandle*) {}
	u64 FileRead(void*, u64, u64, FileHandle*) { return 0; }
	bool FileFlush(FileHandle*) { return true; }
	u64 FileWrite(const void*, u64, u64, FileHandle*) { return 0; }
	u64 FileWriteFormatted(FileHandle*, const char*, ...) { return 0; }
	u64 FileLength(FileHandle*) { return 0; }
	void Log(LogLevel, const char*, ...) {}
	Thread* Thread_Create(std::function<void()> run) { return new Thread{std::thread(std::move(run))}; }
	void Thread_Free(Thread* thread) { delete thread; }
	void Thread_Wait(Thread* thread) { thread->thread.join(); }
	Semaphore* Semaphore_Create() { return new Semaphore; }
	void Semaphore_Free(Semaphore* s) { delete s; }
	void Semaphore_Reset(Semaphore* s)
	{
		std::lock_guard lock(s->mutex);
		s->count = 0;
	}
	void Semaphore_Wait(Semaphore* s)
	{
		std::unique_lock lock(s->mutex);
		s->changed.wait(lock, [s] { return s->count > 0; });
		s->count--;
	}
	bool Semaphore_TryWait(Semaphore* s, int)
	{
		std::lock_guard lock(s->mutex);
		return s->count > 0 && s->count--;
	}
	void Semaphore_Post(Semaphore* s, int count)
	{
		{
			std::lock_guard lock(s->mutex);
			s->count += count;
		}
		s->changed.notify_all();
	}
	Mutex* Mutex_Create() { return new Mutex; }
	void Mutex_Free(Mutex* m) { delete m; }
	void Mutex_Lock(Mutex* m) { m->mutex.lock(); }
	void Mutex_Unlock(Mutex* m) { m->mutex.unlock(); }
	bool Mutex_TryLock(Mutex* m) { return m->mutex.try_lock(); }
	void Sleep(u64) {}
	u64 GetMSCount() { return 0; }
	u64 GetUSCount() { return 0; }
	void WriteNDSSave(const u8*, u32, u32, u32, void*) {}
	void WriteGBASave(const u8*, u32, u32, u32, void*) {}
	void WriteFirmware(const Firmware&, u32, u32, void*) {}
	void WriteDateTime(int, int, int, int, int, int, void*) {}
	void MP_Begin(void*) {}
	void MP_End(void*) {}
	int MP_SendPacket(u8*, int, u64, void*) { return 0; }
	int MP_RecvPacket(u8*, u64*, void*) { return 0; }
	int MP_SendCmd(u8*, int, u64, void*) { return 0; }
	int MP_SendReply(u8*, int, u64, u16, void*) { return 0; }
	int MP_SendAck(u8*, int, u64, void*) { return 0; }
	int MP_RecvHostPacket(u8*, u64*, void*) { return 0; }
	u16 MP_RecvReplies(u8*, u64, u16, void*) { return 0; }
	int Net_SendPacket(u8*, int, void*) { return 0; }
	int Net_RecvPacket(u8*, void*) { return 0; }
	void Camera_Start(int, void*) {}
	void Camera_Stop(int, void*) {}
	void Camera_CaptureFrame(int, u32*, int, int, bool, void*) {}
	void Mic_Start(void*) {}
	void Mic_Stop(void*) {}
	int Mic_ReadInput(s16*, int, void*) { return 0; }
	AACDecoder* AAC_Init() { return nullptr; }
	void AAC_DeInit(AACDecoder*) {}
	bool AAC_Configure(AACDecoder*, int, int) { return false; }
	bool AAC_DecodeFrame(AACDecoder*, const void*, int, void*, int) { return false; }
	bool Addon_KeyDown(KeyType, void*) { return false; }
	void Addon_RumbleStart(u32, void*) {}
	void Addon_RumbleStop(void*) {}
	float Addon_MotionQuery(MotionQueryType, void*) { return 0; }
	DynamicLibrary* DynamicLibrary_Load(const char*) { return nullptr; }
	void DynamicLibrary_Unload(DynamicLibrary*) {}
	void* DynamicLibrary_LoadFunction(DynamicLibrary*, const char*) { return nullptr; }
}

// A scene as full as the DS can hold, turning: how long a frame takes. Each size's time is the whole frame's,
// the emulation's with it
void Bench()
{
	for (const int scale : {1, 2, 3, 4})
		for (const int threads : {0, 2, 4})
		{
			if (scale == 1 && threads)
				continue;
			Console ds(scale, threads);
			Load(ds);
			ds.Write32(0x04000060, 1 | 1 << 2 | 1 << 3 | 1 << 5 | 1 << 7 | 3 << 8);
			ds.Write32(0x04000350, 31u << 16 | 63u << 24);
			ds.Write16(0x04000354, 0x7FFF);
			ds.Gx(kViewport, {0 | 0 << 8 | 255u << 16 | 191u << 24});
			const double f = 1.0 / std::tan(0.5236), near = 0.25, far = 32;
			ds.Gx(kMatrixMode, {0});
			ds.Gx(kMatrixLoad, {Fixed(f * 0.75), 0, 0, 0, 0, Fixed(f), 0, 0, 0, 0, Fixed((far + near) / (near - far)), Fixed(-1), 0, 0, Fixed(2 * far * near / (near - far)), 0});
			ds.Gx(kMatrixMode, {2});
			ds.Gx(kMatrixIdentity, {0});
			ds.Gx(kTranslate, {0, 0, Fixed(-3.4)});
			ds.Gx(kTexture, {kDirect | kSize64 | kRepeat | 0});
			// four walls over the whole screen, one before the other, then hundreds of boxes
			for (int i = 0; i < 4; i++)
			{
				ds.Gx(kAttributes, {Attributes(0, i == 3 ? 16 : 31, 1 + i, 1 << 15)});
				const double z = -2 + i * 0.5;
				Polygon3d(ds, {{-5, -4, z, 0, 0}, {5, -4, z, 512, 0}, {5, 4, z, 512, 400}, {-5, 4, z, 0, 400}});
			}
			for (int i = 0; i < 260; i++)
			{
				ds.Gx(kAttributes, {Attributes(0, 31, 8 + i % 40, 1 << 15)});
				Box(ds, -1.8 + i % 20 * 0.19, -1.3 + i / 20 * 0.2, 0.2 + i % 7 * 0.1, 0.09, i * 0.3, 0x56B5, 0x7FFF);
			}
			ds.Gx(kSwap, {0});
			ds.Frame(), ds.Frame(), ds.Frame();
			const int polygons = (int)ds.nds->GPU.GPU3D.RenderNumPolygons;
			const auto start = std::chrono::steady_clock::now();
			constexpr int kFrames = 60;
			for (int i = 0; i < kFrames; i++)
			{
				ds.nds->GPU.GPU3D.RenderFogOffset = 1; // no frame the same as the last
				ds.Write16(0x0400035C, (u16)(0x6000 + i % 2));
				ds.Frame();
				if (ds.scaled)
					ds.scaled->Screen(0);
			}
			const double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / kFrames;
			std::printf("%dx, %d threads: %.2f ms a frame (%d polygons)\n", scale, threads, took, polygons);
			if (threads == 4)
				Keep(ds.Screen(0), "full-" + std::to_string(scale) + "x");
		}
}

int main(int argc, char** argv)
{
	if (std::getenv("BENCH"))
	{
		if (argc > 1)
			s_folder = argv[1];
		Bench();
		return 0;
	}
	if (argc > 1)
		s_folder = argv[1], std::filesystem::create_directories(s_folder);

	struct Named
	{
		const char* name;
		Look look;
	};
	const Look plain, marked{1 | 1 << 2 | 1 << 3 | 1 << 5}, fogged{1 | 1 << 2 | 1 << 3 | 1 << 7 | 3 << 8}, lit{1 | 1 << 1 | 1 << 2 | 1 << 3},
		shadowed{1 | 1 << 2 | 1 << 3, true}, byW{1 | 1 << 2 | 1 << 3, true, true}, clear{1 | 1 << 2 | 1 << 3, false, false, 0};
	for (const Named& scene : {Named{"plain", plain}, {"edges", marked}, {"fog", fogged}, {"highlight", lit}, {"shadow", shadowed}, {"w", byW}, {"over-2d", clear}})
	{
		Console own(1, 0);
		Load(own);
		Scene(own, scene.look);
		const Picture ds = own.Screen(0), second = own.Screen(1);
		Keep(ds, std::string(scene.name) + "-1x");
		for (int scale = 2; scale <= ps5melonds::kScaleMax; scale++)
		{
			Console larger(scale, 3);
			Load(larger);
			Scene(larger, scene.look);
			const Picture picture = larger.Screen(0), small = Shrunk(picture);
			Keep(picture, std::string(scene.name) + "-" + std::to_string(scale) + "x");
			const double far = Far(small, ds, 40), missing = Far(ds, small, 40);
			// all of it along edges: a finer one shrinks to a blend where the DS has a step. The marked
			// edges are thinner than the DS's own by design
			const double allowed = scene.look.control & (1 << 5) ? 4.0 : kEdges;
			Check(far < allowed && missing < allowed, std::string(scene.name) + " at " + std::to_string(scale) + "x is the DS's picture, larger (" + Percent(far) + ", " +
					Percent(missing) + " unlike it)");
			Check(Finer(picture) > 5.0, std::string(scene.name) + " at " + std::to_string(scale) + "x shows more than the DS does (" + Percent(Finer(picture)) + " of its pixels)");
			Check(Shrunk(larger.Screen(1)).pixels == second.pixels && Finer(larger.Screen(1)) == 0.0, std::string(scene.name) + " at " + std::to_string(scale) + "x leaves the 2D as it is");
		}
	}

	{
		// what the comparison is worth: a shadow alone is told
		Console with(1, 0), without(1, 0);
		Load(with), Load(without);
		Scene(with, shadowed), Scene(without, plain);
		const double far = Far(with.Screen(0), without.Screen(0), 40);
		Check(far > kEdges, "a scene without its shadow is told from the same with it (" + Percent(far) + ")");
	}

	{
		// the same with no thread of its own as with many
		Picture first;
		for (const int threads : {0, 1, 7})
		{
			Console ds(3, threads);
			Load(ds);
			Scene(ds, shadowed);
			const Picture picture = ds.Screen(0);
			if (threads == 0)
				first = picture;
			else
				Check(picture.pixels == first.pixels, "the same picture with " + std::to_string(threads) + " threads as with none");
		}
	}

	{
		// a save state made, the scene changed, the state loaded: the picture is the state's again
		Console ds(2, 2);
		Load(ds);
		Scene(ds, plain, 0.6);
		const Picture before = ds.Screen(0);
		ds.scaled->Settle();
		Savestate state;
		ds.nds->DoSavestate(&state);
		Scene(ds, plain, 1.4);
		const Picture between = ds.Screen(0);
		ds.scaled->Settle();
		Savestate again(state.Buffer(), state.Length(), false);
		Check(ds.nds->DoSavestate(&again), "the save state loads");
		ds.scaled->Reload(ds.nds->GPU);
		ds.Frame();
		Check(between.pixels != before.pixels && ds.Screen(0).pixels == before.pixels, "a save state's first frame is its own picture");
	}

	{
		// another resolution while the game runs, as the in-game menu gives it: larger, and the DS's own again
		Console always(3, 2), ds(1, 0), own(1, 0);
		for (Console* console : {&always, &ds, &own})
			Load(*console), Scene(*console, plain, 0.6);
		ds.nds->GPU.SetRenderer3D(std::make_unique<ps5melonds::ScaledRenderer>(3, 2));
		ds.scaled = static_cast<ps5melonds::ScaledRenderer*>(&ds.nds->GetRenderer3D());
		ds.scaled->Reload(ds.nds->GPU);
		always.Frame(), ds.Frame();
		Check(ds.Screen(0).pixels == always.Screen(0).pixels, "the resolution changed in a game shows at once");
		ds.nds->GPU.SetRenderer3D(std::make_unique<SoftRenderer>());
		ds.scaled = nullptr;
		ds.nds->GPU.GPU3D.RenderFrameIdentical = false; // the still scene drawn again, into its own buffers
		ds.nds->GetRenderer3D().RenderFrame(ds.nds->GPU);
		static_cast<SoftRenderer&>(ds.nds->GetRenderer3D()).SetThreaded(true, ds.nds->GPU);
		ds.Frame(), ds.Frame(), own.Frame(), own.Frame();
		Check(ds.Screen(0).pixels == own.Screen(0).pixels, "and back at 1x it is melonDS's picture");
	}

	{
		// 3D on both screens, as games do it: each frame's 3D on one screen and into video memory, the other
		// screen showing the capture of the frame before
		Console ds(3, 3);
		Load(ds);
		Scene(ds, plain);
		double least[2] = {100, 100};
		for (int frame = 0; frame < 12; frame++)
		{
			const bool odd = frame & 1;
			// the bank written this frame is the processor's; the other is shown by the second engine
			ds.Write8(0x04000242, odd ? 0x84 : 0x80); // C, the second engine's background
			ds.Write8(0x04000243, odd ? 0x80 : 0x84); // D, its sprites
			ds.Write16(0x04000304, odd ? 0x820F : 0x020F);
			ds.Write32(0x04000064, 1u << 31 | 3u << 20 | (odd ? 3u : 2u) << 16);
			// the second engine: a bitmap of 256 x 256 in 15 bits from the one bank, or twelve sprites of
			// 64 x 64 from the other, cut from a bitmap 256 wide
			ds.Write32(0x04001000, 1 << 16 | 3 | (odd ? 0x800 : 0x1000) | 1 << 5);
			for (u32 i = 0; i < 128; i++)
			{
				const u32 x = i % 4 * 64, y = i / 4 * 64;
				ds.Write16(0x07000400 + i * 8, i < 12 ? (u16)(y | 3 << 10) : (u16)(1 << 9));
				ds.Write16(0x07000402 + i * 8, (u16)(x | 3 << 14));
				ds.Write16(0x07000404 + i * 8, (u16)((y / 8 * 32 + x / 8) | 15 << 12));
			}
			ds.Write16(0x0400100E, 1 << 7 | 1 << 2 | 1 << 14);
			ds.Write16(0x04001030, 0x100);
			ds.Write16(0x04001032, 0);
			ds.Write16(0x04001034, 0);
			ds.Write16(0x04001036, 0x100);
			ds.Write32(0x04001038, 0);
			ds.Write32(0x0400103C, 0);
			ds.Frame();
			if (frame >= 4)
				for (int screen = 0; screen < 2; screen++)
				{
					least[screen] = std::min(least[screen], Finer(ds.Screen(screen)));
					Keep(ds.Screen(screen), "both-" + std::to_string(frame) + (screen ? "-bottom" : "-top"));
				}
		}
		Check(least[0] > 5.0 && least[1] > 5.0, "3D on both screens is fine on both, every frame (" + Percent(least[0]) + ", " + Percent(least[1]) + ")");
	}

	std::printf("%d failed\n", s_failed);
	return s_failed != 0;
}
