#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
# The games' names in the menus' language, from port/app/gametdb/names.tsv.gz. Needs a C++20 compiler and zlib.
set -euo pipefail
root=$(cd "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${CXX:-c++}" -std=c++20 -Wall -Wextra -DFMT_HEADER_ONLY -I"$root/port" "$root/tools/tests/test-names.cpp" \
    "$root/port/app/gameinfo.cpp" "$root/port/app/lang.cpp" -lz -o "$work/test-names"
"$work/test-names" "$root/port/app/gametdb" "$root/port/lang"
