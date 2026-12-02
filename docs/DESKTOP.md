# Playtendeux on a PC and a Mac

The owner, 30 November 2026: a build of the app for **Linux, Windows and macOS**, on **Nvidia and AMD**
GPUs (Intel's too; on a Mac, Apple's through MoltenVK), with what only the PS5 has taken out of it. The
same app as on the console: its launcher, library, in-game menus, settings and saves, its emulators the
ones each platform runs. This page is the plan, and what is done so far.

## How: the PS5's calls, answered by the desktop

The app's own code talks to the console through a small set of calls, almost all in `port/ps5` and a few
system calls declared where they are used. The desktop build keeps that code as it is and links a
desktop answer to each call instead (`port/desktop`), the way the PC preview already stands in for the
console (`tools/launcher-preview/console.cpp`). The PS5 build is not changed by any of it: a desktop file
is compiled only into the desktop target.

| On the PS5 | Who calls it | On the desktop |
|---|---|---|
| VideoOut's display surface (`ps5vk::CreateDisplaySurface`, `kSurfaceExtensions`, `GetInstanceProcAddr`), through the app's own RADV (`patches/mesa`) | the launcher (`port/frontend/shell/host_ps5.cpp`), the DS's and the classics' screens (`port/melonds/screens.cpp`), Cemu's and Azahar's renderers | a window's Vulkan surface (SDL3), through the system's Vulkan loader and its driver: Nvidia's, Mesa's RADV or ANV, MoltenVK |
| `ps5display`: 3840 x 2160 at the TV's refresh, frame pacing, 120 Hz | the launcher, the screens, Cemu | the window's size and the monitor's refresh |
| The DualSense (`ps5pad`: scePad, its touchpad, motion, light bar, vibration, the speaker) | everything | SDL3's gamepads (a DualSense's touchpad, motion, light and rumble included), and the keyboard |
| AudioOut (`sceAudioOut*`) | the launcher's sound, the classics, the DS, Azahar's sink, Cemu's PS5AudioAPI | an SDL3 audio stream behind the same calls |
| The kernel's time, sleep and thread priorities (`sceKernelGetProcessTime`, `sceKernelUsleep`, `scePthread*`) | the menus, the DS, the classics | the C++ clock, `nanosleep`, nothing |
| The system's language and user name (`sceSystemService*`, `sceUserService*`) | the menus' language, the DS's firmware name | the desktop's locale, the user's name |
| `/data`, `/app0`, the sandbox's `download0` (`port/app/paths.h`) | everything | the user's app data folder (`~/.local/share/playtendeux`, `%APPDATA%\Playtendeux`, `~/Library/Application Support/Playtendeux`) and the program's own folder |
| The HEN, the elevation helper, the file modes' walk (`port/ps5/privilege.cpp`, `app/file_modes.h`) | the start | nothing to ask: everything is reachable |
| LoadExec into another program (Eden, Lichii, Porpoise, ES-DE, the N64's and NES's programs) and back (`ps5emu::LoadExecApp`) | the Switch, Switch 2, GameCube and Wii sides | a child process, the launcher waiting for it |
| The PS5's notifications, the splash screen, the crash handler, the TSC clocks, thread pinning, the link's wraps (`tools/link.sh`) | the start, the reports | the launcher's own toasts; nothing |

## The emulators

| System | On the PS5 | On the desktop |
|---|---|---|
| The classics (NES to Game & Watch) | libretro cores linked in, `port/libretro` | the same cores built for the PC (`LIBRETRO_HOST=1 tools/build-libretro.py`, as `tools/tests/test-cores.sh` already runs them), the same frontend: **first** |
| DS (melonDS) | in the app, `port/melonds` | the same: its screens and sound go through the calls above |
| 3DS (Azahar) | in the app, `patches/azahar` | Azahar's own desktop backends (SDL input, cubeb, its Vulkan WSI) with the port's in-game menu |
| Wii U (Cemu) | the app itself, `patches/cemu` | Cemu's own desktop build (wxWidgets off), its window the app's, with the port's in-game menu and graphic packs |
| Switch (Eden) | a program of its own, `patches/eden` | Eden's desktop build, started as a child process with the launcher's request |
| Switch 2 (Lichii) | a program of its own, `patches/eglantine` | Lichii's PC build, as the Switch's; Phononenom's to say |
| GameCube and Wii (Porpoise X) | a program of its own | Dolphin's desktop build, or Porpoise X's PC build, as a child process |
| EmulationStation | a program of its own, `port/esde` | ES-DE's desktop build, as a child process |

Each is pinned in `tools/deps.json` as now, from its official repository; a PS5 patch that is not about
the PS5 (the in-game menu's hooks, graphic packs, saves' places) is kept, and the PS5's own (VideoOut,
AudioOut, its JIT memory, the driver's clock) is left out of the desktop's series.

## GPUs

Everything draws with Vulkan 1.1 and nothing vendor's own: Nvidia's driver on Linux and Windows, Mesa's
RADV and ANV on Linux, AMD's and Intel's on Windows, MoltenVK on a Mac (Apple's GPUs, and AMD's in Intel
Macs). The PS5's own driver (RADV-PS5, `patches/mesa`) stays the PS5's. Where the PS5 port relies on what
only RADV gives (the frame's draws submitted on its own thread, the TSC clock), the desktop takes the
upstream path.

## Building

    make desktop        # build/desktop/playtendeux, on Linux (clang or gcc, CMake, Vulkan's headers)

`desktop/CMakeLists.txt` builds it, with SDL3 from its official repository at the commit `tools/deps.json`
pins. Windows (Visual Studio's clang-cl, or MinGW) and macOS (Xcode's clang, MoltenVK) build from the same
file once each part above has its desktop answer; nothing of theirs is built yet.

## Its folders

The same as the console's, in the platform's data folder (`PLAYTENDEUX_HOME` for another): its `data/playtendeux`
is the one folder (`roms/`, `saves/`, `mods/`, `system/`, `cores/`, `launcher/`: [One folder](SYSTEM-FOLDERS.md)),
made at the first start, and a computer's disks, its own folders of games (ROMs, Games, Emulation,
Downloads...) and other emulators' keys and BIOS folders are where finding games looks.

## Where it stands

- [x] This plan.
- [ ] The launcher in a window on Linux, with a gamepad and the keyboard, its settings and libraries real.
- [ ] The classics played in it.
- [ ] The DS.
- [ ] The 3DS, the Wii U, then the programs of their own (Switch, GameCube and Wii, Switch 2, ES-DE).
- [ ] Windows, then macOS.
- [ ] A package for each, and the update check per platform.
