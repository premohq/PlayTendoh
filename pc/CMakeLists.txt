# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
# Playtendeux for PC (docs/DESKTOP.md): an app of its own, from the launcher and the emulators the consoles'
# apps share (port/) and what is a PC's alone (pc/): its start, window, controllers, sound, folders, words and
# updates. The PS5's app is the Makefile's and never comes through here.
#
#   python tools/pc.py build         (fetches what it needs, then this)
#   cmake -S pc -B build/pc -G Ninja && cmake --build build/pc
#
# Windows builds with MSYS2's UCRT64 (MinGW-w64's GCC), Linux with GCC or Clang. SDL3 is the pinned one in
# .deps/SDL3 (tools/deps.py), linked in, unless PLAYTENDEUX_SYSTEM_SDL3 takes the system's.
cmake_minimum_required(VERSION 3.24)
project(PlayTendeux LANGUAGES C CXX)
if(WIN32)
	enable_language(RC)
endif()

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Release)
endif()

# the version: the Makefile's, as the console's app has it
file(STRINGS ${ROOT}/Makefile version_line REGEX "^VERSION := ")
string(REGEX REPLACE "^VERSION := *([^ ]+).*" "\\1" PLAYTENDEUX_VERSION "${version_line}")

option(PLAYTENDEUX_SYSTEM_SDL3 "Link the system's SDL3 rather than .deps/SDL3's" OFF)
# a debug build's frame grabs (port/devloop/grab.h): a file named devloop-shot beside the program, and the
# next frame is a PNG in devloop-shots there
option(PLAYTENDEUX_DEBUG "Build with the frame grabs" OFF)
set(PLAYTENDEUX_DEPS ${ROOT}/.deps CACHE PATH "The folder tools/deps.py fetched into")

# -- what it is built with -------------------------------------------------------------------------

if(PLAYTENDEUX_SYSTEM_SDL3)
	find_package(SDL3 REQUIRED CONFIG)
	set(sdl SDL3::SDL3)
else()
	set(SDL_SHARED OFF CACHE BOOL "" FORCE)
	set(SDL_STATIC ON CACHE BOOL "" FORCE)
	set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
	set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
	add_subdirectory(${PLAYTENDEUX_DEPS}/SDL3 sdl3 EXCLUDE_FROM_ALL)
	set(sdl SDL3::SDL3-static)
endif()

find_package(Vulkan REQUIRED)
find_package(Freetype REQUIRED)
find_package(ZLIB REQUIRED)
find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(ZSTD REQUIRED IMPORTED_TARGET libzstd)
# the Switch sides' files: OpenSSL's AES for their headers, TurboJPEG for their icons (port/eden/nx_files.cpp)
find_package(OpenSSL REQUIRED COMPONENTS Crypto)
# TurboJPEG linked in where the system has its static library: a desktop without it (Fedora's) runs the program
find_library(TURBOJPEG_STATIC NAMES libturbojpeg.a)
if(TURBOJPEG_STATIC)
	add_library(turbojpeg STATIC IMPORTED)
	set_target_properties(turbojpeg PROPERTIES IMPORTED_LOCATION ${TURBOJPEG_STATIC})
else()
	pkg_check_modules(TURBOJPEG REQUIRED IMPORTED_TARGET libturbojpeg)
	add_library(turbojpeg ALIAS PkgConfig::TURBOJPEG)
endif()

find_package(fmt 11 CONFIG QUIET)
if(NOT fmt_FOUND)
	file(GLOB pacbrew_fmt ${PLAYTENDEUX_DEPS}/pacbrew-*/opt/ps5-payload-sdk/target/user/homebrew/include/fmt)
	if(NOT pacbrew_fmt)
		message(FATAL_ERROR "fmt 11 or newer: the system's (libfmt-dev) or `make deps`'s")
	endif()
	list(GET pacbrew_fmt 0 pacbrew_fmt)
	set(fmt_include ${CMAKE_BINARY_DIR}/include)
	file(MAKE_DIRECTORY ${fmt_include})
	file(CREATE_LINK ${pacbrew_fmt} ${fmt_include}/fmt SYMBOLIC)
