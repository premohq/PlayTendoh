#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
# The PC app's paths and files (test-pc-files.cpp). Needs a C++20 compiler; on Windows also cmake and
# .deps/filesystem (python3 tools/deps.py fetch filesystem).
set -euo pipefail
root=$(cd "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
flags=()
if command -v cygpath >/dev/null; then
	root=$(cygpath -m "$root") work=$(cygpath -m "$work")
	cmake -DFILESYSTEM="$root/.deps/filesystem/filesystem.hpp" -DOUT="$work/include/ghc/filesystem.hpp" -P "$root/pc/windows/filesystem.cmake"
	sed 's/@PLAYTENDEUX_VERSION@/1.0.0/' "$root/pc/windows/playtendeux.manifest" >"$work/test.manifest" # the app's: its C library takes UTF-8
	printf '1 24 "%s/test.manifest"\n' "$work" >"$work/test.rc"
	windres "$work/test.rc" "$work/manifest.o"
	flags=(-I"$root/pc/compat/windows" -I"$work/include" "$work/manifest.o" -lole32 -luuid)
fi
"${CXX:-c++}" -std=c++20 -Wall -Wextra "$root/tools/tests/test-pc-files.cpp" -o "$work/test-pc-files" "${flags[@]}"
"$work/test-pc-files" "$work"
