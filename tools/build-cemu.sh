#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Configures and builds Cemu for the PS5 (build/cemu), with the port's host code from port/.
#
#   tools/build-cemu.sh              apply patches/cemu if needed, configure once, build and link
#                                    build/cemu/ps5cemu.elf (tools/link.sh; PS5CEMU_LINK_CHECK=1 links
#                                    a check without RADV)
#   tools/build-cemu.sh --reconfigure  start the CMake build directory over
#   tools/build-cemu.sh TARGET...    build only those targets
#
# Cemu itself stays at its pinned commit in .deps/Cemu; patches/cemu/*.patch are applied on a
# branch named ps5 (tools/cemu-patches.sh).

set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/env.sh"
cemu=$PS5CEMU_ROOT/.deps/Cemu
build=$PS5CEMU_BUILD/cemu

if [[ ${1:-} == --reconfigure ]]; then
    rm -rf "$build"
    shift
fi
# CMake reads the toolchain's flags (tools/ps5.cmake) only into a new cache: when that file
# changes, the build folder starts over
toolchain=$(sha1sum <"$PS5CEMU_TOOLCHAIN" | cut -c1-40)
if [[ -d $build && $(cat "$build/ps5-toolchain" 2>/dev/null) != "$toolchain" ]]; then
    echo "tools/ps5.cmake changed: $build starts over"
    rm -rf "$build"
fi

bash "$PS5CEMU_ROOT/tools/cemu-patches.sh" apply
bash "$PS5CEMU_ROOT/tools/reshade-patches.sh" apply # its effect compiler (port/cemu/ReShadeEffects.cpp)

# The reports' intake (docs/REPORTS.md, tools/log-intake): the project's, unless PLAYTENDEUX_REPORT_URL
# names another or is set empty (no reports: the app asks nothing and sends nothing)
report_url=${PLAYTENDEUX_REPORT_URL-https://playtendoh-reports.pixelnet321.workers.dev/v1/report}

options=(
    -DCMAKE_TOOLCHAIN_FILE="$PS5CEMU_TOOLCHAIN" -DCMAKE_BUILD_TYPE=Release
    -DCEMU_PS5=ON -DCEMU_PS5_PORT_DIR="$PS5CEMU_ROOT/port"
    -DPS5ECAM_STEAMGRIDDB_KEY="${PS5ECAM_STEAMGRIDDB_KEY:-}"
    # here, so a new address configures again rather than the one the cache kept
    -DPLAYTENDEUX_REPORT_URL="$report_url"
    # a debug build (make DEBUG=1, port/CMakeLists.txt): here too, so a change of it configures again
    -DPLAYTENDEUX_DEBUG="${PLAYTENDEUX_DEBUG:-OFF}"
    # a nightly (make's CHANNEL, the default for anything not made from a release's tag or Playtendeux): reports
    # from the first start, until the player says no in one
    -DPLAYTENDEUX_PRERELEASE="$([[ ${PLAYTENDEUX_CHANNEL:-nightly} == release ]] && echo OFF || echo ON)"
    # and its letter, on its watermark (make's PRERELEASE)
    -DPLAYTENDEUX_PRERELEASE_LETTER="${PLAYTENDEUX_PRERELEASE_LETTER:-}"
    -DENABLE_VCPKG=OFF -DENABLE_WXWIDGETS=OFF -DENABLE_OPENGL=OFF -DENABLE_METAL=OFF -DENABLE_VULKAN=ON
    -DENABLE_DISCORD_RPC=OFF -DENABLE_HIDAPI=OFF -DENABLE_SDL=OFF -DENABLE_LIBUSB=OFF -DENABLE_CUBEB=OFF
    -DALLOW_PORTABLE=OFF -DBoost_USE_STATIC_LIBS=ON -DBoost_ROOT="$PS5CEMU_SYSROOT"
    -DCMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE=OFF
)
# Azahar's core, melonDS's and the libretro cores, when their builds made them (port/CMakeLists.txt) and
# CORES takes them: one left out is named empty, so a build of it from before is not linked
taken() { # taken PATH CORE...: PATH if CORES takes one of them, else nothing
    local path=$1 core
    shift
    for core in "$@"; do
        if ps5cemu_core_wanted "$core"; then
            echo "$path"
            return 0
        fi
    done
}
options+=(
    -DPS5CEMU_AZAHAR_LIBRARIES="$(taken "$PS5CEMU_BUILD/azahar/azahar_ps5_libraries.txt" azahar)"
    -DPS5CEMU_MELONDS_LIBRARIES="$(taken "$PS5CEMU_BUILD/melonds/melonds_ps5_libraries.txt" melonds)"
    -DPS5CEMU_LIBRETRO_OBJECTS="$(taken "$PS5CEMU_BUILD/libretro/objects.txt" mesen mesens mgba paralleln64 beetlevb pokemini gw)"
)
if [[ -z $report_url ]]; then
    echo "note: PLAYTENDEUX_REPORT_URL is empty: this build asks for no reports and sends none (tools/log-intake/README.md)"
elif [[ ${PS5CEMU_RELEASE:-0} == 1 ]]; then
    echo "reports go to $report_url"
fi
# configured again when the options change (this script's), as CMake would not know
if [[ ! -f $build/build.ninja || $(cat "$build/ps5-options" 2>/dev/null) != "${options[*]}" ]]; then
    mkdir -p "$build"
    cmake -S "$cemu" -B "$build" -G Ninja -Wno-dev "${options[@]}" \
        >"$build.configure.log" 2>&1 || { tail -40 "$build.configure.log"; exit 1; }
    echo "${options[*]}" >"$build/ps5-options"
    echo "$toolchain" >"$build/ps5-toolchain"
fi

# ps5cemu.elf is relinked when a link check gives way to RADV (tools/link.sh), or the other way round,
# and when RADV is another archive than the one it was linked with (other patches/mesa, or
# RADV_ARCHIVE): ninja does not see the difference
elf=$build/ps5cemu.elf
if [[ -f $elf.linkcheck && ${PS5CEMU_LINK_CHECK:-0} != 1 ]] || [[ -f $elf && ! -f $elf.linkcheck && ${PS5CEMU_LINK_CHECK:-0} == 1 ]]; then
    rm -f "$elf" "$elf.linkcheck"
fi
if [[ -f $elf && ${PS5CEMU_LINK_CHECK:-0} != 1 && $(cat "$elf.radv" 2>/dev/null) != "$(ps5cemu_radv_stamp)" ]]; then
    echo "==> [cemu] RADV is not the archive ps5cemu.elf was linked with: linking again"
    rm -f "$elf"
fi

ninja -C "$build" -j "$JOBS" "$@"

# a release holds the reports' address it was built with, or stops: one that sent nothing would only
# show on a console
if [[ ${PS5CEMU_RELEASE:-0} == 1 && -n $report_url && $# -eq 0 && -f $elf ]] && ! grep -qaF "$report_url" "$elf"; then
    echo "error: $elf does not hold the reports' address $report_url" >&2
    exit 1
fi
