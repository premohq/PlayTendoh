#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# GameCube and Wii games in the app's own process (port/retro/porpoise_core.cpp, over the loader in port/ps5), with a
# core file of the test's own in Porpoise's place. Needs clang-18, lld-18 and binutils on x86-64 Linux.
# Prints PASS lines; exits 1 on a failure.
set -euo pipefail
root=$(cd "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cxx=${CXX:-clang++-18}
core() {
    local name=$1
    shift
    "$cxx" -std=c++20 -O1 -fPIC -fvisibility=hidden -fno-stack-protector -U_FORTIFY_SOURCE -Wall -Wextra -I"$root/port" "$@" \
        -c "$root/tools/tests/core/toy-porpoise.cpp" -o "$work/$name.o"
    ld.lld-18 -shared -m elf_x86_64_fbsd -z max-page-size=0x4000 -z now --no-undefined-version -T "$root/tools/core/ps5-core.ld" \
        "$work/runtime.o" "$work/$name.o" -o "$work/$name.so"
}
"$cxx" -std=c++20 -O1 -fPIC -fno-stack-protector -U_FORTIFY_SOURCE -Wall -Wextra -c "$root/tools/core/core_runtime.cpp" -o "$work/runtime.o"
core one -DTOY_AHEAD=0
core ahead -DTOY_AHEAD=1
core before -DTOY_AHEAD=0 -DTOY_BEFORE=1
echo "not a core, only words that go on for longer than an ELF file's header does, which is sixty-four bytes" > "$work/words.so"
python3 -B "$root/tools/core-imports.py" --list "$work/imports.txt" add "$work/one.so" > /dev/null
python3 -B "$root/tools/core-imports.py" --list "$work/imports.txt" generate "$work/imports.cpp"
"$cxx" -std=c++20 -g -fPIC -pthread -Wall -Wextra -Wno-deprecated-declarations -DFMT_HEADER_ONLY -DPS5CEMU_DATA="\"$work/data\"" \
    -I"$root/port" -I"$root/port/ps5" -I"${ECAM_RAPIDJSON_INCLUDE:-$root/.deps/rapidjson/include}" \
    -I"${ECAM_LIBRETRO_INCLUDE:-$root/.deps/libretro/libretro-common/include}" \
    "$root/tools/tests/test-porpoise-core.cpp" "$root/port/retro/porpoise_core.cpp" "$root/port/retro/launch.cpp" \
    "$root/port/retro/library.cpp" "$root/port/frontend/settings.cpp" "$root/port/app/catalog.cpp" "$root/port/libretro/cores.cpp" \
    "$root/port/ps5/core_play.cpp" "$root/port/ps5/core_loader.cpp" "$root/port/ps5/core_threads.cpp" "$work/imports.cpp" -ldl -o "$work/test"
"$work/test" "$work"
