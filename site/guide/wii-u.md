# Wii U

The Wii U side plays on [Cemu](https://github.com/cemu-project/Cemu), with its x64 recompiler, at the
PS5's 4K output and 120 Hz on a TV that has it.

## What you need {#what-you-need}

- **Your games**, dumped from your own Wii U and discs (with a dumping tool on the Wii U, such as
  Dumpling).
- **Disc keys**, only if your dumps are encrypted `.wud` or `.wux` files ([below](#disc-keys)).
- Nothing else: no firmware, no BIOS. Updates and DLC are optional.

## Your games {#games}

Put them in **`/data/playtendeux/roms/wiiu`**, or choose any folder in the Wii U side's **Settings > Game files**
(its first row), on the PS5, a USB drive, the extended storage or a [network share](files.md#network-shares).
Subfolders are searched.

**Or anywhere:** a USB drive, the extended storage, `/data/playtendeux` or `/data/homebrew`, in any folders. Playtendeux finds them and lists them here, the games played where they are ([how](files.md#anywhere)).

| Format | What it is |
|---|---|
| `.wua` | A Wii U archive: the game, its update and its DLC in one file. The easiest to keep. |
| `.wud`, `.wux` | A disc image. Encrypted ones need their [disc key](#disc-keys). |
| An unpacked game | A folder holding `code`, `content` and `meta`. |
| `.zip`, `.7z`, `.rar`, `.tar` | An unpacked game in an archive, one game an archive. |

```text
/data/playtendeux/roms/wiiu/
├── Game.wua
├── Another Game.wux
└── A Third Game/
    ├── code/
    ├── content/
    └── meta/
```

**Games in archives** are unpacked the first time they start, with the progress on screen (Circle
cancels), into `/data/playtendeux/launcher/cache/archives`, and kept for the next start. Unpacking needs the game's
size plus 256 MB free. **Settings > Diagnostics > Game copies** shows how much they take, and holding
Cross deletes them. In a `.7z` or `.rar`, give the game's folder a name without accents or symbols such
as ™.

> [!TIP]
> **An unpacked game is found but not listed?** Check it has all three folders, `code`, `content` and
> `meta` (in small letters or capitals), with the game's files in them. A `.wua` of the same game always
> works. Still missing: send `cemu.log`, which says why a game was left out.

## Disc keys {#disc-keys}

Encrypted `.wud` and `.wux` dumps need their disc key, in **`/data/playtendeux/system/wiiu/keys.txt`**, one per line: 32
letters and digits, then the game's name if you like.

```text
0123456789abcdef0123456789abcdef  # Game name
```

`.wua` files and unpacked games need no keys.

**Or anywhere Playtendeux looks** (a USB drive, `/data/playtendeux`, `/data/homebrew`): it finds a `keys.txt` with disc keys in it and copies it into place when you say yes: **Copy them** on the first start, the Setup check's **Files to copy**, or **Settings > Finding games > Copy found files**. It never writes over a file that's already there. The Setup check's **Wii U disc keys** row says how many keys
the file holds.

> [!WARNING]
> **Keep a copy of your `keys.txt` on your computer.** Version 5.1.0 could empty it as the app started. If
> the Setup check says "keys.txt has no keys" after you filled it, copy yours back.

## Updates, DLC and mods {#updates}

- **A `.wua`** already holds them: nothing to do.
- **Unpacked** updates and DLC: put them in `/data/playtendeux/roms/wiiu/updates` and `/data/playtendeux/roms/wiiu/dlc` (or on a USB drive),
  then open **Settings > Game files > Updates, DLC and mods > Updates and DLC**. It looks on every drive,
  the games folder and `/data`, lists what it finds by game with what's installed now, and installs one
  with **Cross**, or every new one with **Square**; **Triangle** picks a folder by hand.
- A game's Options menu has its own updates and DLC, and **Remove its update or DLC** takes an installed
  one out again (one that stops the game starting, say).
- They can't be installed from inside an archive: unpack them first.

> [!NOTE]
> **Breath of the Wild asks for a system update?** It needs its own update installed (v1.6.0 or later), as
> above. The same goes for any game that asks for one.

### Mods {#mods}

A Cemu mod is a folder with a `rules.txt`, or a folder with `content` and `aoc` folders. To add them:

1. On a computer, unzip each mod into its own folder inside **`playtendeux/mods`** on a USB drive.
2. Plug the drive into the PS5 and choose **Settings > Game files > Updates, DLC and mods > Mods from
   USB**.
3. Each mod then appears, off, on its game's **Graphic packs** page: turn it on there.

Most mods made for Cemu on a PC work as they are; mods for the Wii U itself (SDCafiine, Aroma plugins)
don't. The [full user guide](https://github.com/premohq/Playtendeux/blob/Playtendeux/docs/GUIDE.md#mods)
has more.

## Settings {#settings}

| Page | What's there |
|---|---|
| **Graphics** | **Output resolution** (4K unless you choose less), **Upscaling** (Bicubic by default, or **FSR 1** for sharper), **Picture** (the game's shape, or stretched), **Frame rate** (an even 60 at 120 Hz or 30 at 60 Hz, and **frame generation**, which shows a 30 fps game at 60), ReShade, the **performance overlay** (its corner, and whether it shows the frame rate, draw calls, CPU and memory), shaders, and **Accuracy**: Cemu's Accurate barriers and Full GPU sync, both on by default; off can be faster, but some games flicker or glitch |
| **Controls** | Each of up to four players' controller, vibration, a turbo button, and every button remapped |
| **System** | The **Wii U language** games use, the sound (and the **GamePad speaker**'s volume), **USB devices** (Skylanders, Disney Infinity and LEGO Dimensions portals) and the **remote touch screen** |
| **Emulator** | The rest of Cemu's own settings: gamma and downscaling, the sound's delay, the overlay's extra figures, Cemu's notices, a proxy for online play. In a game's own **Game settings** it has that game's Cemu profile: CPU mode, thread quantum, accurate shader multiplication, shared libraries and starting on the GamePad's screen |
| **Game files** | The games folder, Look for games now, network shares, disc keys, updates, DLC and mods |
| **Wii U accounts** | Up to twelve accounts, each with its own saves, or **One account for each PS5 user** |
| **Online** | Box art, and the **Community graphic packs** |

## Controllers {#controllers}

- **Player 1's DualSense is the GamePad**; other signed-in players are Pro Controllers, up to four.
  Each player can be a GamePad, Pro Controller, Classic Controller, or Wii Remote with or without a
  Nunchuk, with motion, rumble and button mapping.
- **Real Wii Remotes** connect through a Mayflash **DolphinBar** in mode 4.
- **The touchpad is the GamePad's touch screen:** move to point, click to tap, hold the click to drag.

| In a Wii U game | Does |
|---|---|
| Touchpad click + **Options** | Opens the in-game menu |
| Touchpad click + **L1** | Switches the main screen between the TV and the GamePad |
| Touchpad click + **R1** | Shows or hides the other screen in a corner |

The in-game menu's quick actions are **Resume**, **Screens**, **Graphic packs** and **Amiibo**; its
Graphics page has Cemu's Accurate barriers and Async shader compile. While the other screen is in its
corner, **Screens > Corner opacity** lets the game show through it.

## Graphic packs {#graphic-packs}

The Cemu community graphic packs (resolution, frame rate, fixes) download by themselves the first time
the Wii U side starts online (about 3 MB). **Settings > Online > Community graphic packs** fetches newer
ones. A game's **Graphic packs** page, in its Options menu or the in-game menu, turns each on, with a
choice for each preset.

## Wii games and the Wii U's Virtual Console {#wii}

Cemu doesn't play Wii games, and that includes the Wii titles sold on the Wii U's eShop. Play them on the
[GameCube and Wii](gamecube-wii.md) side.

## Saves from Cemu on a computer {#pc-saves}

With the game closed, copy `mlc01/usr/save/00050000/<title ID>/user/<account>` from your computer to
`/data/playtendeux/saves/wiiu/00050000/<title ID>/user/80000001`.

## Good to know {#good-to-know}

- **Going back to the Library from a Wii U game restarts the app.** That's normal: Cemu keeps the screen.
- **A game's first start can take a few minutes** while Cemu builds its shaders, with the loading screen
  counting them. The next starts are quick.
- **Batman: Arkham Origins** needs its 60 FPS graphic pack off
  ([#15](https://github.com/premohq/Playtendeux/issues/15)).
