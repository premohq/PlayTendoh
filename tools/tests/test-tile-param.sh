#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# A home screen tile asks the PS5 for no download data (port/app/tile_param.h): tools/tests/test-tile-param.cpp
set -euo pipefail
root=$(cd "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${CXX:-c++}" -std=c++20 -Wall -Wextra -Werror -I"$root/port" "$root/tools/tests/test-tile-param.cpp" -o "$work/test-tile-param"
"$work/test-tile-param"
