# Playtendeux on the Switch 2

Started 9 December 2026, as the desktop's is ([DESKTOP.md](DESKTOP.md)): a build of the app for the
**Switch 2, as homebrew**, with what only the PS5 has taken out of it. The same app as on the console:
its launcher, library, in-game menus, settings and saves; its Switch and Switch 2 sides start the games
installed on the console, and the other sides' emulators are the ones the Switch 2 can run. This page is
the plan, and what is done so far. **Nothing of it has run on a console yet.**

## How: the PS5's calls, answered by the Switch 2

As on the desktop, the app's own code is kept as it is and each of the PS5's calls has a Switch 2 answer
(`port/switch2`, beside `port/desktop`), with [libounce](https://github.com/ouncebrew/libounce), libnx for
the Switch 2. The PS5 build is not changed by any of it: a Switch 2 file is compiled only into the Switch 2
build.

| On the PS5 | On the desktop | On the Switch 2 |
|---|---|---|
| VideoOut's display surface (`ps5vk`), through the app's own RADV | a window's Vulkan surface (SDL3), the system's driver | the app's window (`VK_NN_vi_surface` on libnx's default NWindow) at 1920 x 1080, through OunceVK linked in (`window.cpp`) |
| `ps5display`: 3840 x 2160 at the TV's refresh, frame pacing, 120 Hz | the window's size and the monitor's refresh | 60 Hz, docked or in hand; the console scales the picture |
| The DualSense (`ps5pad`: scePad) | SDL3's gamepads, and the keyboard | the console's controllers (`pad.cpp`): the Joy-Con on the console or apart, a Pro Controller, up to four players, their rumble; motion not yet |
| AudioOut (`sceAudioOut*`) | an SDL3 audio stream | the console's audio out (audout), the ports mixed into it (`audio.cpp`) |
| The kernel's time, sleep and thread priorities | the C++ clock, `nanosleep`, nothing | the console's tick, its sleep, nothing (`system.cpp`) |
| The system's language and user name | the desktop's locale, the user's name | the console's language, the account's nickname for player 1 |
| `/data` and `/app0` (`port/app/paths.h`) | the user's app data folder | the same paths on the SD card (`/data/playtendeux` and the systems' folders beside it), the app's assets in its RomFS |
| The HEN, the elevation helper | nothing to ask | homebrew's own: the SD card; JIT memory from kaiHEN, not linked yet |
| LoadExec into another program (Eden, Lichii, Porpoise, ES-DE) | a child process | the console's own launch, for its own games (below); none for the rest yet |
| The PS5's notifications | the launcher's own toasts | the same, and the log |

## The console's own games

The Switch and Switch 2 sides list the games installed on the console, as its HOME Menu does: the console's
records of them (ns), each with its name, publisher and version in the console's language and its icon as
its cover; a Switch game's title ID begins 01, a Switch 2 game's 04. Choosing one asks the console to start
it (am's launch of another application), and the app ends so that it can (`installed.cpp`; the Switch
library's side of it is `ps5eden::InstalledGames` in `port/eden/library.h`). No keys, no Eden and no
Lichii. To check on a console: that homebrew under kaiHEN can read the records, and that the game starts
once the app has ended rather than the Homebrew Menu coming back.

## Its words and buttons

As on the desktop, the hints name the buttons as the controller in hand does (`ps5pad::LabelOf`): on the
Switch 2, B, A, Y, X and +. The buttons are by place, as a Nintendo pad's are on a computer: B, at the
bottom, does what Cross does (choose), and A, on the right, what Circle does (back). The sentences that
name the PS5 or the DualSense name "this system" and "your controller" instead (`ps5lang::kOnPs5`, written
beside the PS5's so both are translated); the PS5's own features (Cemu's settings, network shares, the
remote screen, reports) keep their words until they come to the Switch 2.

## The emulators

| System | On the PS5 | On the Switch 2 |
|---|---|---|
| Switch and Switch 2 | Eden and Lichii, programs of their own | the console itself: its installed games (above) |
| The classics (NES to Game & Watch) | libretro cores linked in, `port/libretro` | the same cores built for the Switch 2 (most have a `libnx` platform upstream), the same frontend: **first** |
| DS (melonDS) | in the app, `port/melonds` | the same, its screens and sound through the calls above; its JIT from kaiHEN |
| 3DS (Azahar) | in the app, `patches/azahar` | Azahar's ARM64 build, its JIT from kaiHEN |
| GameCube and Wii (Porpoise X) | a program of its own | Dolphin's ARM64 JIT, through kaiHEN |
| Wii U (Cemu) | the app itself, `patches/cemu` | last: Cemu on ARM |
| EmulationStation | a program of its own, `port/esde` | not planned |

Each is pinned in `tools/deps.json` as now, from its official repository.

## The GPU

The Switch 2's GPU is NVIDIA's (Tegra T239, Ampere), so the PS5's driver, Mihawk-99's RADV (Mesa's driver
for AMD's GPUs), is not ported. ouncebrew's [OunceVK](https://github.com/ouncebrew/ouncevk) is NVK, Mesa's
driver for NVIDIA's GPUs, with a Switch 2 backend, as PS5_Mesa is RADV with a PS5 one: Vulkan 1.4, and GL
through Zink. It is linked into the app as RADV is on the PS5 (Horizon has no Vulkan loader either).

## Building

    make switch2        # build/switch2/app/playtendeux.nro, for sdmc:/switch/
    make ouncevk        # OunceVK alone: build/switch2/ouncevk (make switch2 builds it when it is missing)

`switch2/CMakeLists.txt` builds it with the launcher's sources as `desktop/CMakeLists.txt` lists them,
through libounce's CMake toolchain, and `tools/build-switch2.sh` gets it ready: devkitPro (`DEVKITPRO`) with
devkitA64, devkitpro-cmake, switch-tools and the Switch portlibs; libounce and OunceVK at their pins
(`tools/build-ouncevk.sh`, its own recipe in a container); nothing installed in devkitPro.

## Running it

Homebrew on the Switch 2 needs a console that can be opened: the Homebrew Menu through kaiHEN (hold R as a
game starts), which also gives the emulators their JIT memory. The software exploit for 23.0.1 (ns2jb) is
reported closed in 23.5.0; to check before telling players anything.

## Where it stands

- [x] This plan, and the app built as homebrew (`make switch2`), laid out as the desktop's.
- [ ] On a console: the launcher starts, draws, reads the controllers and the SD card, plays its sounds.
- [ ] The Switch and Switch 2 sides: the console's games listed and started (written, not run).
- [ ] The classics played in it: the libretro frontend on OunceVK, then the cores built for the Switch 2.
- [ ] The DS, the 3DS, the GameCube and Wii (JIT through kaiHEN), the Wii U last.
- [ ] Box art, cheats and updates downloaded (switch-curl), the console's fonts for what Lexend lacks.
- [ ] A package, and the update check for it.
