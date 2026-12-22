#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Cemu's memory on the PS5 (port/cemu/MemMapperPS5.cpp): committed for a game, given back after it.
# Needs a C++20 compiler and fmt's headers, on Linux; Cemu's own header is stood in for below.
# Prints PASS lines; exits 1 on a failure.
set -euo pipefail
root=$(cd "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/include/util/MemMapper"
# Cemu's src/util/MemMapper/MemMapper.h, and what its precompiled header gives it
cat > "$work/include/util/MemMapper/MemMapper.h" <<'CPP'
#pragma once
#include <cstdint>
#include <cstring>
#include <mutex>
#include <vector>
using uint8 = uint8_t;
using uint32 = uint32_t;
#define HAS_FLAG(flags, wanted) (((uint32)(flags) & (uint32)(wanted)) == (uint32)(wanted))
namespace MemMapper
{
	enum class PAGE_PERMISSION : uint32
	{
		P_READ = 1, P_WRITE = 2, P_EXECUTE = 4, P_NONE = 0, P_RW = 3, P_RWX = 7
	};
	size_t GetPageSize();
	void* ReserveMemory(void* baseAddr, size_t size, PAGE_PERMISSION permissionFlags);
	void FreeReservation(void* baseAddr, size_t size);
	void* AllocateMemory(void* baseAddr, size_t size, PAGE_PERMISSION permissionFlags, bool fromReservation = false);
	void FreeMemory(void* baseAddr, size_t size, bool fromReservation = false);
}
CPP
"${CXX:-c++}" -std=c++20 -g -Wall -Wextra -Wno-unused-parameter -DFMT_HEADER_ONLY -I"$work/include" -I"$root/port" ${FMT_INCLUDE:+-I"$FMT_INCLUDE"} \
    "$root/tools/tests/test-mem-mapper.cpp" "$root/port/cemu/MemMapperPS5.cpp" -o "$work/test"
"$work/test"
