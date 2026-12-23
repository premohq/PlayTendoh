# SPDX-License-Identifier: GPL-3.0-or-later
# Playtendeux on the Switch 2 (docs/SWITCH2.md): the launcher and the emulators ported so far, as homebrew
# for the Homebrew Menu (playtendeux.nro), built with devkitPro's devkitA64 against libounce (libnx for the
# Switch 2) through its CMake toolchain, with OunceVK, the Vulkan driver, linked in. desktop/CMakeLists.txt
# is a computer's; the PS5's app is the Makefile's and never comes through here.
#
#   tools/build-switch2.sh            (make switch2: libounce and OunceVK at their pins, then this)
#   build/switch2/app/playtendeux.nro  to sdmc:/switch/playtendeux.nro
cmake_minimum_required(VERSION 3.24)
project(Playtendeux LANGUAGES C CXX)

if(NOT NINTENDO_SWITCH2)
	message(FATAL_ERROR "the Switch 2's build: configure with libounce's toolchain (tools/build-switch2.sh does)")
endif()

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release)
endif()

# the version: the Makefile's, as the console's app has it
file(STRINGS ${ROOT}/Makefile version_line REGEX "^VERSION := ")
string(REGEX REPLACE "^VERSION := *([^ ]+).*" "\\1" PLAYTENDEUX_VERSION "${version_line}")

set(PLAYTENDEUX_DEPS ${ROOT}/.deps CACHE PATH "The folder tools/deps.py fetched into")
set(OUNCEVK ${ROOT}/build/switch2/ouncevk CACHE PATH "OunceVK: lib/libouncevk.a and include/vulkan (tools/build-ouncevk.sh)")

# -- what it is built with -------------------------------------------------------------------------

# fmt is header-only: the one `make deps` fetched, as the desktop's falls back to
file(GLOB pacbrew_fmt ${PLAYTENDEUX_DEPS}/pacbrew-*/opt/ps5-payload-sdk/target/user/homebrew/include/fmt)
if(NOT pacbrew_fmt)
	message(FATAL_ERROR "fmt: `python3 -B tools/deps.py fetch pacbrew`")
endif()
list(GET pacbrew_fmt 0 pacbrew_fmt)
set(fmt_include ${CMAKE_BINARY_DIR}/include)
file(MAKE_DIRECTORY ${fmt_include})
file(CREATE_LINK ${pacbrew_fmt} ${fmt_include}/fmt SYMBOLIC)

# -- the app -------------------------------------------------------------------------------------

# the launcher: desktop/CMakeLists.txt's launcher_sources, the same files
set(launcher_sources
	frontend/shell/hub.cpp frontend/shell/installs.cpp frontend/shell/library.cpp frontend/shell/pages.cpp frontend/shell/settings.cpp
	frontend/shell/consoles.cpp frontend/shell/orbit.cpp frontend/shell/timeline.cpp frontend/shell/launch.cpp frontend/shell/porpoise_rows.cpp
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
# the Switch 2's answers to the PS5's calls, as port/desktop's are a computer's
set(switch2_sources
	switch2/main.cpp switch2/window.cpp switch2/host.cpp switch2/system.cpp switch2/audio.cpp switch2/pad.cpp switch2/privilege.cpp
	switch2/installed.cpp switch2/unported.cpp)
list(TRANSFORM launcher_sources PREPEND ${ROOT}/port/)
list(TRANSFORM switch2_sources PREPEND ${ROOT}/port/)

add_executable(playtendeux ${launcher_sources} ${switch2_sources})
target_compile_definitions(playtendeux PRIVATE PLAYTENDEUX_SWITCH2 FMT_HEADER_ONLY "PS5CEMU_VERSION=\"${PLAYTENDEUX_VERSION}\"")
target_include_directories(playtendeux PRIVATE
	${ROOT}/port/desktop/compat # FreeBSD's pthread_np.h, as the desktop has it
	${ROOT}/port ${ROOT}/port/app ${fmt_include} ${OUNCEVK}/include
	${DEVKITPRO}/portlibs/switch/include ${DEVKITPRO}/portlibs/switch/include/freetype2
	${PLAYTENDEUX_DEPS}/rapidjson/include ${PLAYTENDEUX_DEPS}/reshade/deps/stb ${PLAYTENDEUX_DEPS}/dr_libs)
target_compile_options(playtendeux PRIVATE -Wall -Wno-unused-parameter -Wno-missing-field-initializers -Wno-unknown-pragmas
	-ffunction-sections -fdata-sections)
target_link_directories(playtendeux PRIVATE ${OUNCEVK}/lib ${DEVKITPRO}/portlibs/switch/lib)
target_link_options(playtendeux PRIVATE -Wl,--gc-sections)
# Vulkan is OunceVK's (its libvulkan.a names libouncevk.a); the Switch portlibs' FreeType (with HarfBuzz and
# its own), zstd and TurboJPEG
target_link_libraries(playtendeux PRIVATE vulkan freetype harfbuzz png bz2 z zstd turbojpeg)

# its assets in its RomFS, as the desktop's are beside it (tools/desktop-assets.py): romfs:/assets
set(romfs ${CMAKE_BINARY_DIR}/romfs)
file(MAKE_DIRECTORY ${romfs})
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_command(TARGET playtendeux POST_BUILD
	COMMAND Python3::Interpreter -B ${ROOT}/tools/desktop-assets.py ${romfs}
	COMMENT "The app's assets")

# the Homebrew Menu's tile (a 256 x 256 JPEG of the app's icon) and title
add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/icon.jpg
	COMMAND Python3::Interpreter -B -c "import sys; from PIL import Image; Image.open(sys.argv[1]).convert('RGB').resize((256, 256), Image.LANCZOS).save(sys.argv[2], quality=92)"
		${ROOT}/sce_sys/icon0.png ${CMAKE_BINARY_DIR}/icon.jpg
	DEPENDS ${ROOT}/sce_sys/icon0.png
	COMMENT "The Homebrew Menu's tile"
	VERBATIM)
nx_generate_nacp(OUTPUT playtendeux.nacp NAME "Playtendeux" AUTHOR "Playtendeux" VERSION "${PLAYTENDEUX_VERSION}")
nx_create_nro(playtendeux ICON ${CMAKE_BINARY_DIR}/icon.jpg NACP playtendeux.nacp ROMFS ${romfs})
