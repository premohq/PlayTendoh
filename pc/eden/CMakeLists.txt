# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
# PlayTendeux for PC: Eden (the Switch) as a library the app loads for a game (host.h), in the place of its own front
# ends, added to its build by EDEN_EXTERNAL_FRONTEND (patches/eden-pc, tools/pc-emulators.py).
set(PLAYTENDEUX ${CMAKE_CURRENT_LIST_DIR}/../..)
set(EDEN_LIBRARY eden_core CACHE STRING "The library's name: Lichii (the Switch 2), which is Eden's own code further on, is one of its own")
set(IMGUI "" CACHE PATH "Dear ImGui with its Vulkan backend, as the PS5's build of these screens has it: Cemu's")

# the app's loading screen and in-game menu, as the PS5's build of Eden has them (patches/eden 0007)
add_library(playtendeux_menu STATIC ${PLAYTENDEUX}/port/eden/ingame.cpp ${PLAYTENDEUX}/port/app/lang.cpp ${PLAYTENDEUX}/port/app/keyboard.cpp
	${PLAYTENDEUX}/port/ui/text.cpp platform.cpp ${IMGUI}/imgui.cpp ${IMGUI}/imgui_draw.cpp ${IMGUI}/imgui_tables.cpp ${IMGUI}/imgui_widgets.cpp
	${IMGUI}/backends/imgui_impl_vulkan.cpp)
target_include_directories(playtendeux_menu PRIVATE ${IMGUI} ${IMGUI}/backends ${PLAYTENDEUX}/port)
target_compile_definitions(playtendeux_menu PRIVATE PLAYTENDEUX_DESKTOP VK_NO_PROTOTYPES IMGUI_IMPL_VULKAN_NO_PROTOTYPES IMGUI_USE_WCHAR32
	PS5ECAM_TEXT_NO_FONTS _FILE_OFFSET_BITS=64 _POSIX_THREAD_SAFE_FUNCTIONS)
if(EDEN_LIBRARY STREQUAL "lichii_core")
	target_compile_definitions(playtendeux_menu PRIVATE PS5ECAM_SWITCH2) # its name on the loading screen and in the menu
endif()
if(WIN32) # the app's std::filesystem and its POSIX names, as the app has them for these files
	target_include_directories(playtendeux_menu SYSTEM BEFORE PRIVATE ${PLAYTENDEUX}/pc/compat/windows ${FILESYSTEM_INCLUDE})
	target_compile_options(playtendeux_menu PRIVATE -include ${PLAYTENDEUX}/pc/compat/windows/posix.h)
	target_sources(playtendeux_menu PRIVATE ${PLAYTENDEUX}/pc/windows/posix.cpp)
endif()
target_link_libraries(playtendeux_menu PRIVATE fmt::fmt Vulkan::Headers)
target_compile_options(playtendeux_menu PRIVATE -w)

# a development build's pictures of the frames shown, for scripted checks (port/devloop/grab.h)
option(PLAYTENDEUX_DEBUG "Frame grabs" OFF)
if(PLAYTENDEUX_DEBUG)
	set_source_files_properties(${CMAKE_SOURCE_DIR}/src/video_core/renderer_vulkan/vk_swapchain.cpp DIRECTORY ${CMAKE_SOURCE_DIR}/src/video_core
		PROPERTIES COMPILE_DEFINITIONS PLAYTENDEUX_DEBUG INCLUDE_DIRECTORIES ${PLAYTENDEUX}/port)
endif()

add_library(eden_core SHARED main.cpp pad.cpp settings.cpp applets.cpp vma.cpp)
set_target_properties(eden_core PROPERTIES PREFIX "" OUTPUT_NAME ${EDEN_LIBRARY} CXX_VISIBILITY_PRESET hidden)
target_include_directories(eden_core PRIVATE ${PLAYTENDEUX}/port)
target_compile_definitions(eden_core PRIVATE PLAYTENDEUX_DESKTOP PLAYTENDEUX_EDEN)
# (Eden's core asks its front ends' common part for a game's play time, and it the core: looked through once more)
add_dependencies(eden_core frontend_common)
target_link_libraries(eden_core PRIVATE playtendeux_menu common core hid_core input_common audio_core video_core
	-Wl,--start-group $<TARGET_FILE:frontend_common> $<TARGET_FILE:core> $<TARGET_FILE:common> -Wl,--end-group ${PLATFORM_LIBRARIES} Threads::Threads)
if(EDEN_LIBRARY STREQUAL "lichii_core")
	target_compile_definitions(eden_core PRIVATE PLAYTENDEUX_LICHII)
endif()
if(PLAYTENDEUX_DEBUG)
	target_compile_definitions(eden_core PRIVATE PLAYTENDEUX_DEBUG)
endif()
target_compile_options(eden_core PRIVATE -w)
