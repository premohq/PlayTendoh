# PlayTendeux for PC

An app of its own for Windows and Linux, built from the PS5 version's code: the same launcher, library,
settings, saves and in-game menu, with each system's emulator as its own project makes it for a PC. It has
its own start, window, controllers, sound, folders, words and settings (`pc/`), and nothing of the PS5's
system in it. macOS is not built, and nothing here promises it.

## Building

    python tools/pc.py build        # build/pc: PlayTendeux.exe on Windows, playtendeux on Linux
    python tools/pc.py run          # the same, then starts it

On Windows the compiler is [MSYS2](https://www.msys2.org)'s UCRT64. The packages each system needs are at the
top of [tools/pc.py](../tools/pc.py). The first build fetches and builds every emulator, and takes hours; one
after it builds what changed. `PC_JOBS=4` uses four of the processor's threads. `PC_DEBUG=1` with
`--debug` makes a development build, whose frames a script can take (`port/devloop/grab.h`,
`PLAYTENDEUX_SCRIPT` in `pc/src/script.cpp`).

Eden's source is an archive its server refuses programs today. A copy with the SHA-256 in `tools/deps.json`
in the downloads' cache is used; without one, a clean build stops there and says so.

## Bringing in the PS5 version's changes

    python tools/pc.py sync         # merges nightly, checks, builds

The PC app is not a copy: `port/`'s files are built into it as they are, so a change to the launcher, a menu
or a setting is in the PC app at its next build. What could go wrong is a change the PC has no answer to, and
`python tools/pc.py check` ([tools/pc-check.py](../tools/pc-check.py)) fails on each, by name:

- a file of `port/` that the PC app neither builds nor says why not;
- a PS5 system call in a file both build, which `pc/src` does not answer;
- a sentence that names the PS5, the DualSense or a button of its, with no words of the PC's own;
- a folder of the PS5's written into the code;
- a system, page, setting or row of the in-game menu that [pc/parity.json](../pc/parity.json) does not name.

`pc/parity.json` is the list of all of it: `done`, `not` on a PC by nature and why, or `missing` and what.
`tools/pc-check.py --write` makes [docs/PC-PARITY.md](PC-PARITY.md) of it.

It is one repository and one branch to merge, not a second repository, because the shared code is most of the
app: a copy would have to be brought up to date by hand, file by file.

## The seam

| What | On the PS5 | On a PC |
|---|---|---|
| What differs between the platforms, behind one small interface | `port/platform/platform_console.h` | `port/platform/platform.h`, answered in `pc/src` |
| The start and the loop between launcher and game | `port/main_ps5.cpp` | `pc/src/main.cpp` |
| The window, its size, full screen, several monitors | VideoOut | `pc/src/window.cpp` (SDL3), `pc/src/windows.cpp` |
| Controllers, keyboard, mouse and their button names | the DualSense | `pc/src/pad.cpp`, `controllers.cpp`, `pointer.cpp`, `touch.cpp` |
| Sound | AudioOut | `pc/src/audio.cpp` |
| Folders | `/data/playtendeux` | `pc/src/paths.cpp`: `PlayTendeux` in the player's own folder, `PlayTendeux data` beside the program for a portable copy, or `PLAYTENDEUX_HOME` |
| Settings of the platform's own, and those it does without | | `pc/src/own_settings.cpp` |
| Words that name the platform | `port/lang` | `pc/lang`, keyed by the same English |

`PLAYTENDEUX_DESKTOP` is defined in the PC build alone. The PS5's build has none of `pc/`.

## The emulators

Each is its own project's source at a commit pinned in `tools/deps.json`. `tools/pc-emulators.py` puts on it
those of the PS5's patches that make it Playtendeux's or fix a game, and then the PC's own
(`patches/<name>-pc`). What the PS5's patches do for its memory, driver and display is left out: an emulator
starts from its project's own defaults for a PC.

| System | Emulator | In the PC app as |
|---|---|---|
| Wii U | Cemu | part of the app (`pc/cemu`) |
| 3DS | Azahar | part of the app (`pc/azahar`) |
| DS | melonDS | part of the app (`pc/melonds`) |
| GameCube, Wii | Porpoise X, with Dolphin | libraries in `retro/porpoise` (`pc/porpoise`) |
| Switch | Eden | a library in `eden` (`pc/eden`) |
| Switch 2 | Lichii | a library in `lichii`, with the same front end (`pc/eden`) |
| The classics | their libretro cores | a library each in `cores` (`tools/pc-cores.py`) |

To change an emulator's code: change it in `build/pc-emulators/<name>`, build, then
`python tools/pc-emulators.py export <name>` writes the patch.

A second Wii U, GameCube or Wii game starts the app over for it: their emulators play one game a process.

## Games, keys and firmware

Playtendeux's folder has a place for each: `roms/<system>`, `system/switch/keys` and `firmware`,
`system/switch2/keys` and `firmware` (the Switch 2 side uses the Switch's keys where it has none of its own),
`saves/<system>`, `mods/<system>`. The player's keys, firmware and BIOS files come from their own consoles;
the app has none, and says which are missing. Switch homebrew (`.nro`) starts without keys.

Lichii's own project asks for 16 GB of memory for Switch 2 games, and recommends 32 GB.

## Where it stands

Tried on Windows 11 with an NVIDIA GPU, by script, with homebrew and test ROMs that are free to use:

- [x] The launcher, its settings and libraries, with keyboard, mouse and controllers.
- [x] Wii U, 3DS, DS, GameCube, Wii, Switch and Switch 2 each start a program, show its picture, take the
  controller, open the in-game menu, and go back to the library.
- [x] The classics: NES, SNES, Game Boy, Game Boy Color, Game Boy Advance, Super Game Boy, Pokémon mini,
  Nintendo 64 and Virtual Boy.
- [ ] Games a player owns: no commercial game, key or firmware was used for any of it.
- [ ] What `pc/parity.json` has as `missing`: built and not tried, or not there yet (frame generation, the remote
  touch screen, network shares, Eden's rooms, the Switch's keyboard on the screen, ES-DE, the app's own updates).
- [ ] Linux: the same code, not built with the emulators yet.
- [ ] A package for each, with every licence in it, and a check for updates.
