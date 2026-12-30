<p align="center">
  <img src="docs/banner.png" alt="Playtendeux: an all-in-one emulator for PS5, every console's controller in a ring around the NES pad" width="100%">
</p>

<p align="center">
  <a href="https://github.com/premohq/Playtendeux/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/premohq/Playtendeux?label=release&color=3b8cff"></a>
  <a href="https://discord.gg/grrqkv4xWw"><img alt="Discord: join the server" src="https://img.shields.io/badge/discord-join%20the%20server-5865F2?logo=discord&logoColor=white"></a>
  <a href="https://ko-fi.com/premohq"><img alt="Ko-fi: support Playtendeux" src="https://img.shields.io/badge/ko--fi-support%20Playtendeux-FF5E5B?logo=kofi&logoColor=white"></a>
  <img alt="Platform: PS5 homebrew" src="https://img.shields.io/badge/platform-PS5%20homebrew-1f5fd6">
  <img alt="Emulation: Cemu, Azahar, melonDS, Eden, Eglantine, Dolphin and libretro cores" src="https://img.shields.io/badge/emulation-Cemu%20%C2%B7%20Azahar%20%C2%B7%20melonDS%20%C2%B7%20Eden%20%C2%B7%20Eglantine%20%C2%B7%20Dolphin%20%C2%B7%20libretro-5cd3ff">
  <img alt="Systems: 21" src="https://img.shields.io/badge/systems-21-f2434f">
  <img alt="Languages: 31" src="https://img.shields.io/badge/languages-31-62c454">
  <a href="LICENSE"><img alt="License: GPL-3.0-or-later" src="https://img.shields.io/badge/license-GPL--3.0--or--later-a9a6ff"></a>
</p>

<p align="center">
  <b>Playtendeux</b> is an all-in-one emulator for the PS5: your Nintendo games, from the Game &amp; Watch to the
  Switch 2, on a jailbroken PS5, in one launcher made for the TV and the DualSense.<br>
  Wii U on <a href="https://github.com/cemu-project/Cemu">Cemu</a>, 3DS on <a href="https://github.com/azahar-emu/azahar">Azahar</a>,
  DS on <a href="https://github.com/melonDS-emu/melonDS">melonDS</a>, Switch on <a href="https://github.com/eden-emu/mirror">Eden</a>,
  Switch 2 on <a href="https://github.com/heydemoura/EglantinePS5">EglantinePS5</a>, GameCube and Wii on Dolphin, and the classics on
  libretro cores behind the app's own menus.<br>
  Made by <a href="https://github.com/premohq">premohq</a>, its creator, and <a href="https://github.com/Phononenom">Phononenom</a>, its
  co-founder, who brought it the Switch 2 and the GameCube and Wii; with help from <a href="https://github.com/JMUtechnologies">JMUtechnologies</a>.
  It was PS5CEMU-HAR until 5.0.0 and PS5-ECAM until 6.0.
</p>

<p align="center">
  <a href="https://github.com/premohq/PS5-ECAM/raw/releases/PS5-ECAM-v6.0.0.zip"><b>Download 6.0.0</b></a> (ZIP) ·
  <a href="https://github.com/premohq/Playtendeux/releases/tag/v6.0.0">Release notes</a> ·
  <a href="https://premohq.github.io/Playtendeux/">Website</a> ·
  <a href="#install">Install</a> ·
  <a href="#desktop-versions-preview">Desktop (preview)</a> ·
  <a href="docs/GUIDE.md">Guide</a> ·
  <a href="#credits">Credits</a> ·
  <a href="#support">Support</a>
</p>

---

## What's new in 6.0

- **Put your games anywhere:** on a USB drive, the extended storage, `/data/playtendeux` or `/data/homebrew`,
  in any folders. Playtendeux finds every system's games as it starts and when a drive is plugged in, plays
  them where they are, and shows each system it finds games for. BIOS files, Switch keys and firmware and
  the Wii U's `keys.txt` are found too, and copied where their emulators read them once you say yes, never
  over a file that's there. A folder you choose in **Settings > Game files** still wins.
- **Easier to see:** the first start offers larger text, high contrast and reduced motion (Triangle makes
  the text larger from its first screen), and they have a Settings page of their own, **Accessibility**.
- **More of Cemu in Settings:** the Wii U side's **Graphics** has the picture's shape, the performance
  overlay's corner and what it shows, and **Accuracy** (Accurate barriers and Full GPU sync, both on unless
  you trade them for speed); its **System** has the Wii U's language and the GamePad speaker's volume.
- **A new name and a new look:** Playtendeux, with a mark of every console's controller in a ring, on the
  PS5's home screen and at the launcher's top left. The consoles' marks are RetroArch's XMB Monochrome icons;
  the Switch 2's is the Switch's with a raised 2.
