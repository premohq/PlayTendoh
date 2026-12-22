#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Christmas mode (port/app/festive.h): the days it is on, and where its lights and snow are. Needs a C++20 compiler.
set -euo pipefail
root=$(cd "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${CXX:-c++}" -std=c++20 -Wall -Wextra -fsanitize=address,undefined -I"$root/port" "$root/tools/tests/test-festive.cpp" -o "$work/test"
"$work/test"
