#!/usr/bin/env bash
# The DS's 3D drawn larger than the DS draws it (port/melonds/render3d.h), against melonDS's own renderer:
# builds melonDS's core for this computer in build/tests/ds-3d, then test-ds-3d.cpp with it.
# python3 -B tools/deps.py fetch melonds first.
#   tools/tests/test-ds-3d.sh [FOLDER]   FOLDER: keep the pictures there
set -euo pipefail
cd "$(dirname "$0")/../.."
melonds=${MELONDS:-$PWD/.deps/melonDS}
build=${BUILD:-$PWD/build/tests/ds-3d}
mkdir -p "$build/frontend"
cat > "$build/frontend/CMakeLists.txt" <<CMAKE
add_executable(test-ds-3d "$PWD/tools/tests/test-ds-3d.cpp" "$PWD/port/melonds/render3d.cpp")
target_include_directories(test-ds-3d PRIVATE "$PWD/port")
target_link_libraries(test-ds-3d PRIVATE core)
CMAKE
# the patch that takes a frontend from outside its tree, on a checkout that has none yet
if ! grep -q MELONDS_EXTERNAL_FRONTEND "$melonds/CMakeLists.txt"; then
    rm -rf "$build/melonDS"
    cp -r "$melonds" "$build/melonDS"
    melonds=$build/melonDS
    patch -s -p1 -d "$melonds" < patches/melonds/0001-*.patch
fi
cmake -S "$melonds" -B "$build/out" -G Ninja -Wno-dev -DCMAKE_BUILD_TYPE=Release -DBUILD_QT_SDL=OFF -DENABLE_OGLRENDERER=OFF \
    -DENABLE_JIT=OFF -DENABLE_GDBSTUB=OFF -DENABLE_LTO_RELEASE=OFF -DMELONDS_EXTERNAL_FRONTEND="$build/frontend" >"$build/configure.log" ||
    { cat "$build/configure.log"; exit 1; }
cmake --build "$build/out" --target test-ds-3d >"$build/build.log" || { tail -60 "$build/build.log"; exit 1; }
"$(find "$build/out" -name test-ds-3d -type f | head -1)" "$@"
