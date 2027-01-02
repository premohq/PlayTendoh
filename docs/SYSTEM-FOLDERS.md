# One folder

Playtendeux keeps everything in **one folder**, `/data/playtendeux` (or `Playtendeux-data` at the top of the
drive the app is installed on), by kind and then by console (`port/app/folders.h`):

```text
/data/playtendeux/
├── roms/<console>          the games: wiiu, 3ds, ds, switch, n64, n64dd, ique, nes, fds, vs, snes, satellaview,
│                           gb, gbc, sgb, gba, vb, pokemini, gw (the launcher's keys, as ps5cemu.json has them)
│   wiiu/, 3ds/, switch/    each with updates/ and dlc/
├── saves/<console>         the saves, and save states in each one's states/
├── mods/<console>          mods, graphic packs, texture packs and cheats (cheats/)
├── system/<console>        BIOS, keys and firmware
├── cores/<emulator>        each emulator's own files: cemu, azahar, melonds, eden
├── launcher/               the launcher's own: ps5cemu.json, logs, covers, caches, themes, music, amiibo,
│                           ereader, figures, es-de, reports, saves-before, previous-version...
└── folders.txt             where each part is that is not in its place (below)
```

What each emulator is given:

| Part | Wii U (Cemu) | 3DS (Azahar) | DS (melonDS) | Switch (Eden) | A classic (libretro) |
|---|---|---|---|---|---|
| `roms/` | its games folder; `updates/`, `dlc/` to install | games; `updates/`, `dlc/` (CIAs to install) | games; `slot2/` (GBA games for Slot-2) | games; `updates/`, `dlc/` read in place | games |
| `saves/` | the MLC's `usr/save`: the games' saves and the accounts (`patches/cemu` 0054) | the SD card's save data and extra data, `Nintendo 3DS/<ID>/<ID>/title/*/*/data` and `extdata` (`patches/azahar` 0039); `states/` | `.sav`, `slot2/`, `states/` | Eden's save folder (`EdenPath::SaveDir`): `user/save`, `system/save` | `.srm` and the like; `states/` |
| `mods/` | the graphic packs (`downloadedGraphicPacks/`, `mods/`, the player's), `reshade/` | Azahar's load folder (`mods/`, `textures/`), `cheats/` | `cheats/` | Eden's load folder, `cheats/` | `cheats/` |
| `system/` | `keys.txt`, `otp.bin`, `seeprom.bin` | `sysdata` (`aes_keys.txt`) | `bios7.bin`, `bios9.bin`, `firmware.bin` | `keys/`, `firmware/` | the core's system folder (BIOS, Mesen's `HdPacks/`) |
| `cores/` | `settings.xml`, `controllerProfiles/`, `mlc01/` (installed games, updates, DLC, the system), `cache/`, `log.txt` | `sdmc/` (installed CIAs), `nand/`, `camera/`, shaders, log | `microphone/` | `user/` (the NAND, with the user profiles, which Eden reads there), `config/` | none: the cores are in the app |

Eden's covers and logs are with the launcher's, `launcher/covers/switch` and `launcher/logs/eden`
(`ecam_layout::EdenCovers`, `EdenLogs`, read alike by Eden's program, `patches/eden` 0029); while
`folders.txt` keeps Eden's folder where it was, they stay in it.

`ps5paths` (`port/app/paths.h`) has a function for each part (`WiiUSaves`, `N3dsMods`, `NdsBios`,
`SwitchSaves`, `RetroSaves(key, data)`...), which every caller goes through: where `folders.txt` says, or,
before an install has chosen, where the part was.

**Not in it:** the Switch 2's program (EglantinePS5, `/data/eglantineps5`), the GameCube's and the Wii's
(Porpoise X, `/data/porpoise`) and the experimental N64 and NES programs (`/data/mupen64plus`,
`/data/fceumm`) keep their own folders, which they read themselves; and the folders other apps share stay
where they are (below).

## folders.txt

At the top of the one folder once an install has chosen it (a new install at its first start). Its first
line is `playtendeux-folders 1`; then, a tab between each field:

| Line | Says |
|---|---|
| `at <part> <folder>` | the part is kept in that folder, not in its place in the tree (a folder from before kept in use, or a folder two consoles share) |
| `moved <from> <to>` | a rename a move made, in the order made: a path saved before follows it (`ps5paths::Followed`, in `Moved` and `Relocated`), and Put back undoes it |
| `was <part> <folder>` | where a moved part was, which Put back keeps it at |

A folder under the one folder's parent (`/data`, a drive's top) is written relative to it, so a drive that
comes back as another `usbN` still finds its own. `app/system_layout.h` reads it (`ecam_layout::ReadFolders`,
`Folders::Of`, `Followed`, `SwitchFiles`), and Eden's program has the same header byte for byte
(`headless/ecam_layout.h`, `patches/eden` 0028, checked by `tools/tests/test-eden-paths.sh`), so the
launcher and Eden's program can't disagree about Eden's folder, its game files or its saves.