endif()

if(WIN32)
	# std::filesystem with UTF-8 paths and '/', as everywhere else (pc/compat/windows/filesystem)
	file(READ ${PLAYTENDEUX_DEPS}/filesystem/filesystem.hpp ghc)
	string(REPLACE "preferred_separator = '\\\\';" "preferred_separator = '/';" ghc_slashes "${ghc}")
	string(REPLACE "if (c == generic_separator) {" "if (c == '\\\\') {" ghc_slashes "${ghc_slashes}")
	if(ghc_slashes STREQUAL ghc OR NOT ghc_slashes MATCHES "preferred_separator = '/';\n#else")
		message(FATAL_ERROR ".deps/filesystem/filesystem.hpp is not the pinned one: its separators were not found")
	endif()
	file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/include/ghc/filesystem.hpp CONTENT "${ghc_slashes}" @ONLY)
endif()

# -- the app -------------------------------------------------------------------------------------

set(launcher_sources
	frontend/shell/hub.cpp frontend/shell/installs.cpp frontend/shell/library.cpp frontend/shell/pages.cpp frontend/shell/settings.cpp
	frontend/shell/consoles.cpp frontend/shell/orbit.cpp frontend/shell/timeline.cpp frontend/shell/launch.cpp frontend/shell/porpoise_rows.cpp
	frontend/shell/emulator_options.cpp
	frontend/shell/switch_extras.cpp frontend/shell/setup.cpp frontend/shell/discover.cpp frontend/shell/shares.cpp frontend/shell/shell.cpp
	frontend/shell/console_menus.cpp frontend/shell/festive.cpp frontend/shell/settings_across.cpp frontend/shell/welcome.cpp frontend/shell/firststart.cpp frontend/shell/whatsnew.cpp frontend/shell/widgets.cpp
	frontend/shell/cheat_rows.cpp
	ui/canvas.cpp ui/feedback.cpp ui/gfx.cpp ui/images.cpp ui/input.cpp ui/qr.cpp ui/text.cpp ui/theme.cpp ui/vkfn.cpp
	app/catalog.cpp app/cheats.cpp app/reports.cpp app/prerelease.cpp app/saves.cpp app/discovery.cpp app/gameinfo.cpp
	app/lang.cpp app/compatibility.cpp app/keyboard.cpp
	frontend/actions.cpp frontend/settings.cpp frontend/sound.cpp frontend/music.cpp
	azahar/library.cpp azahar/controls.cpp azahar/unavailable.cpp
	retro/library.cpp retro/launch.cpp retro/porpoise_settings.cpp retro/porpoise_saves.cpp retro/porpoise_game.cpp retro/porpoise_banner.cpp
	retro/porpoise_disc.cpp
	melonds/library.cpp melonds/unavailable.cpp
	eden/library.cpp eden/nx_files.cpp eden/controls.cpp eden/extras.cpp eden/save_transfer.cpp
	ps5/pad.cpp ps5/log.cpp)
set(pc_sources
	main.cpp window.cpp pointer.cpp script.cpp host.cpp paths.cpp folders.cpp system.cpp audio.cpp pad.cpp controllers.cpp options.cpp own_settings.cpp privilege.cpp unported.cpp)
if(WIN32)
	list(APPEND pc_sources windows.cpp)
endif()
list(TRANSFORM launcher_sources PREPEND ${ROOT}/port/)
list(TRANSFORM pc_sources PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/src/)