- **Twenty-two systems** (below): the GameCube and the Wii on Dolphin (Porpoise X), the iQue Player, and
  fourteen classics on libretro cores inside the app (the NES, SNES, Game Boys, N64, Virtual Boy, Pokémon
  mini, Famicom Disk System, Super Game Boy, Game &amp; Watch, Satellaview, VS. System and the 64DD), each a side of
  its own with its colour, its controller and its backdrop.
- **Switch 2 (experimental), Phononenom's:** a side of its own on [EglantinePS5](https://github.com/heydemoura/EglantinePS5)
  with [Lichii](https://github.com/zortos293/Lichii)'s newest core, which [Phononenom](https://github.com/Phononenom)
  brought to the PS5 for Playtendeux: Lichii nx2 with its Vulkan port, the game's memory packed and read back
  when the console runs short, the host heap and the JIT's tables giving memory back, the RADV driver with
  memory compaction, sound for the games that play through the Switch 2's sysmix, fuller crash and thread
  reports, and every one of the side's settings working, Performance > Memory among them. With Playtendeux's
  in-game menu and loading screen, NUP games, and folders of its own for games, updates, DLC, keys and
  firmware ([#109](https://github.com/premohq/Playtendeux/pull/109), [#112](https://github.com/premohq/Playtendeux/pull/112)).
- **GameCube and Wii, Phononenom's** ([#114](https://github.com/premohq/Playtendeux/pull/114)): Porpoise,
  Dolphin on the PS5, ported into Playtendeux as Porpoise X by [Phononenom](https://github.com/Phononenom), with its
  in-game menu as Playtendeux's, with its Buttons page and loading screen; controls by player, any player in
  any port and each GBA's own page; memory cards and saves per game, a game's setups, cheats and patches, Auto
  Boost; a Wii game's banner and title screen in the launcher; GameTDB's titles and descriptions, a WBFS
  game's too; and its logs in reports and *Copy logs to USB*.
- **Three ways in, picked on the first start:** Classic, one console at a time from a carousel; **Orbit**,
  where the logo is a dial L1 and R1 turn, its middle what you played last on every console, and the game
  you are on fills the background (a picture of your last save state, else a screenshot); or
  **EmulationStation (ES-DE)**, an optional download only if you pick it, its games played here.
- **The Timeline**, a stop after the last console in Classic and Orbit: a museum of every console's games on
  one shelf, oldest to newest, by era, each as the disc or cartridge it came on, in its true shape, with
  GameTDB's real disc and card scans and the LaunchBox Games Database's photographs of each classic's own
  cartridge, from its own region (a Japanese NES game's Famicom cartridge), or Game & Watch unit. A game whose
  manual Nintendo keeps online (the NES and Super NES Classic Editions', the Wii U's) has a QR code to it
  there and in its Game hub, to read on a phone.
- **Quicker to get around:** L2 and R2 for the Library and Settings, a touchpad click for the next console.
- **A shorter first start:** one question a screen (language, layout, covers, which button is A, reports),
  then a summary of what's ready that asks nothing.
- **Settings alike on every console:** each console's own pages, then the same Playtendeux settings
  (Language, Launcher, Accounts and updates, Backups, Play time, Diagnostics, About); settings for one game
  on every console, the libretro sides too; and each console's own USB drive and folder menus.
- **Buttons in every in-game menu:** which DualSense button presses each of the console's buttons, changed
  without leaving the game, on every console: Cross on a button, then the one for it, with a live controller
  test above the list.
- **Special controllers on the DualSense:** the NES's Arkanoid paddle, Zapper and Power Pad, the SNES Mouse
  and Super Scope, and tilt for the Game Boy games that read it, each plugged in for the games that use it.
- **Cheats on every console that has them**, downloaded for one game or the whole library; **Fetch cheats
  automatically** keeps them coming.
- **How games run, on your games:** a badge (Playable, Issues or Not playable), fetched as the app starts and
  made every hour from games played through and players' reports.
- **Reports, if you say yes:** asked once, Playtendeux sends a short report when a game ends (the game, how it
  ran, the settings and the PS5's firmware and model, nothing about you), so what fails gets fixed. Never
  while you play; **Settings > Accounts and updates** turns it off ([what a report holds](docs/REPORTS.md)).
- **Picture and play:** the Switch's loading screen on the Wii U, 3DS and Switch 2 while shaders load; box
  art in 3D, each game's own box as it was scanned; CRT filters, core options, NES HD packs and
  RetroAchievements on the classics; collections in the Library; and real Wii Remotes on the Wii U side
  through a Mayflash DolphinBar (mode 4), on Project Porpoise's USB layer by CroCop86.
- **Fixes:** Switch games no longer end after 6 to 10 minutes ([#97](https://github.com/premohq/Playtendeux/issues/97));
  Wii U installs no longer stop at 0 % ([#96](https://github.com/premohq/Playtendeux/issues/96)); the touchpad's
  shortcuts with a Pro Controller on the Wii U ([#93](https://github.com/premohq/Playtendeux/issues/93)); 120 Hz
  kept while the display settles ([#103](https://github.com/premohq/Playtendeux/issues/103)); a Switch save taken
  from standalone ProsperoEden ([#104](https://github.com/premohq/Playtendeux/issues/104)); leaving a Switch game
  keeps its shaders ([#105](https://github.com/premohq/Playtendeux/issues/105)); a Switch game's update and DLC
  from any folder ([#106](https://github.com/premohq/Playtendeux/issues/106)); the DS's RetroAchievements
  ([#107](https://github.com/premohq/Playtendeux/issues/107)); and a Switch game that cannot start for want of
  newer keys says so ([#108](https://github.com/premohq/Playtendeux/issues/108)).

Changes in earlier versions are in their [release notes](https://github.com/premohq/Playtendeux/releases).

## Support

Playtendeux is free. If it brings your games back, you can support it:

- **Ko-fi:** [ko-fi.com/premohq](https://ko-fi.com/premohq), for a one-off tip or a
  [$3 a month membership](https://ko-fi.com/premohq/tiers). It supports the work and buys no builds: every
  build is free, for everyone.
- **PayPal:** [paypal.me/empthe](https://www.paypal.com/paypalme/empthe), or scan the code (the same one
  as in the app's **Settings > About**):

<a href="https://www.paypal.com/paypalme/empthe"><img src="docs/support-qr.svg" width="120" alt="QR code for paypal.me/empthe"></a>

## Systems

| System | Emulator | Plays |
|---|---|---|
| **Wii U** | Cemu: x64 recompiler, Vulkan | `.wua`, `.wud`, `.wux`, unpacked games, also in `.zip`, `.7z` and `.rar` |
| **Nintendo 3DS** | Azahar: dynarmic recompiler, Vulkan | `.3ds`, `.cci`, `.cxi`, `.app`, `.3dsx`, `.elf`, compressed `.z*`, archives; installed `.cia` |
| **Nintendo DS** and DSi | melonDS: ARM recompiler | `.nds`, `.dsi`, also in archives |
| **Nintendo Switch** | Eden (ProsperoEden), its own program | `.nsp`, `.xci`, each alone or with its update and DLC |
| **Switch 2** (experimental) | EglantinePS5 on Lichii, its own program | game folders with ExeFS and RomFS, NUP |
| **GameCube**, **Wii** | Dolphin (Porpoise X), its own program | `.iso`, `.gcm`, `.rvz`, `.ciso`, `.gcz`, `.wia`; Wii `.wbfs`, `.wad` |
| **Nintendo 64**, **64DD** | ParaLLEl-N64 core | `.z64`, `.n64`, `.v64`; the 64DD's disks `.ndd` |
| **NES**, **Famicom Disk System**, **VS. System** | Mesen core | `.nes`, `.unf`, `.fds` |
| **Super Nintendo**, **Satellaview**, **Sufami Turbo** | Mesen-S core | `.sfc`, `.smc`, `.bs`, `.st` |
| **Game Boy**, **Game Boy Color**, **Game Boy Advance**, **Super Game Boy** | mGBA core | `.gb`, `.gbc`, `.gba` |
| **Virtual Boy** | Beetle VB core | `.vb`, `.vboy` |
| **Pokémon mini** | PokeMini core | `.min` |
| **Game &amp; Watch** | gw-libretro core | `.mgw` |
| **iQue Player** | the N64's program | decrypted iQue games |

- **One launcher for all of them:** a side for each system, with box art, search, sorting, favourites, play
  time, a page and settings for each game, two layouts (Classic and Orbit) and the Timeline, and
  Playtendeux's own in-game menu on every system, the GameCube and Wii included.
- **Made for the DualSense:** every button remappable, in Settings or in a game's menu without leaving it,
  motion controls, rumble, the touchpad as the touch screen, up to four players.
- **Saves you can carry:** save states with undo and Resume where you left off, backups to a USB drive,
  RetroAchievements, and the remote touch screen on a phone or computer to add games, keys and saves.
- **Picture:** up to 4K and 120 Hz on the Wii U, up to 10x on the 3DS, FSR 1, anti-aliasing, borders and
  layouts, frame generation, CRT filters on the classics.
- **Updates itself:** a new release installs from inside the app.

## Install

**New to this? Follow the [step-by-step setup guide](https://premohq.github.io/Playtendeux/guide/)**: every PS5 and HEN, where each file goes,
and the fixes for what people run into most. In short:

1. **A PS5 that runs homebrew.** Any firmware up to 13.60, with etaHEN, OnionHEN, or an ELF loader on
   port 9021. [Check yours](https://premohq.github.io/Playtendeux/guide/get-started.html).
2. **Copy the app.** Download the [6.0.0 ZIP](https://github.com/premohq/PS5-ECAM/raw/releases/PS5-ECAM-v6.0.0.zip) ([release notes](https://github.com/premohq/Playtendeux/releases/tag/v6.0.0)),
   extract it and copy the `PPSA99360` folder to `/data/homebrew/PPSA99360`.
3. **Let your HEN in.** etaHEN: add `PPSA99360` to its app jailbreak list. OnionHEN: add `PPSA99360`
   at the end of `exact_title_ids` in `config.ini`, with no comma after it. Any other: have an ELF
   loader on port 9021.
4. **Add your games** (below), and start Playtendeux from the home screen. The Setup check shows
   what's ready and what to do about the rest.

Everything is in **one folder**, `/data/playtendeux`, by kind and then by console: `roms/<console>` (your
games), `saves/<console>`, `mods/<console>` (graphic packs, texture packs, cheats), `system/<console>` (BIOS,
keys, firmware), `cores/<emulator>` (each emulator's own files) and `launcher/` (the launcher's settings,
logs, covers, themes, music, amiibo). The Switch 2's, the GameCube's and the Wii's programs still keep their
own folders, `/data/eglantineps5` and `/data/porpoise`.

Updating, from PS5CEMU-HAR too: the app offers new releases itself, and the title ID stays
`PPSA99360`. An install from before keeps everything it had: its first start as Playtendeux moves
`/data/ps5cemu` to `/data/playtendeux` (and a drive's `PS5CEMU-HAR-data` to `Playtendeux-data`), renaming,
never copying or writing over, and paths saved before follow. It then asks once whether to move the folders it
had in `/data` (`cemu`, `azahar`, `melonds`, `eden`, the classics') into the one folder (**Move them**, **Keep
as they are**, **Not now**, and later **Settings > Game files > One folder**): renamed in a moment, never
copied or deleted, and they can be put back. Folders other apps use too and games you keep elsewhere never
move. [One folder](docs/SYSTEM-FOLDERS.md) has the details.

Installed on a USB drive or the extended storage? A `Playtendeux-data` folder at the top of that drive is
the one folder there instead of `/data/playtendeux`, laid out the same way (a system's files already on the
console's storage, as Switch keys and saves in `/data/eden`, stay there and are used there).
[The guide](docs/GUIDE.md#everything-on-the-apps-drive) says how.

## Your games

**Put them anywhere** on a USB drive, the extended storage, `/data/playtendeux` or `/data/homebrew`, in any
folders: Playtendeux finds them and plays them where they are ([how](https://premohq.github.io/Playtendeux/guide/files.html#anywhere)).
Keys, firmware and BIOS files can go anywhere too: it copies them into place, with your OK. Each system's own
folders, in `/data/playtendeux`, for those who like to put things in place themselves:

| | Games folder | Also needs |
|---|---|---|
| **Wii U** | `roms/wiiu` | disc keys in `system/wiiu/keys.txt` for encrypted `.wud` and `.wux` |
| **3DS** | `roms/3ds` | nothing: games must be decrypted dumps; `.cia` files install from Settings |
| **DS** | `roms/ds` | nothing: your own BIOS and firmware in `system/ds` are optional (DSi games need your DSi's) |
| **Switch** | `roms/switch` | your Switch's `prod.keys` (and `title.keys`) in `system/switch/keys`, and its firmware in `system/switch/firmware` |
| **Switch 2** | `/data/eglantineps5/roms`, a folder per game | `prod.keys` in `/data/eglantineps5/keys`, firmware in `/data/eglantineps5/firmware` |
| **GameCube**, **Wii** | `/data/porpoise/games/GameCube`, `/data/porpoise/games/Wii` | nothing |
| **The classics** | `roms/nes`, `roms/snes`, `roms/gb` and so on: each side's **Settings > Game files** says where | a BIOS for the Famicom Disk System (`disksys.rom`), Satellaview (`BS-X.bin`), 64DD (`64DD_IPL.bin`) and Sufami Turbo (`STBIOS.bin`) in `system/fds`, `system/satellaview`, `system/n64dd` and `system/snes` |

An install from before that kept its folders has them where they were (`/data/cemu/games`,
`/data/PS5NES/games` and so on): **Settings > Game files > One folder** shows where. [One
folder](docs/SYSTEM-FOLDERS.md) has the whole tree.

**NES HD packs** (Mesen's texture packs) work as in Mesen: unzip a pack into
`/data/playtendeux/system/nes/HdPacks/<the game file's name>/` (its `hires.txt` directly in there), for a game named
`Super Mario Bros. (World).nes` that is `HdPacks/Super Mario Bros. (World)/hires.txt`. A pack's `.zip` (or
`.hdn`) can also go in `HdPacks` as it is: Mesen finds it by the game's name or the pack's own list of games. The
folder is made the first time an NES game starts; a Famicom Disk System pack goes in `/data/playtendeux/system/fds/HdPacks/`.

Any other folder, a USB drive or a network share works too: **Settings > Game
files** on each system. No games, keys or firmware are included. Use dumps of games and hardware you own.

## Controls

| | |
|---|---|
| **L1 / R1** | Previous or next console, and the Timeline after the last one |
| **L2 / R2** | Library or Settings |
| **Touchpad click** | The next console |
| **Cross / Circle** | Play or open / back |
| **Options** | A game's menu: game settings, saves, graphic packs, mods, home screen tile |
| **Touchpad click + Options** | The in-game menu |
| **Touchpad** | The touch screen (GamePad, 3DS and DS) |

Every shortcut, the in-game menu and the rest are in the [guide](docs/GUIDE.md).

## Desktop versions (preview)

The nightly branch has the start of **Playtendeux for Linux, Windows and macOS**: the same launcher,
library, settings and one folder as on the PS5, in a window, built from the same code with the PS5's own
parts answered by SDL3 ([how, and the plan](docs/DESKTOP.md)). The PS5's app is built as before and never
through it.

**It is a preview for testers and developers.** No system plays games on it yet: each side lists its games
and says its emulator is not in the desktop version yet, and the games, settings and saves stay as they are.
There is no download or package: build it yourself (below). Builds for other platforms come to the
[Ko-fi Early Access tier](https://ko-fi.com/premohq/tiers) first.

| | |
|---|---|
| **Platforms** | Linux now. Windows (clang-cl or MinGW) and macOS (Xcode's clang, MoltenVK) build from the same `desktop/CMakeLists.txt` once their parts are done |
| **Graphics** | Vulkan 1.1 on the system's own driver: Nvidia's, AMD's and Intel's (Mesa's RADV and ANV on Linux), MoltenVK on a Mac. With several GPUs (a laptop's), the one that shows the window, a discrete one first; `PLAYTENDEUX_GPU` picks another, by its place in the list (`0`, `1`...) or part of its name (`nvidia`) |
| **Window** | Resizes, with the picture kept 16:9 in the middle. **F11** or **Alt+Enter** for full screen, or start it with `--fullscreen` or `--window 1920x1080` |
| **Controllers** | Any gamepad SDL3 knows (DualSense and DualShock 4, Xbox, Switch Pro and Joy-Cons, 8BitDo, the Steam Deck's), others through a `gamecontrollerdb.txt` in the data folder. The hints name the buttons as the pad in your hands does (A B X Y, a Nintendo pad's by place). Without a touchpad, **Guide/Home** or **Back + Start** opens the in-game menu |
| **Keyboard** | **Enter**, **Space** or **Z** confirm; **Esc**, **Backspace** or **X** go back; the arrows move; **W A S D** and **I J K L** are the sticks; **Tab** is Options; in a game **Esc** or **F1** opens its menu |
| **Your files** | The one folder, laid out as on the PS5, in `data/playtendeux` inside the app's data folder: `~/.local/share/playtendeux` on Linux, `%APPDATA%\Playtendeux` on Windows, `~/Library/Application Support/Playtendeux` on a Mac. `PLAYTENDEUX_HOME` names another |
| **Finding games** | The computer's disks and USB drives stand in for the console's drives, and finding games also looks in your own ROMs, Games, Emulation and Downloads folders and in other emulators' and frontends' keys and BIOS folders (RetroArch's system folder, Eden's, yuzu's and its forks', Ryujinx's, Cemu's, their Flatpaks' too) |
| **Not there yet** | The emulators (the classics first, then the DS, the 3DS and the Wii U, then the Switch, GameCube and Wii, Switch 2 and ES-DE as programs of their own), downloads (updates, box art, cheats), network shares, the remote touch screen and a package for each platform |

To build it on Linux, with clang or gcc, CMake 3.24 or later, Ninja and Vulkan's headers:

    make desktop                       # fetches the pinned SDL3, builds build/desktop/playtendeux
    build/desktop/playtendeux          # or with --fullscreen, or --window 1920x1080

[docs/DESKTOP.md](docs/DESKTOP.md) has how each PS5 call is answered on a computer, each emulator's plan and
where it stands.

## Documentation

- [Setup guide](https://premohq.github.io/Playtendeux/guide/): step by step, from a PS5 to playing, with troubleshooting ([its pages](site/guide))
- [Guide](docs/GUIDE.md): the launcher, each system, controls, saves, mods, the remote touch screen and where files are kept
- [Firmware and setup](docs/HEN-SETUP.md) · [Mods](docs/GUIDE.md#mods)
- [Desktop versions](docs/DESKTOP.md): Playtendeux on Linux, Windows and macOS, the plan and where it stands
- [Switch 2 version](docs/SWITCH2.md): Playtendeux as Switch 2 homebrew, the plan and where it stands
- [Building from source](docs/BUILDING.md) · [Driver performance](docs/DRIVER-PERFORMANCE.md) · [Roadmap](docs/ROADMAP.md) · [Reports](docs/REPORTS.md)
- [Contributing](CONTRIBUTING.md): where the app is going, its look and voice, and how to send a change
- Problems: [Troubleshooting](https://premohq.github.io/Playtendeux/guide/troubleshooting.html) first, then **Settings > Diagnostics > Copy logs to USB** and [open an issue](https://github.com/premohq/Playtendeux/issues/new/choose)

## Building

`make release` on Ubuntu 24.04 (WSL and distrobox work) downloads every dependency at its pinned version,
builds the emulators, the libretro cores and the launcher (Eden and EglantinePS5 as programs of their own,
`eden/eboot.bin` and `eglantine/eboot.bin`), and writes the app to `build/app/PPSA99360` and a ZIP to
`dist/`. See [docs/BUILDING.md](docs/BUILDING.md). `make desktop` builds the [desktop version](#desktop-versions-preview)
instead, `build/desktop/playtendeux`.

## Join the Discord

<a href="https://discord.gg/grrqkv4xWw"><img alt="Join the Playtendeux Discord server" src="https://img.shields.io/badge/Discord-Join%20the%20server-5865F2?style=for-the-badge&logo=discord&logoColor=white"></a>

The server at [discord.gg/grrqkv4xWw](https://discord.gg/grrqkv4xWw) is the quickest way to get help and to hear about new versions:

- **Help with your setup:** ask in the support forum, one post per problem, tagged by system.
- **What runs, and how well:** tested-games has a post per game with its speed, its glitches and the settings that work.
- **New versions first:** every release is posted in announcements the moment it's published.
- **The developer and other players:** suggest features, share your setup and hear what's coming.

Bugs still go in [GitHub issues](https://github.com/premohq/Playtendeux/issues/new/choose), with the log from *Copy logs to USB*.

## Credits

### Creators

- **[premohq](https://github.com/premohq)**, creator, who started the app as PS5CEMU-HAR
- **[Phononenom](https://github.com/Phononenom)**, co-founder, behind two of 6.0's biggest sides:
  - **The Switch 2**, on Lichii's newest core, brought to the PS5 for Playtendeux (`patches/eglantine` 0032 to
    0041): Lichii nx2 with its Vulkan port, the game's memory packed and read back when the console runs
    short, the host heap and the JIT's tables giving memory back, the RADV driver on mihawk's PS5_Mesa with
    memory compaction, sound for the games that play through the Switch 2's sysmix, fuller crash and thread
    reports, the session taking Playtendeux's settings, and every Switch 2 setting working (Performance >
    Memory among them), its words in every language
  - **The GameCube and Wii**: Porpoise ported into Playtendeux as Porpoise X
    ([#114](https://github.com/premohq/Playtendeux/pull/114)), with its in-game menu as Playtendeux's, its settings,
    memory cards and saves per game, a game's setups, cheats and patches, Wii banners and title screens in the
    launcher; and the Game Boy Advance on the link cable
  - **And across the app:** the build's choice of emulators (`CORES`) and its debug build with PS5_DevLoop's
    frame grab, more memory for every side (the flexible pool and the CPU page tables) and the 3DS's and
    N64's big buffers from the heap, and Settings > Play time naming every side
- **[JMUtechnologies](https://github.com/JMUtechnologies)**: a folder for each system (the Wii U's, 3DS's,
  DS's and Switch's files in folders of their own, an install from before still found, and the PC tool that
  separates one); the Switch side's mods, cheats, ReShade presets and players, and its saves to and from a
  USB drive, Ryujinx's too; the DS's GBA cartridge in Slot-2, its recorded microphone and touch screen
  calibration; the tools that compare performance captures ([#86](https://github.com/premohq/Playtendeux/pull/86),
  [#84](https://github.com/premohq/Playtendeux/pull/84)); the Switch 2 side's first hookup to EglantinePS5, its
  NUP games and folders and a game's own performance switches ([#109](https://github.com/premohq/Playtendeux/pull/109),
  [#112](https://github.com/premohq/Playtendeux/pull/112)); and the first launches of the N64, NES and Game Boy
  programs ([#87](https://github.com/premohq/Playtendeux/pull/87), [#91](https://github.com/premohq/Playtendeux/pull/91))

### Contributors

Big thanks to the people who sent code and fixes to Playtendeux itself. Want to join them? [CONTRIBUTING.md](CONTRIBUTING.md)
says where the app is going and how to fit in.


- **[dolphin78](https://github.com/dolphin78)**, with a massive shoutout: Artic Setup works on the PS5
  because of him ([#70](https://github.com/premohq/Playtendeux/pull/70)). He found and fixed why the 3DS's system update failed and why a
  New 3DS's setup crashed, and tested it all on his own PS5 with a New 3DS XL. He also made crash
  reports survive a crash on the 3DS side ([#70](https://github.com/premohq/Playtendeux/pull/70)), fixed Artic Base's connections ([#45](https://github.com/premohq/Playtendeux/issues/45)), and
  came up with the remote touch screen and its first prototype ([#38](https://github.com/premohq/Playtendeux/issues/38))
- **[Mafiacoding](https://github.com/Mafiacoding)** for archived games: the ZIP support for the Wii U,
  3DS and DS sides that 5.0.0's archives build on ([#53](https://github.com/premohq/Playtendeux/pull/53), [#50](https://github.com/premohq/Playtendeux/issues/50))
- **[3lmerx503](https://github.com/3lmerx503)** for finding and testing the rumble fix ([#41](https://github.com/premohq/Playtendeux/issues/41))
- **[yeager](https://github.com/yeager)** (Daniel Nylander) for his review of the Swedish translation
  ([#85](https://github.com/premohq/Playtendeux/pull/85))

### Built on

- [Cemu](https://github.com/cemu-project/Cemu) by the Cemu team and contributors (MPL-2.0)
- [Azahar](https://github.com/azahar-emu/azahar) by the Azahar team and the Citra contributors
  before them (GPL-2.0-or-later), with dynarmic by MerryMage and contributors
- [melonDS](https://github.com/melonDS-emu/melonDS) by Arisotura and the melonDS team (GPL-3.0),
  with its FreeBIOS replacements
- [Eden](https://github.com/eden-emu/mirror), the Switch emulator, by the Eden team (GPL-3.0-or-later),
  and [ProsperoEden](https://github.com/Swordpdf/ProsperoEden), its PS5 port and launcher, by **Sword**
  ([Swordpdf](https://github.com/Swordpdf)), **BlackBearReloaded**, **bawsdeep**, **Rockiu0** and its
  contributors (GPL-3.0-or-later; the Switch side runs it with `patches/eden`)
- [ES-DE](https://es-de.org) (EmulationStation Desktop Edition) by Leon Styhre and its contributors
  (MIT), the other frontend, in **[Mihawk](https://github.com/mihawk-99)**'s PS5 port of it
  (GPL-3.0-or-later, pinned in `tools/deps.json`), with the Alekfull NX
  theme (fagnerpc's artwork and layouts, anthonycaccese's ES-DE port, CC BY-NC-SA 2.0) and the themes
  its build ships, each with its own licence; drawn with BlackBearReloaded's PS5 OpenGL SDK and SDL2
- [eden-nx2](https://git.eden-emu.dev/Takoroka/eden-nx2) by **Takoroka**, Eden with experimental
  support for Switch 2 games (GPL-3.0-or-later), the Switch side's Eden now, and
  [Nightshade](https://github.com/Oliv3rmoon/Nightshade) by **Oliv3rmoon**, whose port of it to the PS5
  the Switch side's follows (`patches/eden` 0021 and 0022)
- [Eglantine](https://github.com/Djihads80/Eglantine) by **Djihads80** and its contributors, Eden with
  Switch 2 support, and [Lichii](https://github.com/zortos293/Lichii), its continuation by **zortos293** and
  its contributors, the Switch 2 side's core (GPL-3.0-or-later), in [EglantinePS5](https://github.com/heydemoura/EglantinePS5), its
  PS5 port by **heydemoura** (**Heyde Moura**) with **darkxex** and **swizard** (GPL-3.0-or-later): the
  Switch 2 side's own program (`patches/eglantine`), on Lichii's newest core by **[Phononenom](https://github.com/Phononenom)**
  (0032 to 0041), first brought in with the shared in-game menu by JMUtechnologies ([#109](https://github.com/premohq/Playtendeux/pull/109))
- [Dolphin](https://github.com/dolphin-emu/dolphin) by the Dolphin team (GPL-2.0-or-later), in
  [Porpoise](https://github.com/elripalda/Porpoise-Dolphin-Emulator-for-PS5), its PS5 port by **elripalda**,
  as [Porpoise X](https://github.com/premohq/Porpoise-X), ported into Playtendeux by **[Phononenom](https://github.com/Phononenom)**:
  the GameCube and the Wii, with the Game Boy Advance on the link cable; its USB layer for real Wii Remotes through a
  DolphinBar, by **CroCop86** (GPL-3.0-or-later), on the Wii U side too (`port/ps5/porpoise_usbhid.cpp`)
- Orbit's screenshots: [libretro's thumbnails](https://github.com/libretro-thumbnails/libretro-thumbnails) and,
  for the Switch and Switch 2, the eShop's, by way of [blawar/titledb](https://github.com/blawar/titledb)
- The libretro cores the classics play on: [Mesen](https://github.com/libretro/Mesen) and
  [Mesen-S](https://github.com/libretro/Mesen-S) by Sour (GPL-3.0), [mGBA](https://github.com/libretro/mgba) by
  endrift (MPL-2.0), [Beetle VB](https://github.com/libretro/beetle-vb-libretro) (Mednafen, GPL-2.0-or-later),
  [PokeMini](https://github.com/libretro/PokeMini) (GPL-3.0-or-later),
  [ParaLLEl-N64](https://github.com/libretro/parallel-n64) (GPL-2.0-or-later) and
  [gw-libretro](https://github.com/libretro/gw-libretro) (zlib), with
  [libretro-common](https://github.com/libretro/libretro-common) (MIT)
- **Yahballon** for the PS5's N64, NES, Game Boy Color and Game Boy Advance programs (PS5N64X, PS5NESX,
  PS5GBCX, PS5GBAX), **TheRealRetro** for Mupen64Plus and **MisterTemaki** for FCEUmm on the PS5
- **Mihawk** for RADV on PS5 ([PS5_Mesa](https://github.com/mihawk-99/PS5_Mesa),
  [PS5_Vulkan](https://github.com/mihawk-99/PS5_Vulkan), the payload SDK fork and its platform layer)
  and the PS5 ports of Azahar and dynarmic ([PS5_Azahar](https://github.com/mihawk-99/PS5_Azahar)),
  with contributions from **mpereiraesaa**
- **BlackBearReloaded** for ProsperoEden, which the launcher's layout, artwork, Eden theme and software
  renderer build on, and the
  PS5 Native App Boilerplate for the app runtime, packaging and sandbox elevation (its repository went
  with their account: [drakmor's copy](https://github.com/drakmor/ps5-native-app-boilerplate) is the
  one the build fetches)
- **heydemoura** for the [PS5 Forwarder Format](https://github.com/heydemoura/ps5-forwarder-format)
  the home screen tiles use
- **John Törnblom** for the [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk), and
  **pacbrew** for their PS5 libraries
- [libsmb2](https://github.com/sahlberg/libsmb2) and [libnfs](https://github.com/sahlberg/libnfs) by
  Ronnie Sahlberg for the network shares, and [rcheevos](https://github.com/RetroAchievements/rcheevos)
  by RetroAchievements
- **Swordpdf** for the etaHEN jailbreak request from PS5SX2, and for the crash, hang and no-start triage
  guide the project's report triage follows ([docs/CRASH-TRIAGE.md](docs/CRASH-TRIAGE.md))
- **Dimok** for the Wii U Homebrew Launcher's background, and the authors of the 3DS Homebrew
  Launcher, which inspired the 3DS side's
- The [Lexend](https://github.com/googlefonts/lexend) authors for the launcher's font (SIL OFL 1.1)
- **Zacksly** for [PS5 Button Icons and Controls](https://zacksly.itch.io/ps5-button-icons-and-controls), the DualSense on the
  in-game menus' Buttons page (CC BY 3.0; Porpoise X's rendering, its PlayStation logo removed and its lines thickened)
- On a PC, the controllers on the Buttons screen ([pc/ui/CREDITS.txt](pc/ui/CREDITS.txt)): **Zacksly**'s Xbox, Switch, Switch 2
  and GameCube drawings too (CC BY 3.0; cropped and scaled), **Evan-Amos**'s photographs of each console's own (public domain),
  **Tokyoship**'s Wii U GamePad (CC BY 3.0; cropped and scaled), **Kenney**'s
  [Input Prompts](https://kenney.nl/assets/input-prompts) for the buttons and keys (CC0), and the
  [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) community's mappings (zlib licence)
- The **libretro** team for RetroArch's [XMB Monochrome](https://github.com/libretro/retroarch-assets) icons, the
  consoles' marks in the launcher (CC BY 4.0; shrunk and made white on clear, the Switch's also with a raised 2
  for the Switch 2, tools/render-console-icons.py)
- [GameTDB](https://www.gametdb.com/) for box art and game information, the
  [LaunchBox Games Database](https://gamesdb.launchbox-app.com/) for the Timeline's cartridges, the 3D boxes and the classics' years,
  [Wikidata](https://www.wikidata.org/) for the classics' names in other languages (CC0), and the authors of the
  [Cemu community graphic packs](https://github.com/cemu-project/cemu_graphic_packs)

## License

The app's own code is GPL-3.0-or-later (see [LICENSE](LICENSE)). Files derived from Cemu keep Cemu's
MPL-2.0, as their headers say; Azahar is GPL-2.0-or-later, melonDS GPL-3.0, and Eden and
ProsperoEden GPL-3.0-or-later (their notices are in the app's `eden/` folder), Eglantine and EglantinePS5
GPL-3.0-or-later (in its `eglantine/` folder), Dolphin GPL-2.0-or-later, and each libretro core its own
licence (above), and the app that
includes them is distributed under GPL-3.0-or-later. Other third-party components keep their own
licenses.

Playtendeux is an independent homebrew project, not affiliated with or endorsed by Sony Interactive
Entertainment, Nintendo, or the Cemu, Azahar, melonDS, Eden, ProsperoEden, Eglantine, Dolphin, Porpoise or libretro projects. "PlayStation"
and "PS5" are trademarks of Sony Interactive Entertainment Inc.; "Nintendo", "Wii U", "Nintendo 3DS",
"Nintendo DS", "Nintendo Switch" and the names of Nintendo's other systems are trademarks of Nintendo. No firmware, keys, games or SDK material is included. It is provided as is,
without warranty, for use with hardware and games you own.
