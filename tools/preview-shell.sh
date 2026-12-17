#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# The new launcher's screens on the PC, as PNGs in build/shell-preview, to work on them without a
# console (tools/launcher-preview/shell.cpp says how):
#
#   tools/preview-shell.sh [SCRIPT]    default: tools/launcher-preview/shell-screens.txt
#
# PREVIEW_FIRST=1 starts it as on a first start, PREVIEW_CONSOLE=1 with a console's drives and /data to find
# games in (tools/launcher-preview/make-console.py), PREVIEW_REMOTE=1 with the remote touch screen on,
# PREVIEW_UPDATE=1 with a newer release found, PREVIEW_NO_DATA=1 with /data out of reach,
# PREVIEW_LAYOUT=1 in Orbit, PREVIEW_PRERELEASE=C as pre-release C (its watermark), PREVIEW_BOXART3D=1 with 3D box art, PREVIEW_NO_BADGES=1 with How games run off, PREVIEW_LAUNCH_ERROR=1 after a game that did not start; PREVIEW_LANGUAGE=de (a code of app/lang.cpp's, or
# qps, tools/lang.py pseudo's longer text) in that language, PREVIEW_SYSTEM_LANGUAGE=4 with the PS5 set to
# its language number.
#
# Needs what `make deps` fetches (pacbrew's fmt, the sysroot's RapidJSON, ReShade's stb), clang-18,
# python3, and the PC's Vulkan loader with a driver (Mesa's lavapipe will do: libvulkan-dev and
# mesa-vulkan-drivers), FreeType's, zlib's and zstd's headers (libfreetype-dev, zlib1g-dev,
# libzstd-dev); for the languages Lexend lacks, the Noto fonts (fonts-noto-core, fonts-noto-cjk) stand
# in for the console's. What the launcher writes (its settings, the catalogue, the 3DS games' icons)
# goes in build/shell-preview/data, in place of /data/playtendeux. Box art can be tried by putting TGAs in
# build/shell-preview/boxart/<wiiu|3ds|ds>/<ID>.tga.

set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/env.sh"
cd "$PS5CEMU_ROOT"
out=$PS5CEMU_BUILD/shell-preview
script=${1:-tools/launcher-preview/shell-screens.txt}
mkdir -p "$out/include" "$out/obj"
ln -sfn "$PS5CEMU_PACBREW/include/fmt" "$out/include/fmt"

# folders for the folder browsers to show, and 3DS and DS games for those sides to read, as the
# console preview has them
games=$out/games
rm -rf "$games" "$out/data"
# PREVIEW_CATALOG: a library.json to start from, every side's games as last seen (museum-library.json: the
# Timeline's, a few on most consoles)
mkdir -p "$games/Mario Kart 8" "$games/Splatoon" "$games/Super Mario 3D World [00050000101C9400]" "$out/data"
[[ -n ${PREVIEW_CATALOG:-} ]] && cp "$PREVIEW_CATALOG" "$out/data/library.json"
for title in "BotW Update v208" "BotW DLC"; do
    mkdir -p "$games/Installs/$title/code" "$games/Installs/$title/content" "$games/Installs/$title/meta"
    echo '<menu/>' >"$games/Installs/$title/meta/meta.xml"
