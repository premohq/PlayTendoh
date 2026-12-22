#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Playtendeux for the Switch 2 (docs/SWITCH2.md): the app as homebrew, build/switch2/app/playtendeux.nro,
# for the Homebrew Menu, built by switch2/CMakeLists.txt as desktop/CMakeLists.txt builds a computer's:
#
#   tools/build-switch2.sh            (make switch2)
#
# Needs devkitPro (DEVKITPRO) with devkitA64, devkitpro-cmake, switch-tools and the Switch portlibs
# switch-freetype, switch-harfbuzz, switch-libpng, switch-bzip2, switch-zlib, switch-zstd and
# switch-libjpeg-turbo; CMake and python3 with Pillow (the NRO's icon); and what it fetches at their pins:
# pacbrew's fmt, RapidJSON, ReShade's stb and dr_mp3, as the desktop's build takes them, and libounce,
# ouncebrew's libnx for the Switch 2. Nothing is installed in devkitPro: build/switch2/devkitpro stands
# beside it, with links to its devkitA64, tools, CMake files and Switch portlibs, and libounce built from
# the pin (libounce's toolchain and switch.specs find the rest through it).
#
# The Vulkan driver is OunceVK's: OUNCEVK names a tree with its lib/libouncevk.a and include/vulkan,
# build/switch2/ouncevk by default (tools/build-ouncevk.sh makes it, and this runs that when it is
# missing), or $DEVKITPRO/portlibs/switch2 where the ouncevk package from ouncebrew's [ounce] repository
# is installed.

set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/env.sh"
cd "$PS5CEMU_ROOT"
: "${DEVKITPRO:?DEVKITPRO names devkitPro, with devkitA64, devkitpro-cmake, switch-tools and the Switch portlibs}"
out=$PS5CEMU_BUILD/switch2
mkdir -p "$out"
python3 -B tools/deps.py fetch pacbrew rapidjson reshade dr_mp3 libounce

# devkitPro with libounce, beside the player's
dkp=$out/devkitpro
mkdir -p "$dkp/portlibs/switch2/bin"
for part in devkitA64 tools cmake; do
    ln -sfn "$DEVKITPRO/$part" "$dkp/$part"
done
ln -sfn "$DEVKITPRO/portlibs/switch" "$dkp/portlibs/switch"
export DEVKITPRO=$dkp PATH=$dkp/devkitA64/bin:$dkp/tools/bin:$PATH
revision=$(git -C .deps/libounce rev-parse HEAD)
if [[ $(cat "$out/libounce/REVISION" 2>/dev/null) != "$revision" || ! -f $dkp/libounce/lib/libounce.a ]]; then
    echo "==> [switch2] libounce ${revision:0:12}"
    rm -rf "$out/libounce" "$dkp/libounce"
    mkdir -p "$out/libounce"
    git -C .deps/libounce archive HEAD | tar -x -C "$out/libounce"
    make -C "$out/libounce" -j"$JOBS" >"$out/libounce.log" 2>&1 || { tail -30 "$out/libounce.log"; exit 1; }
    make -C "$out/libounce" install >>"$out/libounce.log" 2>&1 || { tail -30 "$out/libounce.log"; exit 1; }
    echo "$revision" >"$out/libounce/REVISION"
fi
# the Switch 2 portlibs' pkg-config, which libounce's toolchain asks for (ouncebrew's package has it): the
# Switch 2's first, then the Switch's
cat >"$dkp/portlibs/switch2/bin/aarch64-none-elf-pkg-config" <<EOF
#!/usr/bin/env bash
export PKG_CONFIG_DIR= PKG_CONFIG_PATH= PKG_CONFIG_SYSROOT_DIR=
export PKG_CONFIG_LIBDIR=$dkp/portlibs/switch2/lib/pkgconfig:$dkp/portlibs/switch/lib/pkgconfig
[[ \$1 == --version ]] && exec pkg-config --version
exec pkg-config --static "\$@"
EOF
chmod +x "$dkp/portlibs/switch2/bin/aarch64-none-elf-pkg-config"

ouncevk=${OUNCEVK:-$out/ouncevk}
if [[ ! -f $ouncevk/lib/libouncevk.a ]]; then
    [[ -n ${OUNCEVK:-} ]] && { echo "no OunceVK in $ouncevk (OUNCEVK)" >&2; exit 2; }
    python3 -B tools/deps.py fetch ouncevk
    bash tools/build-ouncevk.sh
fi

echo "==> [switch2] the app"
generator=()
command -v ninja >/dev/null && generator=(-G Ninja)
cmake -S switch2 -B "$out/app" "${generator[@]}" -DCMAKE_TOOLCHAIN_FILE="$dkp/libounce/cmake/Switch2.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DPLAYTENDEUX_DEPS="$PS5CEMU_ROOT/.deps" -DOUNCEVK="$ouncevk" >"$out/configure.log" 2>&1 ||
    { tail -30 "$out/configure.log"; exit 1; }
cmake --build "$out/app" -j"$JOBS"
echo "==> [switch2] $out/app/playtendeux.nro ($(stat -c %s "$out/app/playtendeux.nro") bytes): sdmc:/switch/playtendeux.nro"