## Moving an install from before

`ps5folders::Start`, from `main`, at each start: after the renames of the app's old names (`/data/ps5cemu`)
and `DecideRoot`, and after a Reorganize asked for before, before any emulator's folder is decided or a file
of theirs opened (the boot log opens after it, in `launcher/logs`).

- **A new install**, or one with nothing to move at all, has the one folder at once, unasked: its data folder
  is made if it isn't there yet, the empty folders earlier starts made are removed, and the folders kept
  (below) are written down where they are. One with anything to move, the launcher's own files alone
  included, is asked.
- **An install from before** is asked once (the launcher's sheet, *Everything in one folder*): **Move them**,
  **Keep as they are**, **Not now** (asked again in a week). Settings > Game files > **One folder** has Move,
  Move the folders other apps use too, Put back, where every system's saves are, and what cannot move and
  why. The choice is written in `folders-request.txt`; the move is made as the app next starts.
- **A move** goes by consoles (`ps5folders::Look`'s groups: the launcher's first, then the Wii U's, the 3DS's,
  the DS's, the Switch's, each classic folder's). Each console's parts are renamed together, on one drive: a folder
  whatever its size, in a moment, nothing copied and no room needed. Before anything moves every rename is
  checked (a file already where one would go, or another drive), and a console that fails the check stays
  where it is. `folders-moving.txt` is written first and says what is under way; each rename can be made
  again, so the start after a power cut finishes it. A console whose rename fails half way is put back whole
  and kept. Nothing is written over or deleted: a folder that is there already is merged into entry by entry,
  and only folders the move empties are removed. `boot.log`'s `[folders]` lines say each rename.
- **Keep** writes every part where it is, for good; a part that isn't there yet goes in the tree.
- **Put back** undoes a move by `folders.txt`'s renames, the last first, with the same checks, and keeps every
  part where it was. **Go back** to a version from before (Settings > Online) needs it first, as earlier
  versions look for the files where they were.

**Never moved:**

- a games folder the player chose in Settings > Game files, and games anywhere else (USB drives, the extended
  storage, `/data/homebrew`, folders of the player's own, network shares): discovery finds them there;
- the folders other apps read too: `/data/PS5N64`, `PS5NES`, `PS5GBC` and `PS5GBA` (Yahballon's standalone
  PS5N64X, PS5NESX, PS5GBCX and PS5GBAX, `tools/retro/sources.json`) unless the player asks (**Move the
  folders other apps use too**: the Game Boy Color's, which shares `PS5GBC` with the Game Boy, then stays with
  the Game Boy's); `/data/porpoise`, `/data/eglantineps5`, `/data/prosperoeden`, `/data/mupen64plus`,
  `/data/fceumm`;
- a Switch game files folder chosen in Eden's settings, or a standalone ProsperoEden's, still used as it is;
- Cemu's MLC when its settings name one elsewhere (its saves stay in it);
- anything on another drive than the one folder (the app on a drive with the Switch's or the classics'
  files on the console's storage): used where it is.

## What is moved from where

Each emulator's folder from before: Cemu's (`/data/cemu`, the data folder's `cemu/`, or the top of the data
folder before 5.0), Azahar's, melonDS's and Eden's (in `/data`, beside the data folder on the app's drive, or
in the data folder), each classic's (`/data/PS5SNES` and the rest, `/data/PS5iQue` for the iQue's games).

Another app's folder is never one of them: the standalone Cemu PS5 keeps its data in `/data/cemu` too (its
settings in `config/`, where ours are at the top), and it is left as it is (`ecam_layout::OtherCemu`).

| From (in the emulator's folder) | To |
|---|---|
| Cemu `games/`, `updates/`, `dlc/` | `roms/wiiu/`, `roms/wiiu/updates/`, `roms/wiiu/dlc/` |
| Cemu `mlc01/usr/save/` | `saves/wiiu/` |
| Cemu `graphicPacks/`, `reshade/` | `mods/wiiu/`, `mods/wiiu/reshade/` |
| Cemu `keys.txt`, `otp.bin`, `seeprom.bin` | `system/wiiu/` |
| Cemu's folder (before 5.0: its files at the top, one by one, its shader cache from `cache/`) | `cores/cemu/` |
| Azahar `games/`, `updates/`, `dlc/` | `roms/3ds/` (+ `updates/`, `dlc/`) |
| Azahar `sdmc/Nintendo 3DS/<ID>/<ID>/title/*/*/data`, `.../extdata` | the same under `saves/3ds/` |
| Azahar `states/`, `load/`, `cheats/`, `sysdata/` | `saves/3ds/states/`, `mods/3ds/`, `mods/3ds/cheats/`, `system/3ds/` |
| Azahar's folder | `cores/azahar/` |
| melonDS `games/`, `slot2/`, `saves/`, `slot2-saves/`, `states/`, `cheats/`, `bios/` | `roms/ds/`, `roms/ds/slot2/`, `saves/ds/`, `saves/ds/slot2/`, `saves/ds/states/`, `mods/ds/cheats/`, `system/ds/` |
| melonDS's folder | `cores/melonds/` |
| Eden `roms/`, `updates/`, `dlc/`, `mods/`, `cheats/` | `roms/switch/` (+ `updates/`, `dlc/`), `mods/switch/`, `mods/switch/cheats/` |
| Eden `keys/`, `firmware/` | `system/switch/keys/`, `system/switch/firmware/` |
| Eden `user/nand/user/save/`, `user/nand/system/save/*` (but the user profiles, `8000000000000010`) | `saves/switch/user/save/`, `saves/switch/system/save/` |
| Eden `covers/`, `logs/` | `launcher/covers/switch/`, `launcher/logs/eden/` |
| Eden's folder | `cores/eden/` |
| A classic's `games/`, `saves/`, `states/`, `system/`, `cheats/` | `roms/<console>/`, `saves/<console>/`, `saves/<console>/states/`, `system/<console>/`, `mods/<console>/cheats/` |
| The launcher's files at the top of the data folder (a list: `ps5cemu.json`, `logs`, `covers`, `cache` (what is in it, but a Cemu shader cache from before 5.0, which goes to Cemu's), `themes`, `music`, `amiibo`, `figures`, `es-de`, `reports`, `saves-before`, `previous-version`...) | `launcher/` |

Anything else at the top of the data folder, a game dropped there included, stays.

## Old layouts

An install that has not chosen, or kept its folders, keeps working as before: the code that found each
system's folder before (`ecam_layout::System`, `::Cemu`, `::Eden`, the `.ecam-separated-v2` markers, Cemu's
files at the top) still answers while there is no `folders.txt`, and fills it once. A Reorganize asked for
before the update (`reorganize.txt`) is finished first; *A folder for each system* is no longer a choice.
Save backups keep their format (`wiiu/save`, `3ds/sdmc`, `retro/gbc/saves`...): only where they are read
from and restored to follows the one folder, so older backups restore into it. A file a restore replaces is
kept in `launcher/saves-before`, or, for a part kept on another drive, in that system's own `saves-before`.

`tools/separate-systems.py`, the computer copy into a folder for each system, is for 5.x installs only.

## Tests

`tools/tests/test-folders.sh` (the Tests workflow): a new install, 6.0's empty folders, 5.x's folders in
`/data`, an install from before 5.0, a file in the way, Keep, the shared folders, a chosen Switch folder,
Put back giving every file back as it was, a power cut before each rename finished by the next start as an
uncut move, `ps5paths` answering from `folders.txt`, and the same with `lstat` refused as in an app without a
HEN. `test-eden-paths.sh` checks Eden's program and the launcher choose alike from `folders.txt`;
`test-saves.sh` and `test-saves-paths.sh` the backups.
