#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
# The PC app's sticks and gyros (pc/src/motion.h). Needs a C++20 compiler alone.
set -euo pipefail
root=$(cd "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${CXX:-c++}" -std=c++20 -Wall -Wextra -Werror "$root/tools/tests/test-pc-motion.cpp" -o "$work/test-pc-motion"
"$work/test-pc-motion"