done
python3 -B tools/launcher-preview/make-3ds-samples.py "$games/3ds" "$games/ds"
# Wii discs as USB loaders keep them, each the head of a WBFS file (its ID and the Wii's magic word at
# 0x200): one in a folder named for it, one alone and named by its ID; and Game Boy Advance games
python3 -B - "$games/wii" <<'PY'
import os, sys
for name in ("Mario Kart Wii [RMCE01]/RMCE01.wbfs", "RSBE01.wbfs", "wbfs/Wii Sports [RSPE01]/RSPE01.wbfs"):
    path = os.path.join(sys.argv[1], name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    head = bytearray(0x400)
    head[0:4] = b"WBFS"
    head[0x200:0x206] = os.path.basename(name)[:6].encode()
    head[0x218:0x21c] = bytes.fromhex("5d1c9ea3")
    open(path, "wb").write(head)
PY
mkdir -p "$games/gba/Pokemon"
: >"$games/gba/Metroid Fusion (USA).gba"
: >"$games/gba/Pokemon/Pokemon - Emerald Version (USA, Europe).gba"
# how games run, as the console reads it (port/app/compatibility.h): the list's, and made-up reports for
# some of these games so each badge shows
python3 -B tools/compat_feed.py --reports tools/launcher-preview/compat-reports.json --out "$out/compatibility.json"
for game in "Advance Wars (USA).gba" "Golden Sun (USA, Europe).gba"; do
    : >"$games/gba/$game"
done
# Switch games where Eden keeps them (the Switch side's default folder, ps5eden::DefaultGamesFolder):
# empty files by a dump's names, one in a folder of its own with its update, and Eden's keys
roms=$out/eden/roms
mkdir -p "$roms/Mario Kart 8 Deluxe" "$out/eden/keys" "$out/eden/firmware"
for game in "Super Mario Odyssey [0100000000010000][v0].nsp" "The Legend of Zelda Tears of the Kingdom [0100F2C0115B6000].xci" \
    "Animal Crossing New Horizons [01006F8002326000].nsp" "Metroid Dread (USA).xci" "Mario Kart 8 Deluxe/Mario Kart 8 Deluxe [0100152000022000].nsp" \
    "Mario Kart 8 Deluxe/Mario Kart 8 Deluxe [0100152000022800][v1966080].nsp"; do
    : >"$roms/$game"
done
: >"$out/eden/keys/prod.keys"
# a Switch 2 game for the Switch 2 side (its settings pages), a folder with exefs/main, its npdm with a
# Switch 2 title's ACID (0x300 bytes in, port/eden/exefs.h) and romfs/
python3 -B - "$games/switch2/A Switch 2 game" <<'PY'
import os, struct, sys
root = sys.argv[1]
os.makedirs(root + "/exefs", exist_ok=True)
os.makedirs(root + "/romfs", exist_ok=True)
open(root + "/exefs/main", "wb").write(b"code")
open(root + "/romfs/data.bin", "wb").write(b"data")
npdm = bytearray(0x100 + 0x300 + 0x40)
npdm[0:4] = b"META"
npdm[0x70:0x74] = struct.pack("<I", 0x80)
npdm[0x78:0x7c] = struct.pack("<I", 0x100)
npdm[0x80:0x84] = b"ACI0"
npdm[0x90:0x98] = struct.pack("<Q", 0x0400486024DEC000)
npdm[0x400:0x404] = b"ACID"
open(root + "/exefs/main.npdm", "wb").write(npdm)
PY
# the Switch 2 side's own folder (ps5eglantine::DataFolder in shell.cpp): its settings, and that game's
# update as the core takes it, updates/<title ID>/<version>/exefs, for its Mods page's Version row
mkdir -p "$out/eglantineps5/config" "$out/eglantineps5/updates/0400486024DEC000/655360/exefs"
[[ -f $out/eglantineps5/config/eglantineps5.json ]] || echo '{}' >"$out/eglantineps5/config/eglantineps5.json"
: >"$out/eglantineps5/updates/0400486024DEC000/655360/exefs/main"
# a game's saves for its Saves page: Breath of the Wild's, two accounts' and the
# one they share
for save in 80000001:4100000 80000002:3800000 common:12000; do
    folder=$out/data/mlc01/usr/save/00050000/101c9400/user/${save%%:*}
    mkdir -p "$folder"
    head -c "${save#*:}" /dev/zero >"$folder/game_data.sav"
done

# PREVIEW_CONSOLE=1: a folder standing for the console's / (a USB drive and /data with games, BIOS files and
# keys put where a newcomer might), every side's games folder its own, for Playtendeux to find them
# (PREVIEW_CONSOLE=empty: with nothing on them)
if [[ ${PREVIEW_CONSOLE:-} == 1 || ${PREVIEW_CONSOLE:-} == empty ]]; then
    rm -rf "$out/console"
    python3 -B tools/launcher-preview/make-console.py "$out/console" $([[ $PREVIEW_CONSOLE == empty ]] && echo --empty)
    export PREVIEW_CONSOLE=$out/console
fi

# the app's folder as the console has it, for the pictures the launcher reads from its assets: the
# sides' tiles (from the last `make package`, when there was one: tools/render-icons.py draws them)
app=$out/app
rm -rf "$app"
mkdir -p "$app/assets/ui/icons"
touch "$app/eboot.bin"
for tile in ps5cemu-72.tga azahar-72.tga melonds-72.tga eden-72.tga; do
    [[ -f $PS5CEMU_BUILD/package/icons/ui/icons/$tile ]] && cp "$PS5CEMU_BUILD/package/icons/ui/icons/$tile" "$app/assets/ui/icons/"
done

# in place of the console's own fonts (the fallback for what Lexend lacks: CJK, Cyrillic, Greek, Thai,
# Arabic), the few the PC has that do the same, where it has them (fonts-noto-core, fonts-noto-cjk)
rm -rf "$out/fonts"
mkdir -p "$out/fonts"
for font in /usr/share/fonts/truetype/noto/NotoSans-Regular.ttf /usr/share/fonts/truetype/noto/NotoSansThai-Regular.ttf \
    /usr/share/fonts/truetype/noto/NotoSansArabic-Regular.ttf /usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc; do
    [[ -f $font ]] && ln -s "$font" "$out/fonts/"
done

version=$(sed -n 's/^VERSION := *\([^ ]*\).*/\1/p' Makefile)
flags=(-std=c++20 -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -DFMT_HEADER_ONLY
    -DPS5CEMU_LAUNCHER_PREVIEW "-DPS5CEMU_VERSION=\"$version\"" "-DPS5CEMU_DATA=\"$out/data\"" "-DPLAYTENDEUX_REPORT_URL=\"https://reports.example.invalid/v1/report\""
    -I "$out/include" -I "$PS5CEMU_SYSROOT/include" -I port -I port/app -I tools/launcher-preview
    -I "$PS5CEMU_ROOT/.deps/reshade/deps/stb" $(pkg-config --cflags freetype2))
# as a pre-release (PREVIEW_PRERELEASE=C): its watermark in the corner (app/prerelease.h); every object again,
# as the flags changed
if [[ -n ${PREVIEW_PRERELEASE:-} ]]; then
    flags+=(-DPLAYTENDEUX_PRERELEASE=1 "-DPLAYTENDEUX_PRERELEASE_LETTER=\"$PREVIEW_PRERELEASE\"")
fi
if [[ $(cat "$out/obj/flags" 2>/dev/null) != "${flags[*]}" ]]; then
    rm -f "$out"/obj/*.o
    echo "${flags[*]}" >"$out/obj/flags"
fi
sources=(tools/launcher-preview/shell.cpp tools/launcher-preview/console.cpp
    port/frontend/shell/hub.cpp port/frontend/shell/installs.cpp port/frontend/shell/library.cpp port/frontend/shell/pages.cpp
    port/frontend/shell/settings.cpp port/frontend/shell/consoles.cpp port/frontend/shell/orbit.cpp port/frontend/shell/timeline.cpp port/frontend/shell/launch.cpp port/frontend/shell/porpoise_rows.cpp port/frontend/shell/switch_extras.cpp port/frontend/shell/setup.cpp port/frontend/shell/discover.cpp port/frontend/shell/shares.cpp port/frontend/shell/shell.cpp port/frontend/shell/welcome.cpp port/frontend/shell/firststart.cpp port/frontend/shell/reports.cpp port/frontend/shell/whatsnew.cpp port/frontend/shell/widgets.cpp port/frontend/shell/cheat_rows.cpp
    port/ui/canvas.cpp port/ui/feedback.cpp port/ui/gfx.cpp port/ui/images.cpp port/ui/input.cpp port/ui/qr.cpp port/ui/text.cpp port/ui/theme.cpp
    port/ui/vkfn.cpp port/app/catalog.cpp port/app/cheats.cpp port/app/reports.cpp port/app/prerelease.cpp port/app/saves.cpp port/app/reorganize.cpp port/app/folders.cpp port/app/discovery.cpp port/app/gameinfo.cpp port/app/lang.cpp port/app/compatibility.cpp port/app/keyboard.cpp port/frontend/actions.cpp
    port/frontend/settings.cpp port/azahar/library.cpp port/azahar/controls.cpp port/azahar/unavailable.cpp
    port/retro/library.cpp port/retro/launch.cpp port/retro/porpoise_settings.cpp port/retro/porpoise_saves.cpp port/retro/porpoise_game.cpp port/retro/porpoise_banner.cpp port/retro/porpoise_disc.cpp port/melonds/library.cpp port/melonds/unavailable.cpp port/eden/library.cpp port/eden/nx_files.cpp port/eden/controls.cpp port/eden/extras.cpp port/eden/save_transfer.cpp)

# each source compiled again when it, or a header of the port's, is newer than its object
newest_header=$(find port tools/launcher-preview -name '*.h' -printf '%T@\n' | sort -n | tail -1)
objects=()
stale=()
for source in "${sources[@]}"; do
    object=$out/obj/$(echo "${source%.cpp}" | tr / _).o
    objects+=("$object")
    if [[ ! -f $object || $source -nt $object ]] || awk -v h="$newest_header" -v o="$(stat -c %Y "$object")" 'BEGIN { exit !(h > o) }'; then
        stale+=("$source:$object")
    fi
done
if ((${#stale[@]})); then
    printf '%s\n' "${stale[@]}" | xargs -P "$JOBS" -I{} bash -c 'source=${1%%:*}; object=${1#*:}; shift; clang++-18 "$@" -c "$source" -o "$object"' _ {} "${flags[@]}"
fi
clang++-18 "${objects[@]}" -lvulkan -lfreetype -lz -lzstd -lpthread -o "$out/shell-preview"
"$out/shell-preview" "$out" "$script" "$games" "$games/3ds" "$games/ds" 2>"$out/preview.log"
