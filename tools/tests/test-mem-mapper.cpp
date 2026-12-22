// SPDX-License-Identifier: GPL-3.0-or-later
// port/cemu/MemMapperPS5.cpp on a PC, with a kernel of the test's own over mmap: Cemu's guest memory
// committed, freed and given back between games (tools/tests/test-mem-mapper.sh)
#include "util/MemMapper/MemMapper.h"
#include "ps5/kernel.h"
#include "ps5/log.h"
#include "ps5/notify.h"
#include "app/lang.h"

#include <sys/mman.h>

#include <cstdio>
#include <map>

size_t PS5Cemu_MemMapperTrim();
void PS5Cemu_MemMapperUsage(size_t& committed, size_t& jit);

namespace
{
	int s_failures = 0;
	std::map<off_t, size_t> s_direct; // direct memory in use
	off_t s_next = 0;
	int s_reservedAgain = 0;

	size_t InUse()
	{
		size_t all = 0;
		for (const auto& [start, size] : s_direct)
			all += size;
		return all;
	}
	void Check(bool ok, const char* what)
	{
		std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
		s_failures += !ok;
	}
	// whether anything is mapped there still, reserved or not
	bool Taken(void* address)
	{
		void* const got = mmap(address, 0x4000, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
		if (got == MAP_FAILED)
			return true;
		munmap(got, 0x4000);
		return false;
	}
}

extern "C"
{
	int32_t sceKernelReserveVirtualRange(void** address, size_t length, int flags, size_t)
	{
		void* const got = mmap(*address, length, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | (flags & ps5::kMapFixed ? MAP_FIXED : 0), -1, 0);
		s_reservedAgain += (flags & ps5::kMapFixed) != 0;
		*address = got;
		return got == MAP_FAILED ? -1 : 0;
	}
	int32_t sceKernelAllocateDirectMemory(off_t, off_t, size_t length, size_t, int, off_t* physical)
	{
		*physical = s_next;
		s_direct[s_next] = length;
		s_next += (off_t)length;
		return 0;
	}
	int32_t sceKernelMapDirectMemory(void** address, size_t length, int protection, int, off_t, size_t)
	{
		return mmap(*address, length, protection & 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == *address ? 0 : -1;
	}
	int32_t sceKernelReleaseDirectMemory(off_t start, size_t length)
	{
		const auto it = s_direct.find(start);
		if (it == s_direct.end() || it->second != length)
			return s_failures++, std::printf("FAIL released what was not allocated\n"), -1;
		s_direct.erase(it);
		return 0;
	}
	size_t sceKernelGetDirectMemorySize() { return 12ull << 30; }
	int32_t sceKernelAvailableDirectMemorySize(off_t, off_t, size_t, off_t*, size_t* size) { return *size = 0, 0; }
	int32_t sceKernelMunmap(void* address, size_t length) { return munmap(address, length); }
	int32_t sceKernelMprotect(const void* address, size_t length, int protection) { return mprotect(const_cast<void*>(address), length, protection & 3); }
	int32_t sceKernelJitCreateSharedMemory(const char*, size_t, int, int*) { return -1; }
	int32_t sceKernelJitMapSharedMemory(int, int, void**) { return -1; }
	void* ps5_exec_allocate(size_t, uintptr_t) { return nullptr; }
	int ps5_exec_release(void*) { return -1; }
}
void ps5log::Write(std::string_view line) { std::printf("     %.*s\n", (int)line.size(), line.data()); }
void ps5log::FlushAll() {}
void ps5notify::Send(const std::string&) {}
const char* ps5lang::Tr(const char* text) { return text; }

int main()
{
	using enum MemMapper::PAGE_PERMISSION;
	constexpr size_t kMiB = 1 << 20;
	auto* const guest = static_cast<uint8*>(MemMapper::ReserveMemory(nullptr, 1024 * kMiB, P_NONE));
	Check(guest && InUse() == 0, "the guest's addresses are reserved, with no memory behind them");
	if (!guest)
		return 1;
	// as a title's: one range that stays for the session, two that go with the game, one of them larger than a commit's chunk
	uint8 *const kept = guest, *const code = guest + 64 * kMiB, *const main = guest + 256 * kMiB;
	auto start = [&] {
		return MemMapper::AllocateMemory(code, 16 * kMiB, P_RW, true) == code && MemMapper::AllocateMemory(main, 600 * kMiB, P_RW, true) == main;
	};
	Check(MemMapper::AllocateMemory(kept, 32 * kMiB, P_RW, true) == kept && start() && InUse() == 648 * kMiB, "a game's memory is committed");
	kept[5] = 1, code[7] = 2, main[600 * kMiB - 1] = 3;
	Check(PS5Cemu_MemMapperTrim() == 0 && kept[5] == 1 && code[7] == 2 && main[600 * kMiB - 1] == 3, "nothing in use is given back");

	MemMapper::FreeMemory(main, 100 * kMiB, true);
	Check(PS5Cemu_MemMapperTrim() == 0 && main[100 * kMiB] == 0, "nor a piece the game still has part of");
	MemMapper::FreeMemory(code, 16 * kMiB, true);
	MemMapper::FreeMemory(main, 600 * kMiB, true);
	const int before = s_reservedAgain;
	Check(PS5Cemu_MemMapperTrim() == 616 * kMiB && InUse() == 32 * kMiB && kept[5] == 1, "the game's memory is given back once it is freed, what stays kept");
	Check(s_reservedAgain - before == 4 && Taken(code) && Taken(main) && Taken(main + 599 * kMiB), "its addresses stay reserved");
	size_t committed = 0, jit = 0;
	PS5Cemu_MemMapperUsage(committed, jit);
	Check(committed == 32 * kMiB && PS5Cemu_MemMapperTrim() == 0, "and it is counted no more");
	Check(start() && InUse() == 648 * kMiB && code[7] == 0 && main[600 * kMiB - 1] == 0, "committed again, it is there, and zero");
	main[3] = 4;
	Check(main[3] == 4, "and written to");
	MemMapper::FreeReservation(guest, 1024 * kMiB);
	Check(InUse() == 0, "the reservation's end gives back the rest");
	return s_failures ? 1 : 0;
}
