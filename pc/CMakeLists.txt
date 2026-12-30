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

# downloads and RetroAchievements; games in archives; box art's pictures
find_package(CURL REQUIRED)
find_package(LibArchive REQUIRED)
find_package(PNG REQUIRED)
# libzip as pinned and no more of it than the app reads: .zip files, neither encrypted nor packed another way
foreach(part COMMONCRYPTO GNUTLS MBEDTLS OPENSSL WINDOWS_CRYPTO BZIP2 LZMA ZSTD FDOPEN)
	set(ENABLE_${part} OFF CACHE BOOL "" FORCE)
endforeach()
foreach(part BUILD_TOOLS BUILD_REGRESS BUILD_OSSFUZZ BUILD_EXAMPLES BUILD_DOC LIBZIP_DO_INSTALL BUILD_SHARED_LIBS)
	set(${part} OFF CACHE BOOL "" FORCE)
endforeach()
add_subdirectory(${PLAYTENDEUX_DEPS}/libzip-1.11.4 libzip EXCLUDE_FROM_ALL)

# RetroAchievements' client, as the console's app builds it (port/CMakeLists.txt)
set(RCHEEVOS ${PLAYTENDEUX_DEPS}/rcheevos)
file(GLOB rcheevos_sources ${RCHEEVOS}/src/rcheevos/*.c ${RCHEEVOS}/src/rapi/*.c)
add_library(rcheevos STATIC EXCLUDE_FROM_ALL ${rcheevos_sources} ${RCHEEVOS}/src/rc_client.c ${RCHEEVOS}/src/rc_compat.c ${RCHEEVOS}/src/rc_util.c
	${RCHEEVOS}/src/rc_version.c ${RCHEEVOS}/src/rc_libretro.c ${RCHEEVOS}/src/rhash/hash.c ${RCHEEVOS}/src/rhash/hash_rom.c ${RCHEEVOS}/src/rhash/md5.c)
target_include_directories(rcheevos SYSTEM PUBLIC ${RCHEEVOS}/include ${RCHEEVOS}/src)
target_include_directories(rcheevos PRIVATE ${PLAYTENDEUX_DEPS}/libretro/libretro-common/include)
target_compile_definitions(rcheevos PUBLIC RC_CLIENT_SUPPORTS_HASH PRIVATE RC_DISABLE_LUA RC_HASH_NO_DISC RC_HASH_NO_ENCRYPTED RC_HASH_NO_ZIP)
target_compile_options(rcheevos PRIVATE -w)

# Dear ImGui, the in-game menu's drawing and Cemu's (its Vulkan backend: Cemu's)
set(IMGUI ${PLAYTENDEUX_DEPS}/imgui)
add_library(imgui STATIC EXCLUDE_FROM_ALL ${IMGUI}/imgui.cpp ${IMGUI}/imgui_draw.cpp ${IMGUI}/imgui_tables.cpp ${IMGUI}/imgui_widgets.cpp)
target_include_directories(imgui SYSTEM PUBLIC ${IMGUI})
target_compile_definitions(imgui PUBLIC IMGUI_USE_WCHAR32) # the controllers' buttons in its fonts (pc/ui/prompts.ttf)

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

# The emulators that are not libretro cores, built beside this from their own trees by tools/pc-emulators.py with the
# app's files that use them (pc/cemu, pc/melonds, pc/azahar): their libraries, and what those are built on
set(PLAYTENDEUX_EMULATORS ${ROOT}/build/pc-emulators CACHE PATH "The folder tools/pc-emulators.py built the emulators in")
set(emulators)
foreach(library
		cemu-build/src/playtendeux/PlaytendeuxCemu cemu-build/src/Cafe/CemuCafe cemu-build/src/Cemu/CemuComponents cemu-build/src/input/CemuInput
		cemu-build/src/audio/CemuAudio cemu-build/src/config/CemuConfig cemu-build/src/util/CemuUtil cemu-build/src/Common/CemuCommon
		cemu-build/src/imgui/imguiImpl cemu-build/src/resource/CemuResource cemu-build/dependencies/ih264d/ih264d cemu-build/dependencies/ZArchive/zarchive
		melonds-build/external_frontend/PlaytendeuxMelonDS melonds-build/src/core melonds-build/src/teakra/src/teakra
		azahar-build/src/external_frontend/PlaytendeuxAzahar azahar-build/src/core/citra_core azahar-build/src/video_core/video_core
		azahar-build/src/audio_core/audio_core azahar-build/src/input_common/input_common azahar-build/src/network/network
		azahar-build/src/common/citra_common azahar-build/externals/dynarmic/src/dynarmic/dynarmic azahar-build/externals/dynarmic/externals/mcl/src/mcl
		azahar-build/externals/dynarmic/externals/zydis/Zydis azahar-build/externals/dynarmic/externals/zydis/zycore/Zycore
		azahar-build/externals/cryptopp/cryptopp azahar-build/externals/enet/enet azahar-build/externals/faad2/faad2
		azahar-build/externals/boost_iostreams azahar-build/externals/boost_serialization azahar-build/externals/zstd_seekable
		azahar-build/externals/lodepng/lodepng azahar-build/externals/sirit/sirit/src/sirit azahar-build/externals/soundtouch/SoundTouch
		azahar-build/externals/teakra/src/teakra azahar-build/externals/xxHash/cmake_unofficial/xxhash)
	get_filename_component(name ${library} NAME)
	get_filename_component(folder ${library} DIRECTORY)
	set(file ${PLAYTENDEUX_EMULATORS}/${folder}/lib${name}.a)
	if(NOT EXISTS ${file})
		message(FATAL_ERROR "An emulator is not built (${file}): python tools/pc.py build does it all")
	endif()
	list(APPEND emulators ${file})
endforeach()
foreach(name glslang MachineIndependent GenericCodeGen OSDependent SPIRV)
	list(APPEND emulators ${PLAYTENDEUX_EMULATORS}/glslang/lib/lib${name}.a)
endforeach()
find_package(OpenSSL REQUIRED COMPONENTS SSL Crypto)
find_package(pugixml REQUIRED)
pkg_check_modules(LIBUSB REQUIRED IMPORTED_TARGET libusb-1.0)
find_package(Boost REQUIRED COMPONENTS program_options nowide)

if(WIN32)
	set(FILESYSTEM ${PLAYTENDEUX_DEPS}/filesystem/filesystem.hpp)
	set(OUT ${CMAKE_BINARY_DIR}/include/ghc/filesystem.hpp)
	include(windows/filesystem.cmake) # std::filesystem with UTF-8 paths and '/'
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
	azahar/library.cpp azahar/controls.cpp
	retro/library.cpp retro/launch.cpp retro/porpoise_settings.cpp retro/porpoise_saves.cpp retro/porpoise_game.cpp retro/porpoise_banner.cpp
	retro/porpoise_disc.cpp
	app/achievements.cpp app/boxart.cpp app/cheat_fetch.cpp app/compat_fetch.cpp app/game_archives.cpp app/shots.cpp
	app/mods.cpp app/pack_updates.cpp app/wiiu_archives.cpp
	libretro/devices.cpp libretro/game.cpp libretro/session.cpp
	melonds/archive.cpp melonds/library.cpp melonds/screen_place.cpp melonds/screens.cpp
	eden/library.cpp eden/launch.cpp eglantine/launch.cpp eden/nx_files.cpp eden/controls.cpp eden/extras.cpp eden/save_transfer.cpp
	ps5/pad.cpp ps5/log.cpp)
set(pc_sources
	main.cpp window.cpp pointer.cpp script.cpp host.cpp paths.cpp folders.cpp system.cpp audio.cpp pad.cpp controllers.cpp options.cpp own_settings.cpp porpoise.cpp eden.cpp privilege.cpp touch.cpp unported.cpp
	cores.cpp crash.cpp fmt.cpp net.cpp)
if(WIN32)
	list(APPEND pc_sources windows.cpp ../windows/posix.cpp)
endif()
list(TRANSFORM launcher_sources PREPEND ${ROOT}/port/)
list(TRANSFORM pc_sources PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/src/)

add_executable(playtendeux WIN32 ${launcher_sources} ${pc_sources})
if(WIN32)
	# its icon, name, publisher and version, and the manifest (UTF-8 paths, each monitor's scale)
	set(ICON ${CMAKE_CURRENT_SOURCE_DIR}/icons/playtendeux.ico)
	set(CEMU ${PLAYTENDEUX_DEPS}/Cemu)
	set(MANIFEST ${CMAKE_BINARY_DIR}/playtendeux.manifest)
	string(REPLACE "." "," VERSION_COMMAS ${PLAYTENDEUX_VERSION})
	configure_file(windows/playtendeux.manifest ${MANIFEST} @ONLY)
	configure_file(windows/playtendeux.rc ${CMAKE_BINARY_DIR}/playtendeux.rc @ONLY)
	target_sources(playtendeux PRIVATE ${CMAKE_BINARY_DIR}/playtendeux.rc)
	set_target_properties(playtendeux PROPERTIES OUTPUT_NAME PlayTendeux)
	target_include_directories(playtendeux BEFORE PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/compat/windows ${CMAKE_BINARY_DIR}/include)
	target_compile_definitions(playtendeux PRIVATE _FILE_OFFSET_BITS=64 _POSIX_THREAD_SAFE_FUNCTIONS _WIN32_WINNT=0x0A00)
	set(windows_libraries ws2_32 mswsock shell32 ole32 iphlpapi gdi32 bthprops dbghelp psapi winmm ntdll onecore) # after the emulators', which use them
endif()
target_compile_definitions(playtendeux PRIVATE PLAYTENDEUX_DESKTOP FMT_HEADER_ONLY "PS5CEMU_VERSION=\"${PLAYTENDEUX_VERSION}\"")
target_include_directories(playtendeux PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/compat # FreeBSD's pthread_np.h, before the system's
	${ROOT}/port ${ROOT}/port/app
	${PLAYTENDEUX_DEPS}/rapidjson/include ${PLAYTENDEUX_DEPS}/reshade/deps/stb ${PLAYTENDEUX_DEPS}/dr_libs
	${PLAYTENDEUX_DEPS}/libretro/libretro-common/include)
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
target_link_libraries(playtendeux PRIVATE ${sdl} Vulkan::Headers Freetype::Freetype ZLIB::ZLIB PkgConfig::ZSTD OpenSSL::Crypto turbojpeg
	LibArchive::LibArchive PNG::PNG libzip::zip rcheevos Threads::Threads ${CMAKE_DL_LIBS}
	-Wl,--start-group ${emulators} imgui -Wl,--end-group CURL::libcurl OpenSSL::SSL pugixml::pugixml PkgConfig::LIBUSB Boost::program_options Boost::nowide
	${windows_libraries})
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
	target_compile_options(playtendeux PRIVATE -Wall -Wno-unused-parameter -Wno-missing-field-initializers -Wno-unknown-pragmas)
endif()

# its assets and its emulators' libraries beside it, as the console's app has them (tools/pc-assets.py), looked at
# in every build: a library is made again without the app being linked again
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_target(playtendeux_assets ALL
	COMMAND Python3::Interpreter -B ${ROOT}/tools/pc-assets.py $<TARGET_FILE_DIR:playtendeux> ${CMAKE_CURRENT_SOURCE_DIR}/lang
	COMMENT "The app's assets")
add_dependencies(playtendeux_assets playtendeux)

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
