# SPDX-License-Identifier: GPL-3.0-or-later
# Playtendeux on a PC, a Mac or a phone (docs/DESKTOP.md): the launcher and the emulators ported so far,
# built with the system's compiler against SDL3, the system's Vulkan loader and its driver (Nvidia's,
# Mesa's RADV or ANV, MoltenVK on a Mac). The PS5's app is the Makefile's and never comes through here.
#
#   cmake -S desktop -B build/desktop -G Ninja -DCMAKE_BUILD_TYPE=Release
#   cmake --build build/desktop            (make desktop does both)
#   build/desktop/playtendeux [--fullscreen]
#
# SDL3 is the pinned one in .deps/SDL3 (tools/deps.py sdl3), linked in, unless PLAYTENDEUX_SYSTEM_SDL3 takes
# the system's. fmt is header-only: the system's 11 or newer, else the one `make deps` fetched.
cmake_minimum_required(VERSION 3.24)
project(Playtendeux LANGUAGES C CXX)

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

# -- the app -------------------------------------------------------------------------------------

set(launcher_sources
	frontend/shell/hub.cpp frontend/shell/installs.cpp frontend/shell/library.cpp frontend/shell/pages.cpp frontend/shell/settings.cpp
	frontend/shell/consoles.cpp frontend/shell/orbit.cpp frontend/shell/timeline.cpp frontend/shell/launch.cpp frontend/shell/porpoise_rows.cpp
	frontend/shell/emulator_options.cpp
	frontend/shell/switch_extras.cpp frontend/shell/setup.cpp frontend/shell/discover.cpp frontend/shell/shares.cpp frontend/shell/shell.cpp
	frontend/shell/console_menus.cpp frontend/shell/festive.cpp frontend/shell/settings_across.cpp frontend/shell/welcome.cpp frontend/shell/firststart.cpp frontend/shell/whatsnew.cpp frontend/shell/widgets.cpp
	frontend/shell/cheat_rows.cpp
	ui/canvas.cpp ui/feedback.cpp ui/gfx.cpp ui/images.cpp ui/input.cpp ui/qr.cpp ui/text.cpp ui/theme.cpp ui/vkfn.cpp
	app/catalog.cpp app/cheats.cpp app/reports.cpp app/prerelease.cpp app/saves.cpp app/reorganize.cpp app/folders.cpp app/discovery.cpp app/gameinfo.cpp
	app/lang.cpp app/compatibility.cpp app/keyboard.cpp
	frontend/actions.cpp frontend/settings.cpp frontend/sound.cpp frontend/music.cpp
	azahar/library.cpp azahar/controls.cpp azahar/unavailable.cpp
	retro/library.cpp retro/launch.cpp retro/porpoise_settings.cpp retro/porpoise_saves.cpp retro/porpoise_game.cpp retro/porpoise_banner.cpp
	retro/porpoise_disc.cpp
	melonds/library.cpp melonds/unavailable.cpp
	eden/library.cpp eden/nx_files.cpp eden/controls.cpp eden/extras.cpp eden/save_transfer.cpp
	ps5/pad.cpp ps5/log.cpp ps5/notify.cpp)
set(desktop_sources
	desktop/main.cpp desktop/window.cpp desktop/host.cpp desktop/paths.cpp desktop/system.cpp desktop/audio.cpp desktop/pad.cpp
	desktop/privilege.cpp desktop/unported.cpp)
list(TRANSFORM launcher_sources PREPEND ${ROOT}/port/)
list(TRANSFORM desktop_sources PREPEND ${ROOT}/port/)

add_executable(playtendeux WIN32 ${launcher_sources} ${desktop_sources})
target_compile_definitions(playtendeux PRIVATE PLAYTENDEUX_DESKTOP FMT_HEADER_ONLY "PS5CEMU_VERSION=\"${PLAYTENDEUX_VERSION}\"")
target_include_directories(playtendeux PRIVATE
	${ROOT}/port/desktop/compat # FreeBSD's pthread_np.h, before the system's
	${ROOT}/port ${ROOT}/port/app
	${PLAYTENDEUX_DEPS}/rapidjson/include ${PLAYTENDEUX_DEPS}/reshade/deps/stb ${PLAYTENDEUX_DEPS}/dr_libs)
if(fmt_include)
	target_include_directories(playtendeux PRIVATE ${fmt_include})
endif()
if(PLAYTENDEUX_DEBUG)
	target_compile_definitions(playtendeux PRIVATE PLAYTENDEUX_DEBUG)
endif()
target_link_libraries(playtendeux PRIVATE ${sdl} Vulkan::Headers Freetype::Freetype ZLIB::ZLIB PkgConfig::ZSTD OpenSSL::Crypto turbojpeg Threads::Threads ${CMAKE_DL_LIBS})
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
	target_compile_options(playtendeux PRIVATE -Wall -Wno-unused-parameter -Wno-missing-field-initializers -Wno-unknown-pragmas)
endif()

# its assets beside it, as the console's app has them (tools/desktop-assets.py)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_command(TARGET playtendeux POST_BUILD
	COMMAND Python3::Interpreter -B ${ROOT}/tools/desktop-assets.py $<TARGET_FILE_DIR:playtendeux>
	COMMENT "The app's assets")

# -- installed: bin/playtendeux, share/playtendeux/assets, and what a Linux desktop lists it by ----

include(GNUInstallDirs)
install(TARGETS playtendeux RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY $<TARGET_FILE_DIR:playtendeux>/assets DESTINATION ${CMAKE_INSTALL_DATADIR}/playtendeux)
if(UNIX AND NOT APPLE AND NOT ANDROID)
	set(app_id io.github.premohq.Playtendeux)
	install(FILES ${ROOT}/desktop/linux/${app_id}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
	install(FILES ${ROOT}/desktop/linux/${app_id}.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
	install(FILES ${ROOT}/desktop/linux/${app_id}.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps)
endif()
