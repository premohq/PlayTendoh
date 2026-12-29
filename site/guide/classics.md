# The classics

The older Nintendo systems play on libretro cores built into Playtendeux, each on a side of its own with
the same Library, settings and in-game menu as the others, plus CRT filters, the cores' own options,
RetroAchievements and cheats.

## In the bar {#turn-on}

Each classic system shows up in the bar as soon as Playtendeux finds its games. Before that, or if you hid
one, **Settings > Launcher > Systems** has a switch for each (N64, NES, GB, GBC, GBA, SNES and the rest).

![Settings > Launcher > Systems: GameCube, Wii and every classic, each with a switch.](img/systems.jpg)

## What you need {#what-you-need}

- **Your games**, dumped from your own cartridges and disks.
- A **BIOS** only for the Famicom Disk System, the Satellaview, the 64DD and the Sufami Turbo ([below](#bios)).

## Every system's folder {#games}

| System | Games folder | Formats | Core |
|---|---|---|---|
| Nintendo 64 | `/data/playtendeux/roms/n64` | `.z64`, `.n64`, `.v64`, `.rom`, `.zip` | ParaLLEl-N64 |
| iQue Player | `/data/playtendeux/roms/ique` | decrypted iQue games: `.z64`, `.n64`, `.v64`, `.zip` | ParaLLEl-N64 |
| 64DD | `/data/playtendeux/roms/n64dd` | disks: `.ndd`, `.zip` | ParaLLEl-N64 |
| NES | `/data/playtendeux/roms/nes` | `.nes`, `.unf`, `.unif`, `.fds`, `.zip`, `.7z` | Mesen |
| Famicom Disk System | `/data/playtendeux/roms/fds` | `.fds` | Mesen |
| VS. System | `/data/playtendeux/roms/vs` | `.nes`, `.zip`, `.7z` | Mesen |
| Super Nintendo | `/data/playtendeux/roms/snes` | `.sfc`, `.smc`, `.swc`, `.fig`, `.bs`, `.st`, `.zip`, `.7z` | Mesen-S |
| Satellaview | `/data/playtendeux/roms/satellaview` | `.bs` | Mesen-S |
| Game Boy | `/data/playtendeux/roms/gb` | `.gb`, `.zip`, `.7z` | mGBA |
| Game Boy Color | `/data/playtendeux/roms/gbc` | `.gbc`, `.zip`, `.7z` | mGBA |
| Super Game Boy | `/data/playtendeux/roms/sgb` | `.gb`, `.gbc`, `.zip`, `.7z` | mGBA |
| Game Boy Advance | `/data/playtendeux/roms/gba` | `.gba`, `.zip`, `.7z` | mGBA |
| Virtual Boy | `/data/playtendeux/roms/vb` | `.vb`, `.vboy`, `.zip`, `.7z` | Beetle VB |
| Pokémon mini | `/data/playtendeux/roms/pokemini` | `.min` | PokeMini |
| Game & Watch | `/data/playtendeux/roms/gw` | `.mgw` | gw-libretro |

Each side's **Settings > Game files** says its folder, and can choose another, a
[network share](files.md#network-shares) too. A game in a `.zip` or `.7z` is one game an archive.

Saves are in `/data/playtendeux/saves/<console>`, save states in its `states`, cheats in
`/data/playtendeux/mods/<console>/cheats`. An install from before that kept its folders, and the folders the
standalone N64, NES, Game Boy and GBA apps use too (`/data/PS5N64`, `PS5NES`, `PS5GBC`, `PS5GBA`), go on
using them: **Settings > Game files > One folder** shows where each system's saves are
([an install from before](files.md#older-install)).

## BIOS files {#bios}

Each goes in that system's folder in **`/data/playtendeux/system`**, dumped from your own console:

| System | File | Needed? |
|---|---|---|
| Famicom Disk System | `disksys.rom` (8 KB) in `/data/playtendeux/system/fds` | **Yes** |
| Satellaview | `BS-X.bin` in `/data/playtendeux/system/satellaview` | **Yes** |
| 64DD | `64DD_IPL.bin` (4 MB, the drive's IPL) in `/data/playtendeux/system/n64dd` | **Yes** |
| Sufami Turbo (its `.st` games, on the SNES side) | `STBIOS.bin` (256 KB) in `/data/playtendeux/system/snes` | **Yes** |
| Game Boy | `gb_bios.bin` in `/data/playtendeux/system/gb` | Optional |
| Game Boy Color | `gbc_bios.bin` in `/data/playtendeux/system/gbc` | Optional |
| Super Game Boy | `sgb_bios.bin` in `/data/playtendeux/system/sgb` | Optional |
| Game Boy Advance | `gba_bios.bin` in `/data/playtendeux/system/gba` | Optional |
| Pokémon mini | `bios.min` in `/data/playtendeux/system/pokemini` | Optional |

The optional ones have a built-in stand-in that most games are fine with. The Setup check has a row for
each.

**Or anywhere Playtendeux looks** (a USB drive, `/data/playtendeux`, `/data/homebrew`): it finds a BIOS file by its name and size and copies it into place when you say yes: **Copy them** on the first start, the Setup check's **Files to copy**, or **Settings > Finding games > Copy found files**. It never writes over a file that's already there.

## Settings {#settings}

| Page | What's there |
|---|---|
| **Emulator** | Every one of the core's own options, for every game on the system |
| **Picture and sound** | CRT and LCD filters and the rest of the picture, and the sound |
| **Game files** | The games folder, Look for games now, network shares |
| **Online** | Box art, from libretro's thumbnails by the game file's name |

A game's own **Game settings** has the Emulator and Picture and sound pages for that game, and
**Cheats**: get the game's cheats, and turn each on or off.

## Special controllers {#special-controllers}

The DualSense stands in for the NES's **Arkanoid paddle**, **Zapper** and **Power Pad**, the SNES **Mouse**
and **Super Scope**, and **tilt** for the Game Boy games that read it, each plugged in for the games that
use it.

## e-Reader cards {#e-reader}

Play the e-Reader's own cartridge on the GBA side, and its cards scan from the in-game menu: put your card
dumps (`.raw` or `.bin`) in **`/data/playtendeux/launcher/ereader`**. When the e-Reader asks for a card,
open the menu, **e-Reader cards > Card**, choose one with Left and Right and press Cross.

## RetroAchievements {#achievements}

Sign in once in **Settings > Accounts and updates > RetroAchievements**, and the N64, SNES, NES, Game Boys,
Virtual Boy and Pokémon mini earn achievements (with the DS, GameCube and Wii).

## NES HD packs {#hd-packs}

Mesen's HD texture packs work: unzip a pack into `/data/playtendeux/system/nes/HdPacks/<the game file's name>/`
(its `hires.txt` directly in there), or put the pack's `.zip` in `HdPacks` as it is. For a game named
`Super Mario Bros. (World).nes`, that's `HdPacks/Super Mario Bros. (World)/hires.txt`. A Famicom Disk
System pack goes in `/data/playtendeux/system/fds/HdPacks/`.
