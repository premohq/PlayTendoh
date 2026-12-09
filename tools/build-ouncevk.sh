#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds OunceVK, the Switch 2's Vulkan driver (NVK, Mesa's driver for NVIDIA's GPUs, with a Switch 2
# backend), for the Switch 2 build (tools/build-switch2.sh), as tools/build-radv.sh builds RADV for the
# PS5's: with its own recipe, at the revision deps.json pins (.deps/ouncevk), in its own build image
# (switch2/toolchain/Dockerfile: devkitPro's devkitA64 image with Mesa's host tools and a Rust nightly),
# with Docker or Podman (OUNCEVK_ENGINE names one):
#
#  1. Rust's standard library for aarch64-switch-horizon (switch2/toolchain/rust/build-sysroot.sh);
#  2. Mesa's host programs mesa_clc and vtn_bindgen2 (switch2/toolchain/build-host-tools.sh);
#  3. NVK and its compilers as static archives, with the native memory map on libounce
#     (switch2/build/configure-native-headless.sh, with libounce's nx/ from tools/build-switch2.sh).
#
# Then the archives become one object with nothing global but the driver's entry points, as OunceVK's
# switch2/build/package-portlib.sh makes its libouncevk.a (its Vulkan half: the app draws with Vulkan
# alone), in build/switch2/ouncevk: lib/libouncevk.a, lib/libvulkan.a (a script naming it and the C++
# library it needs) and include/vulkan.
#
# OUNCEVK_BUILT names OunceVK's build/native-headless made elsewhere, by the same recipe: only the last
# step runs.

set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/env.sh"
: "${DEVKITPRO:?DEVKITPRO names devkitPro, with devkitA64}"
src=$PS5CEMU_ROOT/.deps/ouncevk
nx=$PS5CEMU_BUILD/switch2/libounce/nx
out=$PS5CEMU_BUILD/switch2/ouncevk
[[ -f $src/switch2/build/configure-native-headless.sh ]] || { echo "no OunceVK in $src: tools/deps.py fetch ouncevk" >&2; exit 2; }

built=${OUNCEVK_BUILT:-}
if [[ -z $built ]]; then
    [[ -f $nx/lib/libounce.a ]] || { echo "no libounce in $nx: tools/build-switch2.sh builds it first" >&2; exit 2; }
    engine=${OUNCEVK_ENGINE:-$(command -v podman || command -v docker || true)}
    [[ -n $engine ]] || { echo "OunceVK's recipe runs in its build image: install Podman or Docker" >&2; exit 2; }
    image=playtendeux-ouncevk:$(git -C "$src" rev-parse --short=12 HEAD)
    echo "==> [ouncevk] its build image, $image"
    "$engine" build -t "$image" "$src/switch2/toolchain"
    run() { "$engine" run --rm -v "$src:/work" -v "$nx:/ounce-nx:ro" -w /work "$image" "$@"; }
    echo "==> [ouncevk] Rust's standard library for the Switch 2"
    run bash switch2/toolchain/rust/build-sysroot.sh
    echo "==> [ouncevk] Mesa's host programs"
    run env SRC=/work bash switch2/toolchain/build-host-tools.sh
    echo "==> [ouncevk] NVK"
    run env NVK_LIBOUNCE_NX=/ounce-nx bash switch2/build/configure-native-headless.sh
    built=$src/build/native-headless
fi
[[ -f $built/src/nouveau/vulkan/libnvk.a ]] || { echo "no NVK in $built" >&2; exit 2; }

# the driver as one object (package-portlib.sh's prelink): NVK's own objects, then what they need of
# the rest; global only the Vulkan entry points and what libounce's start and exit call, with the POSIX
# calls Mesa makes kept weak for libounce's own
echo "==> [ouncevk] the driver as one object, in $out"
tools=$DEVKITPRO/devkitA64/bin/aarch64-none-elf
archives=(src/nouveau/vulkan/libnvk_native_map.a src/nouveau/compiler/libnak.a src/nouveau/compiler/libnak_rs.a
    src/compiler/rust/libcompiler_c_helpers.a src/nouveau/nil/libnil.a src/nouveau/nil/liblibnil_format_table.a
    src/nouveau/headers/libnvidia_headers_c.a src/nouveau/mme/libnouveau_mme.a src/nouveau/winsys/libnouveau_ws.a
    src/compiler/spirv/libvtn.a src/compiler/nir/libnir.a src/compiler/libcompiler.a src/vulkan/util/libvulkan_util.a
    src/util/libxmlconfig.a src/util/libmesa_util.a src/util/libmesa_util_simd.a src/util/blake3/libblake3.a
    src/c11/impl/libmesa_util_c11.a)
rm -rf "$out"
mkdir -p "$out/lib" "$out/include"
mapfile -t nvk < <(cd "$built" && "$tools-ar" t src/nouveau/vulkan/libnvk.a | sort -u | while read -r member; do
    [[ $member == /* ]] && echo "$member" || echo "$built/$member"; done)
(cd "$built" && "$tools-ld" -r --force-group-allocation -o "$out/vulkan.o" "${nvk[@]}" \
    --start-group "${archives[@]}" "$DEVKITPRO/portlibs/switch/lib/libz.a" --end-group)
keep=()
for pattern in 'vk[A-Z]*' 'vk_icd*' 'ouncevk_profile_*' '__nx_gpu_exit' 'nvkmd_nvgpu_native_*_default_platform'; do
    keep+=(--keep-global-symbol="$pattern")
done
for symbol in getuid geteuid getgid getegid sysconf pthread_sigmask posix_memalign secure_getenv; do
    keep+=(--keep-global-symbol="$symbol" --weaken-symbol="$symbol")
done
"$tools-objcopy" --wildcard "${keep[@]}" "$out/vulkan.o"
"$tools-ar" rcs "$out/lib/libouncevk.a" "$out/vulkan.o"
rm "$out/vulkan.o"
echo 'INPUT(-louncevk -lstdc++ -lm)' >"$out/lib/libvulkan.a"
cp -r "$src/include/vulkan" "$src/include/vk_video" "$out/include/"
git -C "$src" rev-parse HEAD >"$out/REVISION"
echo "==> [ouncevk] $(stat -c %s "$out/lib/libouncevk.a") bytes, OunceVK $(cat "$out/REVISION")"
