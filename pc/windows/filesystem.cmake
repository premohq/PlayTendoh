# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
# std::filesystem on Windows with UTF-8 paths and '/', as everywhere else (pc/compat/windows/filesystem): the pinned
# library, FILESYSTEM, with its separators changed, into OUT. The PC app's build includes this; its test
# (tools/tests/test-pc-files.sh) runs it with cmake -P.
file(READ ${FILESYSTEM} ghc)
function(change from to)
	string(FIND "${ghc}" "${from}" at)
	if(at EQUAL -1)
		message(FATAL_ERROR "${FILESYSTEM} is not the pinned one: its \"${from}\" was not found")
	endif()
	string(REPLACE "${from}" "${to}" changed "${ghc}")
	set(ghc "${changed}" PARENT_SCOPE)
endfunction()
change("preferred_separator = '\\\\';" "preferred_separator = '/';")
change("if (c == generic_separator) {" "if (c == '\\\\') {")
change("GHC_PLATFORM_LITERAL(\"\\\\:\")" "GHC_PLATFORM_LITERAL(\"/:\")") # where a path's last part begins
file(CONFIGURE OUTPUT ${OUT} CONTENT "${ghc}" @ONLY)
