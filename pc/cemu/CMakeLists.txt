# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
# PlayTendeux for PC: the app's files that use Cemu's own headers, built in Cemu's tree with Cemu's flags
# (patches/cemu-pc adds this folder where Cemu's own program would be). The app links this library with Cemu's
# (pc/CMakeLists.txt); the rest of its code never sees a type of Cemu's.
set(PORT ${CEMU_PS5_PORT_DIR})
set(PC ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(DEPS ${PORT}/../.deps)
file(STRINGS ${PORT}/../Makefile version_line REGEX "^VERSION := ")
string(REGEX REPLACE "^VERSION := *([^ ]+).*" "\\1" PLAYTENDEUX_VERSION "${version_line}")

# ReShade's effect compiler, its own project's (BSD-3-Clause), and the port's runtime for it
set(reshade)
foreach(file effect_codegen_spirv effect_expression effect_lexer effect_parser_exp effect_parser_stmt effect_preprocessor effect_symbol_table)
	list(APPEND reshade ${DEPS}/reshade/source/${file}.cpp)
endforeach()

add_library(PlaytendeuxCemu STATIC
	${PORT}/app/accounts.cpp ${PORT}/app/controllers.cpp ${PORT}/app/covers.cpp ${PORT}/app/emulator.cpp ${PORT}/app/graphic_packs.cpp
	${PORT}/app/ingame.cpp ${PORT}/app/ingame3ds.cpp ${PORT}/app/install.cpp ${PORT}/app/usb_devices.cpp
	${PORT}/cemu/PS5AudioAPI.cpp ${PORT}/cemu/PS5PadController.cpp ${PORT}/cemu/PS5PadControllerProvider.cpp
	${PORT}/cemu/ReShadeEffects.cpp ${PORT}/cemu/ReShadeRuntime.cpp ${PORT}/cemu/ReShadePS5.cpp ${reshade}
	${PC}/src/cemu_present.cpp ${PC}/src/cemu_window.cpp)
target_compile_definitions(PlaytendeuxCemu PRIVATE PLAYTENDEUX_DESKTOP "PS5CEMU_VERSION=\"${PLAYTENDEUX_VERSION}\"")
target_include_directories(PlaytendeuxCemu PRIVATE
	${PC}/compat ${PORT} ${PORT}/app ${PORT}/cemu ${CMAKE_SOURCE_DIR}/src/audio ${DEPS}/rapidjson/include ${DEPS}/SDL3/include
	${DEPS}/reshade/source ${DEPS}/reshade/deps/spirv/include/spirv/unified1 ${DEPS}/reshade/deps/stb ${DEPS}/reshade/deps/stb_image)
if(WIN32)
	target_compile_definitions(PlaytendeuxCemu PRIVATE _FILE_OFFSET_BITS=64 _POSIX_THREAD_SAFE_FUNCTIONS
		VK_USE_PLATFORM_WIN32_KHR) # as Cemu's VulkanAPI.h has it, whichever file reads vulkan.h first
	target_precompile_headers(PlaytendeuxCemu PRIVATE ${PC}/compat/windows/posix.h)
	set_source_files_properties(${reshade} PROPERTIES COMPILE_OPTIONS "-w;-include;${CMAKE_CURRENT_SOURCE_DIR}/reshade.h")
	set_source_files_properties(${PORT}/cemu/ReShadeEffects.cpp PROPERTIES COMPILE_OPTIONS "-include;${PC}/compat/windows/posix.h")
else()
	set_source_files_properties(${reshade} PROPERTIES COMPILE_OPTIONS "-w")
endif()
target_precompile_headers(PlaytendeuxCemu PRIVATE ${CMAKE_SOURCE_DIR}/src/Common/precompiled.h)
set_source_files_properties(${reshade} ${PORT}/cemu/ReShadeEffects.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
target_link_libraries(PlaytendeuxCemu PRIVATE
	CemuCommon CemuGui CemuAudio CemuCafe CemuComponents CemuConfig CemuInput CemuUtil imguiImpl
	Boost::headers pugixml::pugixml glm::glm)
