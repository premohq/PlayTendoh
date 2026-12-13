#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# The right stick as the DS's and the 3DS's stylus (port/app/stylus_stick.h): tools/tests/test-stylus-stick.cpp
set -euo pipefail
root=$(cd "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${CXX:-c++}" -std=c++20 -Wall -Wextra -Werror -I"$root/port" "$root/tools/tests/test-stylus-stick.cpp" -o "$work/test-stylus-stick"
"$work/test-stylus-stick"