add_executable(playtendeux WIN32 ${launcher_sources} ${pc_sources})
if(WIN32)
	# its icon, name, publisher and version, and the manifest (UTF-8 paths, each monitor's scale)
	set(ICON ${CMAKE_CURRENT_SOURCE_DIR}/icons/playtendeux.ico)
	set(MANIFEST ${CMAKE_BINARY_DIR}/playtendeux.manifest)
	string(REPLACE "." "," VERSION_COMMAS ${PLAYTENDEUX_VERSION})
	configure_file(windows/playtendeux.manifest ${MANIFEST} @ONLY)
	configure_file(windows/playtendeux.rc ${CMAKE_BINARY_DIR}/playtendeux.rc @ONLY)
	target_sources(playtendeux PRIVATE ${CMAKE_BINARY_DIR}/playtendeux.rc)
	set_target_properties(playtendeux PROPERTIES OUTPUT_NAME PlayTendeux)
	target_include_directories(playtendeux BEFORE PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/compat/windows ${CMAKE_BINARY_DIR}/include)
	target_compile_definitions(playtendeux PRIVATE _FILE_OFFSET_BITS=64 _POSIX_THREAD_SAFE_FUNCTIONS _WIN32_WINNT=0x0A00)
	target_link_libraries(playtendeux PRIVATE ws2_32 shell32 ole32)
endif()
target_compile_definitions(playtendeux PRIVATE PLAYTENDEUX_DESKTOP FMT_HEADER_ONLY "PS5CEMU_VERSION=\"${PLAYTENDEUX_VERSION}\"")
target_include_directories(playtendeux PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/compat # FreeBSD's pthread_np.h, before the system's
	${ROOT}/port ${ROOT}/port/app
	${PLAYTENDEUX_DEPS}/rapidjson/include ${PLAYTENDEUX_DEPS}/reshade/deps/stb ${PLAYTENDEUX_DEPS}/dr_libs)
if(fmt_include)
	target_include_directories(playtendeux PRIVATE ${fmt_include})
endif()
if(PLAYTENDEUX_DEBUG)
	target_compile_definitions(playtendeux PRIVATE PLAYTENDEUX_DEBUG)
endif()
# the C++ library's headers read once for all of the app's files, not in each; on Windows posix.h first, which
# every file needs before any header of its own
if(WIN32)
	target_precompile_headers(playtendeux PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/compat/windows/posix.h)
endif()
target_precompile_headers(playtendeux PRIVATE <algorithm> <array> <atomic> <chrono> <cmath> <condition_variable> <cstdint> <cstdio>
	<cstdlib> <cstring> <filesystem> <fstream> <functional> <map> <mutex> <optional> <set> <string> <string_view> <thread>
	<unordered_map> <vector> <fmt/format.h>)
target_link_libraries(playtendeux PRIVATE ${sdl} Vulkan::Headers Freetype::Freetype ZLIB::ZLIB PkgConfig::ZSTD OpenSSL::Crypto turbojpeg Threads::Threads ${CMAKE_DL_LIBS})
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
	target_compile_options(playtendeux PRIVATE -Wall -Wno-unused-parameter -Wno-missing-field-initializers -Wno-unknown-pragmas)
endif()

# its assets beside it, as the console's app has them (tools/pc-assets.py)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_command(TARGET playtendeux POST_BUILD
	COMMAND Python3::Interpreter -B ${ROOT}/tools/pc-assets.py $<TARGET_FILE_DIR:playtendeux> ${CMAKE_CURRENT_SOURCE_DIR}/lang
	COMMENT "The app's assets")

# -- installed: bin/playtendeux, share/playtendeux/assets, and what a Linux desktop lists it by ----

include(GNUInstallDirs)
install(TARGETS playtendeux RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY $<TARGET_FILE_DIR:playtendeux>/assets DESTINATION ${CMAKE_INSTALL_DATADIR}/playtendeux)
if(UNIX AND NOT APPLE AND NOT ANDROID)
	set(app_id io.github.premohq.Playtendeux)
	install(FILES linux/${app_id}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
	install(FILES linux/${app_id}.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
	install(FILES icons/playtendeux.png RENAME ${app_id}.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps)
endif()
