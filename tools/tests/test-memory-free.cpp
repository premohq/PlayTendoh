// SPDX-License-Identifier: GPL-3.0-or-later
// port/ps5/memory_free.h's sum of the free pieces of direct memory, with a kernel of the test's own
#include "ps5/memory_free.h"

#include <cstdio>

namespace
{
	constexpr int64_t kMiB = 1 << 20;
	int s_failures = 0;

	struct Piece
	{
		int64_t start, size;
	};

	void Check(const char* what, const std::vector<Piece>& pieces, uint64_t free, uint64_t largest)
	{
		int asked = 0;
		ps5memory::Free sum;
		ps5memory::AddUp(0, 12 * 1024 * kMiB, [&](int64_t from, int64_t to, int64_t* at, size_t* size) {
			asked++;
			*size = 0;
			for (const Piece& piece : pieces)
			{
				const int64_t start = std::max(piece.start, from), end = std::min(piece.start + piece.size, to);
				if (end - start > (int64_t)*size)
					*at = start, *size = (size_t)(end - start);
			}
			return *size > 0; }, sum);
		const bool ok = sum.direct == free && sum.largest == largest && asked <= 1024;
		std::printf("%s %s: %llu MiB free, largest %llu MiB (%d asked)\n", ok ? "PASS" : "FAIL", what, (unsigned long long)sum.direct >> 20,
			(unsigned long long)sum.largest >> 20, asked);
		s_failures += !ok;
	}
}

// the console's, which Read asks and this test does not
extern "C" size_t sceKernelGetDirectMemorySize() { return 0; }
extern "C" int32_t sceKernelAvailableDirectMemorySize(off_t, off_t, size_t, off_t*, size_t*) { return -1; }
extern "C" int32_t sceKernelAvailableFlexibleMemorySize(size_t*) { return -1; }
void ps5log::Write(std::string_view) {}

int main()
{
	Check("nothing free", {}, 0, 0);
	Check("all of it free", {{0, 12 * 1024 * kMiB}}, 12 * 1024 * kMiB, 12 * 1024 * kMiB);
	Check("three pieces, and one too small to count", {{0, 64 * kMiB}, {1024 * kMiB, 900 * kMiB}, {3000 * kMiB, kMiB}, {12 * 1024 * kMiB - 200 * kMiB, 200 * kMiB}},
		1164 * kMiB, 900 * kMiB);
	std::vector<Piece> many;
	for (int64_t i = 0; i < 300; i++)
		many.push_back({i * 32 * kMiB, 4 * kMiB});
	Check("three hundred pieces", many, 1200 * kMiB, 4 * kMiB);
	return s_failures ? 1 : 0;
}
