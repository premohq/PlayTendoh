# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
# PlayTendeux for PC: the app's files that use Azahar's core, built in Azahar's tree with its flags, as
# port/azahar/CMakeLists.txt does for the PS5 (AZAHAR_EXTERNAL_FRONTEND, tools/pc-emulators.py). The app links this
# library and Azahar's (pc/CMakeLists.txt).
set(PC ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(PORT ${PC}/../port)

add_library(PlaytendeuxAzahar STATIC ${PORT}/azahar/camera.cpp ${PORT}/azahar/core.cpp ${PORT}/azahar/input.cpp ${PORT}/azahar/options.cpp ${PORT}/azahar/sink.cpp)
target_include_directories(PlaytendeuxAzahar PRIVATE ${PC}/compat ${PORT})
target_compile_definitions(PlaytendeuxAzahar PRIVATE PLAYTENDEUX_DESKTOP)
if(WIN32)
	target_include_directories(PlaytendeuxAzahar BEFORE PRIVATE ${PC}/compat/windows ${FILESYSTEM_INCLUDE})
	target_compile_definitions(PlaytendeuxAzahar PRIVATE _FILE_OFFSET_BITS=64 _POSIX_THREAD_SAFE_FUNCTIONS _WIN32_WINNT=0x0A00)
	target_precompile_headers(PlaytendeuxAzahar PRIVATE ${PC}/compat/windows/posix.h)
endif()
target_link_libraries(PlaytendeuxAzahar PUBLIC citra_core video_core audio_core input_common citra_common network)
target_link_libraries(PlaytendeuxAzahar PRIVATE vulkan-headers)
option(PLAYTENDEUX_DEBUG "With the frame grabs (port/devloop/grab.h)" OFF)
if(PLAYTENDEUX_DEBUG)
	target_compile_definitions(video_core PRIVATE PLAYTENDEUX_DEBUG PLAYTENDEUX_DESKTOP)
	target_include_directories(video_core PRIVATE ${PORT})
	if(WIN32)
		target_include_directories(video_core BEFORE PRIVATE ${PC}/compat/windows ${FILESYSTEM_INCLUDE})
		target_compile_definitions(video_core PRIVATE _FILE_OFFSET_BITS=64 _POSIX_THREAD_SAFE_FUNCTIONS)
		set_source_files_properties(${CMAKE_SOURCE_DIR}/src/video_core/renderer_vulkan/vk_swapchain.cpp TARGET_DIRECTORY video_core PROPERTIES COMPILE_OPTIONS "-include;${PC}/compat/windows/posix.h")
	endif()
endif()
