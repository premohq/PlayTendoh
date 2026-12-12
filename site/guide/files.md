# Where your files go

**Put your games anywhere.** On a USB drive, the extended storage, in `/data/playtendeux` (a folder made for
you) or `/data/homebrew`, in any folders: one per console, or all together. Playtendeux finds them as it
starts and when you plug in a drive, and plays them where they are ([how it looks](setup-check.md#finding-games)).
BIOS files, Switch keys and firmware, and the Wii U's `keys.txt` can go anywhere too: Playtendeux finds them
and, when you say so, copies each into its emulator's own folder ([copying](setup-check.md#files-to-copy)).

Everything Playtendeux keeps is in **one folder**, `/data/playtendeux`, by kind and then by console. The app
makes every folder itself the first time it starts. This page is the whole map; each system's page has the
detail.

```text
/data/playtendeux/
├── roms/        your games, a folder for each console (wiiu, 3ds, ds, switch, n64, snes, gba...)
├── saves/       every console's saves, and save states in each one's states/
├── mods/        mods, graphic packs, texture packs and cheats, a folder for each console
├── system/      BIOS, keys and firmware, a folder for each console
├── cores/       each emulator's own files (cemu, azahar, melonds, eden): nothing to put in by hand
└── launcher/    Playtendeux's own: its settings, logs, covers, themes, music, amiibo and figures
```

**Settings > Game files > One folder** shows where every system's saves are. An install from before this
was asked once ([below](#older-install)).

## Anywhere, and the drop folder {#anywhere}

| Put it in... | And Playtendeux... |
|---|---|
| any folder on a **USB drive** or the **extended storage** | finds it at the next start, or as soon as you plug the drive in |
| **`/data/playtendeux`**, in any folders | finds it at the next start |
| `/data/homebrew`, or a folder of your own in `/data` | finds it at the next start (another app's own folder is never looked into) |
| a system's own folder (below) | lists it as always |

A game is listed on its system's side, which is turned on in the bar if it was hidden (unless you hid it
yourself). Take a drive out and its games leave the Library; put it back and they return. A system whose
games folder you chose in **Settings > Game files** uses that folder only.

## Every system at a glance {#folders}

| System | Your games | Keys, firmware, BIOS | Updates and DLC |
|---|---|---|---|
| [Wii U](wii-u.md) | `roms/wiiu` | `system/wiiu/keys.txt`: only for encrypted `.wud` and `.wux` | `.wua` has them; unpacked ones in `roms/wiiu/updates` and `roms/wiiu/dlc`, installed from the app |
| [3DS](3ds.md) | `roms/3ds` | none (games must be decrypted); `system/3ds` optional | `.cia` files in `roms/3ds/updates` and `roms/3ds/dlc`, installed from the app |
| [DS](ds.md) | `roms/ds` (GBA games for Slot-2 in `roms/ds/slot2`) | optional: `system/ds` | none |
| [Switch](switch.md) | `roms/switch` | `system/switch/keys` (`prod.keys`, `title.keys`) and `system/switch/firmware` | beside the game, in its folder, or in `roms/switch/updates` and `roms/switch/dlc` |
| [Switch 2](switch-2.md) | `/data/eglantineps5/roms`, a folder or `.nup` each | `/data/eglantineps5/keys` and `/data/eglantineps5/firmware` | `/data/eglantineps5/updates` and `/data/eglantineps5/dlc` |
| [GameCube](gamecube-wii.md) | `/data/porpoise/games/GameCube` | none | none |
| [Wii](gamecube-wii.md) | `/data/porpoise/games/Wii` | none | none |
| [The classics](classics.md) | `roms/nes`, `roms/snes`... ([every one](classics.md#games)) | a BIOS in `system/<console>`, for a few of them | none |

The folders in `roms/`, `system/` and the rest are in `/data/playtendeux`. The Switch 2's, the GameCube's and
the Wii's are still their own programs' folders, which those programs read themselves.

**Your own folder instead:** on each system's side, **Settings > Game files**, its first row (the games
folder) chooses one, on the PS5, a USB drive or the extended storage, and subfolders are searched. While a
system uses its own folder, the row says where else its games were found ("Found in USB drive 1 / roms");
once you choose one, that folder is the system's only one.

![The Wii U side's Settings > Game files: its games folder first, then Look for games now, Network shares, disc keys, and updates, DLC and mods.](img/game-files.jpg)

> [!TIP]
> After you copy games in, a system's Library finds them the next time you open it, or at once with
> **Settings > Game files > Look for games now**.

## Games on a computer or NAS {#network-shares}

Games can stay on a computer or a NAS on your network, shared over SMB or NFS: **Settings > Game files >
Network shares** adds one, on every system. With a big library, a share is only
looked through when you ask (**Look for games now**), and the side shows the games it found there last
time at once; **Look on network shares at every start** brings the look back at every start. The list of
shares scrolls, and L1 and R1 go a page at a time.

**Switch and Switch 2 games** are copied to the PS5 the first time they start, as their emulators can't read a
share: the progress is on screen, and Circle cancels. A Switch game's newest update and its DLC come with it.
After that only what changed is copied, and the game starts from its copy even with the computer off. A copy
needs the game's size plus 256 MB free; the ones played longest ago make room for new ones, and **Settings >
Diagnostics > Game copies** deletes them.

## Everything else {#everything-else}

| What | Where |
|---|---|
| Amiibo dumps (`.bin`) | `launcher/amiibo` |
| Skylanders, Disney Infinity and LEGO Dimensions figures (Wii U) | `launcher/figures/skylanders`, `infinity`, `dimensions` |
| Your own launcher music (`.mp3`, `.wav`) | `launcher/music` |
| Your own themes (`.json`) | `launcher/themes` |
| Logs (`boot.log` and the emulators') | `launcher/logs`; copy them with **Settings > Diagnostics > Copy logs to USB** |
| Wii U saves and accounts | `saves/wiiu` |
| 3DS saves | `saves/3ds` (as on a 3DS's SD card: `Nintendo 3DS/.../title` and `extdata`), save states in `saves/3ds/states` |
| DS saves | `saves/ds`, Slot-2 saves in `saves/ds/slot2`, save states in `saves/ds/states` |
| Switch saves | `saves/switch/user/save` |
| The classics' saves | `saves/<console>`, save states in `saves/<console>/states` |
| Wii U graphic packs | `mods/wiiu` (the community packs download by themselves into it) |
| Wii U mods to add | `playtendeux/mods` on a USB drive ([Wii U mods](wii-u.md#mods)) |
| 3DS mods, textures and cheats | `mods/3ds/mods`, `mods/3ds/textures`, `mods/3ds/cheats` |
| Switch mods and cheats | `mods/switch`, `mods/switch/cheats` |
| The DS's and the classics' cheats | `mods/<console>/cheats` |
| Pictures the 3DS's cameras see | `cores/azahar/camera` |

Every path in this table is in `/data/playtendeux`.

**Back up your saves:** **Settings > Backups > Back up to USB** copies every system's saves, save states
and Wii U accounts to the first USB drive plugged in (never the games), and **Restore from USB** puts a
backup back.

## Getting files onto the PS5 {#copying}

- **FTP:** an FTP client on your computer (FileZilla, WinSCP...) and your HEN's FTP server.
- **A USB drive:** copy the files onto it on your computer, then into place with a file manager on the
  PS5.
- **Your phone or computer, through Playtendeux,** once it runs: below.

### From a phone or computer {#from-a-phone}

Playtendeux has a page any browser on your network can open, to send it files with no FTP and no USB
drive:

1. Turn on the **remote touch screen**: on the 3DS or DS side, **Settings > Controls > Remote touch
   screen**; on the Wii U side, **Settings > System > Remote touch screen**.
2. On a phone or computer on the **same network** (not a guest Wi-Fi), open the address it shows:
   `http://<your PS5's address>:8080/`.
3. Choose **Add files to the PS5**, pick where they go (a system's games, Switch keys or firmware, amiibo,
   the 3DS camera, music), choose the files and **Send**.

A file of the same name that's already there is never replaced, and one cut short is removed, so send it
again. Anyone on your network can open the page while it's on: turn it off on a network you share.

## The app on a USB drive or the extended storage {#app-on-a-drive}

When Playtendeux itself is installed on a drive ([Install](install.md#on-a-drive)), its one folder is there
instead: a **`Playtendeux-data`** folder at the top of the drive in place of `/data/playtendeux`, laid out the
same way. A system's files already on the console's own storage (Switch keys and saves in `/data/eden`, the
classics' saves in `/data`) stay there and are used there, as a move can't take them to another drive without
copying. The Setup check's **Storage** row names the folder in use.

## An install from before {#older-install}

An install from a version before the one folder keeps its folders where they were (`/data/cemu`,
`/data/azahar`, `/data/melonds`, `/data/eden`, `/data/PS5SNES` and the rest, or all of them in
`/data/playtendeux`) and keeps working there. At a start the app asks once, **Everything in one folder**:

- **Move them**: Playtendeux restarts and moves them in as it starts. Each folder is renamed, so it takes a
  moment whatever its size, needs no free space, copies nothing and deletes nothing. A console with a file
  in the way, or on another drive, stays where it was, and the start after says so.
- **Keep as they are**: every folder stays where it is, for good. Only what isn't there yet goes in the one
  folder.
- **Not now**: asked again a week later.

What never moves: a games folder you chose in **Settings > Game files**, games anywhere else (a USB drive, the
extended storage, a folder of your own), and folders other apps use too: `/data/PS5N64`, `PS5NES`, `PS5GBC`
and `PS5GBA` (the standalone N64, NES and Game Boy apps), `/data/porpoise`, `/data/eglantineps5`,
`/data/prosperoeden`, `/data/mupen64plus` and `/data/fceumm`. **Settings > Game files > One folder > Move the
folders other apps use too** moves the first four as well, if you don't play in those apps.

**Settings > Game files > One folder** moves them later, says what couldn't move and why, and **Put the
folders back** puts every folder back where it was. Go back to an earlier version (Settings > Online) needs
that first: earlier versions look for the files where they were.

> [!NOTE]
> Nothing here comes with the app: no games, keys, firmware or BIOS. Dump them from consoles and games you
> own.
