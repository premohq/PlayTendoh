# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
# PlayTendeux for PC: the app's files that use melonDS's core, built in melonDS's tree with its flags, as
# port/melonds/CMakeLists.txt does for the PS5 (MELONDS_EXTERNAL_FRONTEND, tools/pc-emulators.py). The app links
# this library and melonDS's (pc/CMakeLists.txt).
set(PC ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(PORT ${PC}/../port)

# the app links other emulators beside it, with other versions of these: melonDS's are renamed, so each keeps its own
target_compile_definitions(teakra PUBLIC Teakra=melonTeakra)
target_compile_definitions(core PRIVATE Teakra=melonTeakra XXH_NAMESPACE=melonds_)

add_library(PlaytendeuxMelonDS STATIC ${PORT}/melonds/core.cpp ${PORT}/melonds/input.cpp ${PORT}/melonds/platform.cpp ${PORT}/melonds/render3d.cpp ${PORT}/melonds/sound.cpp)
set_target_properties(PlaytendeuxMelonDS PROPERTIES CXX_STANDARD 20)
target_include_directories(PlaytendeuxMelonDS PRIVATE ${PC}/compat ${PORT} ${VULKAN_INCLUDE})
target_compile_definitions(PlaytendeuxMelonDS PRIVATE PLAYTENDEUX_DESKTOP FMT_HEADER_ONLY Teakra=melonTeakra)
if(WIN32)
	target_include_directories(PlaytendeuxMelonDS BEFORE PRIVATE ${PC}/compat/windows ${FILESYSTEM_INCLUDE})
	target_compile_definitions(PlaytendeuxMelonDS PRIVATE _FILE_OFFSET_BITS=64 _POSIX_THREAD_SAFE_FUNCTIONS _WIN32_WINNT=0x0A00)
	target_precompile_headers(PlaytendeuxMelonDS PRIVATE ${PC}/compat/windows/posix.h)
endif()
target_link_libraries(PlaytendeuxMelonDS PUBLIC core)
