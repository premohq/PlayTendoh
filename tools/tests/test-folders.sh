#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# 6.0's one folder (port/app/folders.cpp), in a folder of its own as /data: tools/tests/test-folders.cpp, a
# scenario a run. Needs nothing but a C++20 compiler and a GNU-style linker (--wrap). Prints PASS lines; exits
# 1 on a failure.
set -euo pipefail
root=$(cd "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
work=$(mktemp -d)
trap 'chmod -R u+rwx "$work" 2>/dev/null; rm -rf "$work"' EXIT
flags=(-std=c++20 -Wall -Wextra -Werror -I"$root/port" -DPS5FOLDERS_TEST -DPS5CEMU_DATA="\"$work/data/playtendeux\""
    -DECAM_MOUNT_RECORD="\"$work/user/app/PPSA99360/mount.lnk\"" -DECAM_DRIVES="\"$work/mnt\"")
sources=("$root/tools/tests/test-folders.cpp" "$root/port/app/folders.cpp")
"${CXX:-c++}" "${flags[@]}" "${sources[@]}" -o "$work/test-folders"
# and as on a console whose /data refuses lstat to an app without a HEN (app/system_layout.h's Status)
"${CXX:-c++}" "${flags[@]}" -DREFUSED_LSTAT -Wl,--wrap=lstat "${sources[@]}" -o "$work/test-folders-refused"
for scenario in fresh scaffolding launcher-only separate legacy blocked keep shared chosen cut other-cemu; do
    rm -rf "$work/data" && mkdir -p "$work/data"
    echo "== $scenario"
    "$work/test-folders" "$scenario" "$work/data"
done
echo "== lstat refused with EPERM, as /data is in an app without a HEN"
for scenario in separate legacy; do
    rm -rf "$work/data" && mkdir -p "$work/data"
    "$work/test-folders-refused" "$scenario" "$work/data"
done
