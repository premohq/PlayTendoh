# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
# Playtendeux for PC: Porpoise X (GameCube and Wii, premohq/Porpoise-X) as a library the app loads for a game
# (pc/porpoise/host.h), built by tools/pc-emulators.py from PORPOISE, its sources with patches/porpoise-pc. It plays
# Dolphin's libretro core, a library beside it. What is the PS5's alone in it stays out, as its own Windows build
# (its tools/build-windows.sh) has it, and its window, controllers and sound are the app's (platform.cpp).
cmake_minimum_required(VERSION 3.28)
project(PlaytendeuxPorpoise C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_C_VISIBILITY_PRESET hidden)

set(PORPOISE "" CACHE PATH "Porpoise X's sources")
set(VULKAN_INCLUDE "" CACHE PATH "Vulkan's headers")

file(GLOB sources CONFIGURE_DEPENDS ${PORPOISE}/src/*.cpp ${PORPOISE}/src/*.c ${PORPOISE}/src/ps5fg/*.cpp)
foreach(name core_imports_ps5 core_loader_ps5 core_threads_ps5 crash_report memory_diagnostics memory_ps5 memory_status permissions_ps5 sampler_ps5
		thread_probe porpoise_jailbreak porpoise_http vulkan_trace libc_shims locale_shims overflow_heap platform_wraps present_clock_ps5vk radv_icd_ps5
		porpoise_notify porpoise_netfs porpoise_dns gba_stream ecam_websocket)
	list(FILTER sources EXCLUDE REGEX "/${name}\\.(cpp|c)$")
endforeach()

add_library(porpoise_core SHARED ${sources} platform.cpp ${PORPOISE}/desktop/porpoise_http_desktop.cpp ${PORPOISE}/desktop/porpoise_notify_desktop.cpp
	${PORPOISE}/desktop/porpoise_netfs_desktop.cpp)
set_target_properties(porpoise_core PROPERTIES PREFIX "")
# where its sources look for it
file(CONFIGURE OUTPUT ${PORPOISE}/build/title_build_identity.h CONTENT "#define PS5_RETROARCH_BUILD_ID \"Porpoise in PlayTendeux for PC\"\n")
# before its own: its SDL is the app's window (include/SDL3)
target_include_directories(porpoise_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/include ${VULKAN_INCLUDE} ${PORPOISE}/src
	${PORPOISE}/desktop ${PORPOISE}/desktop/include ${PORPOISE}/third_party ${PORPOISE}/third_party/libretro ${PORPOISE}/third_party/vulkan
	${PORPOISE}/third_party/stb)
target_compile_definitions(porpoise_core PRIVATE PLAYTENDEUX_DESKTOP PORPOISE_DESKTOP PORPOISE _USE_MATH_DEFINES NOMINMAX)
target_compile_options(porpoise_core PRIVATE -O2 -w -include ${CMAKE_CURRENT_SOURCE_DIR}/compat.h)
option(PLAYTENDEUX_DEBUG "With the frame grabs (port/devloop/grab.h)" OFF)
if(PLAYTENDEUX_DEBUG)
	target_compile_definitions(porpoise_core PRIVATE PLAYTENDEUX_DEBUG)
	target_include_directories(porpoise_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../port)
endif()
find_package(Threads REQUIRED)
target_link_libraries(porpoise_core PRIVATE Threads::Threads)
if(WIN32)
	target_link_libraries(porpoise_core PRIVATE winhttp ws2_32)
endif()
