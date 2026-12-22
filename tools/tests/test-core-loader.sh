#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# The loader of emulators as core files (port/ps5/core_loader.cpp, core_threads.cpp), the list of what they may
# import (tools/core-imports.py) and how they are linked (tools/core): core files of the test's own, linked as
# the PS5's are but for this PC's C and C++ runtime. Needs clang-18, lld-18 and binutils on x86-64 Linux.
# Prints PASS lines; exits 1 on a failure.
set -euo pipefail
root=$(cd "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cxx=${CXX:-clang++-18}

# core NAME DEFINES...: as a core is linked for the console, FreeBSD's ABI and tools/core/ps5-core.ld
core() {
    local name=$1 script=${script:-$root/tools/core/ps5-core.ld}
    shift
    "$cxx" -std=c++20 -O1 -fPIC -fno-stack-protector -U_FORTIFY_SOURCE -Wall -Wextra "$@" -c "$root/tools/tests/core/toy.cpp" -o "$work/$name.o"
    ld.lld-18 -shared -m elf_x86_64_fbsd -z max-page-size=0x4000 -z now --no-undefined-version -T "$script" \
        "$work/runtime.o" "$work/$name.o" -o "$work/$name.so"
}
"$cxx" -std=c++20 -O1 -fPIC -fno-stack-protector -U_FORTIFY_SOURCE -Wall -Wextra -c "$root/tools/core/core_runtime.cpp" -o "$work/runtime.o"
core one -DTOY_NUMBER=1
core two -DTOY_NUMBER=2
core missing -DTOY_NUMBER=3 -DTOY_MISSING
# a core not built with -femulated-tls: the console's script has no place for its thread-locals, so given one
sed -e 's/    dynamic PT_DYNAMIC/    tls PT_TLS FLAGS (4);\n&/' -e 's/^    \.data\.rel\.ro .*/    .tdata : { *(.tdata .tdata.*) } : data : tls\n&  : data/' \
    "$root/tools/core/ps5-core.ld" > "$work/tls.ld"
script=$work/tls.ld core tls -DTOY_NUMBER=4 -DTOY_TLS
head -c 9000 "$work/one.so" > "$work/short.so"
echo "not a core, only words that go on for longer than an ELF file's header does, which is sixty-four bytes" > "$work/words.so"

# the app's table, from the list these cores make; a core it was not made for is named
imports=("$root/tools/core-imports.py" --list "$work/imports.txt")
python3 -B "${imports[@]}" add "$work/one.so" "$work/two.so"
python3 -B "${imports[@]}" check "$work/one.so" "$work/two.so"
if python3 -B "${imports[@]}" check "$work/missing.so" 2> "$work/lacks.txt" || ! grep -q "toy_also_missing, toy_not_in_the_app" "$work/lacks.txt"; then
    echo "FAIL a core's imports the list lacks are named"
    exit 1
fi
echo "PASS a core's imports the list lacks are named"
python3 -B "${imports[@]}" generate "$work/imports.cpp"

# the list in the tree is whole: it reads, and is as the tool writes it
cp "$root/port/ps5/core_imports.txt" "$work/tree.txt"
python3 -B "$root/tools/core-imports.py" --list "$work/tree.txt" add "$work/one.so" > /dev/null
grep -v "toy_event" "$work/tree.txt" | cmp - "$root/port/ps5/core_imports.txt"
echo "PASS the app's own list has what a core needs to start"

"$cxx" -std=c++20 -g -fPIC -Wall -Wextra -I"$root/port" -I"$root/port/ps5" "$root/tools/tests/test-core-loader.cpp" \
    "$root/port/ps5/core_loader.cpp" "$root/port/ps5/core_threads.cpp" "$work/imports.cpp" -ldl -pthread -o "$work/test"
"$work/test" "$work"
