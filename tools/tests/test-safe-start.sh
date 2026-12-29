#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# A safe start on a PC (tools/tests/test-safe-start.cpp): when a game that keeps crashing is offered one, and the
# settings it starts with. Needs clang-18 (or g++) and what tools/deps.py fetches (RapidJSON). Prints PASS lines;
# exits 1 on a failure.
set -euo pipefail
root=$(cd "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
compiler=${CXX:-$(command -v clang++-18 || command -v clang++ || command -v g++)}
"$compiler" -std=c++20 -O1 -g -Wall -Wextra -Wno-deprecated-declarations -DPS5CEMU_DATA="\"$work/data\"" -I"$root/port" \
    -I"$root/.deps/rapidjson/include" "$root/tools/tests/test-safe-start.cpp" "$root/port/frontend/settings.cpp" -o "$work/test-safe-start"
"$work/test-safe-start" "$work"
