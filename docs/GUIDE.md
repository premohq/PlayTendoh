# Playtendeux guide

Everything the [README](../README.md) leaves out: the launcher, each system, where games and files go,
the controls and in-game menus, the remote touch screen, saves, mods and what to do when something goes
wrong.

- [The launcher](#the-launcher) · [Wii U](#wii-u-cemu) · [3DS](#nintendo-3ds-azahar) · [DS](#nintendo-ds-melonds)
- [Game files](#game-files) · [Controls](#controls) · [Remote touch screen](#remote-touch-screen-a-phone-as-the-second-screen)
- [Amiibo, save states and cheats](#amiibo-save-states-and-cheats) · [Mods](#mods) · [Online](#online) · [Where files are stored](#where-files-are-stored)
- [Reporting problems](#reporting-problems) · [Known issues](#known-issues)

## The launcher

| Button | Action |
|---|---|
| L1 / R1 | Previous or next console, and the Timeline after the last one (the Library) |
| L2 / R2 | The Library or Settings |
| Touchpad click | The next console |
| R3 | Orbit: Home, what you played last on every console |
| Cross | Play the game, or open what's focused |
| Options | A game's options: its hub, its game settings, favourite, hide |
| Square / Triangle | Sort and search (Library); a setting's help (Settings), and Square back to Default (game settings) |
| Circle | Back |

The app opens on the Library of the side a game came back from, or else the side you used last,
with the game you played last in focus. You can switch sides without the app restarting, and a
Wii U, 3DS or DS game comes back to the library without it either (its emulator shuts down first; a
game on another emulator after it, or any game after a Wii U one, starts the app over, as every game
used to). Each emulator's core only starts
with one of its games, so the emulators never run at the same time, and the launcher's background
work stops before a game starts.

- **Library:** your recently played games' box art from [GameTDB](https://www.gametdb.com/) in a row
  (its icon until the cover arrives), then every game as a list, with sorting and search
- **Game pages:** a game's description, developer, publisher, release date, genre, players and
  rating from GameTDB, and how it runs, from players' reports; a Wii U game's graphic packs
- **Settings:** opens over the Library, for the side you're on and nothing else: one short list of
  pages with icons, twelve at most so the list never scrolls (Language, Graphics, Controls, System,
  Game files, Saves, Online, Launcher, Play time, Diagnostics, About, and the side's own: Screens on
  the 3DS and the DS, Performance on the Switch), a line under each setting saying what it does, and
  Triangle for more. Related settings sit behind one row with a ›: the sound is on System; the remote
  touch screen on Controls (the Wii U's System, with its USB devices); the Switch's rooms
  (Multiplayer) and the 3DS's Artic Base on Online; the Switch's players on Players and saves.
- **Game settings:** Options on a game, then **Game settings**: the same pages for that game alone.
  Each value shows **Default** (its side's) until you change it, Square puts it back, and the in-game
  menu saves its changes to the game's settings when it has some. **Controls** gives a 3DS, DS or Switch
  game buttons of its own; in a classic's or a Wii U game, turn on **Settings for this game only** in the
  in-game menu, then change its **Buttons** (on the Wii U, each player's whole controller is the game's).
- **Music and menu sounds:** an original setup theme, or your own: put MP3 or WAV files in
  `/data/playtendeux/launcher/music` and choose one, or *Shuffle your music*, in **Settings > System > Launcher
  sound**, which also sets its volume or turns it off
- **The Library:** your recently played games first, then every game on the side as a list, with
  Sort (Square) and Search (Triangle); L2 and R2 go to the Library and Settings. **Settings > Launcher > Library
  filters** adds a row of filters over the list (All, Recently added, Favourites, Graphic packs on).
  Sort's last choice, **Surprise me**, puts the focus on a game of the list by chance, and keeps the
  order.
- **Hide a game:** **Hide from the Library** in a game's Options menu leaves it out of the list and
  Recently played, for demos, homebrew and clutter. Search still finds it, and so does a **Hidden**
  filter, after the others while the side hides a game (with the filters' row on). **Back in the
  Library**, in the same menu, puts it back.
- **Play time** (**Settings > Play time**): each side's hours and how many of its games were played,
  all the sides' together, and the ten most played games. A game's own time shows in the list and on
  its page.
- **Themes** (**Settings > Launcher > Theme**) change how the launcher looks, never what it does:
  Light (the default), Link Jack (frosted glass over each side's colours), Classic (3.0)'s deep blue,
  Eden (after ProsperoEden's look) and Midnight (true black, for OLED screens). Your own: a JSON file in
  `/data/playtendeux/launcher/themes`; the Theme row's help (Triangle) shows the format. **Settings > Launcher >
  Sides** hides any side you don't use.
- **What's new:** on the first start and after an update, the app opens once on what the version
  brings.
- **Screensaver:** after five minutes with no button pressed, the launcher dims, so a still menu does
  not mark an OLED TV. Any button wakes it, and does nothing else.
- **Home screen tiles:** **Add to home screen** in a game's Options menu makes the game a tile of its
  own on the PS5's home screen (the open PS5 Forwarder Format, in `/data/homebrew`), with its box art.
  ShadowMount Plus shows it; starting it opens the game straight away and closes the app after it.
  Tiles need elfldr on port 9021, which the app also uses to put a tile in `/data/homebrew` when the
  sandbox can't. **Remove from home screen**, in the same menu, takes it away again.
- **Your language:** the menus follow the PS5's language; **Settings > Language** chooses another.
  A game's name follows it on every system where the game has one in that language, as a console set to it
  would show; the others keep the English name, or their file's. A name of your own stays as you wrote it, and
  search finds a game by its file's name too.

### EmulationStation, the other frontend

An app built with it (`make esde`) can open on **EmulationStation** (ES-DE) instead of the launcher:
**Settings > Launcher > Start in EmulationStation**: ES-DE's own menus, its themes (Alekfull NX by
default) and its scraper for box art, screenshots and videos, in Mihawk's PS5 port of it.

- Its themes, in its UI Settings: Alekfull NX (the default), Art Book Next, Artflix Revisited, Colorful
  Revisited, Colorful Simplified, PlayStation X and RetroFix Revisited, each with art for every one of
  Playtendeux's systems (the build checks it).
- It shows the sides the bar shows, as ES-DE's own systems (so its themes have their art), with the
  games each side's library lists: open a side once in Playtendeux, or **Look for games now**, for its
  games to be there. Favourites follow whichever of the two you changed last; hidden games stay hidden.
- Every game plays in Playtendeux, with its side's emulator, settings, saves and in-game menu. When it
  ends, EmulationStation opens again on that game, its play count and time added. A game that cannot
  start says why there.
- **Hold L1** as Playtendeux starts for this launcher instead, or quit EmulationStation (its menu's
  **Quit**): Playtendeux's own launcher opens, with its Settings.
- ES-DE's settings, game lists and scraped media are in `/data/playtendeux/launcher/es-de` (on the app's drive, with
  the rest of its data, when it is there); its interface is in English.

## Wii U (Cemu)

- Cemu's x64 recompiler, at the PS5's 3840x2160 output, with a choice of upscaling filter (Bicubic
  by default), 120 Hz on displays that support it, and frame pacing (**Settings > Graphics > Frame rate**, or
  the in-game menu's Graphics) that holds a game to an even 60 fps at 120 Hz or 30 fps at 60 Hz.
- Plays WUA, WUD/WUX and unpacked games from any folder the PS5 can read, unpacked games in `.zip`,
  `.7z`, `.rar` and tar archives too ([how](#games-in-archives)).
- The Cemu community graphic packs, organized by folder like Cemu's Graphic Packs window, with a
  dropdown for each preset. They are not in the app's download: the first time the Wii U side starts
  without them, it downloads GitHub's latest release in the background (about 3 MB), and
  **Settings > Online > Community graphic packs** brings them up to date.
- Player 1's DualSense is the GamePad and other signed-in players get Pro Controllers, up to four
  players. Each player can be a GamePad, Pro Controller, Classic Controller, or Wii Remote with or
  without a Nunchuk, with motion controls, rumble, stick deadzones and button mapping. In a game, each
  player's light bar has a colour of its own, as the PS5 lights them: 1 blue, 2 red, 3 green, 4 pink.
- The TV or the GamePad screen as the main picture, with the other one in a corner if you want, the
  game showing through it as much as you like (Screens > Corner opacity); the touchpad works as the
  GamePad's touch screen.
- Updates and DLC: **Settings > Game files > Updates, DLC and mods** looks on every USB drive, extended
  storage, the games folder and `/data`, lists what it finds by game with what is installed now, and
  installs one with Cross or every new one with Square (Triangle picks a folder by hand). A game's own
  are in its Options menu too. Unpacked updates in your game folder and WUAs are picked up as they are.
  **Remove its update or DLC**, in a game's Options menu, takes an installed one out of `mlc01` again
  (one that keeps the game from starting, say); Updates and DLC puts it back.
- **Accounts** (**Settings > Accounts and saves**): up to twelve Wii U accounts, each with its own
  saves, or one for each PS5 user, so everyone who signs in to the PS5 plays on their own saves.
- **Output resolution**, for all games or for one: 2160p (the default), 1440p or 1080p sent to the TV, which the
  PS5 scales to the screen. Less work for the GPU; the *Upscaling* row names the size chosen.
- **AMD FSR 1** as the fifth *Upscaling* filter, in Settings, a game's settings and the in-game
  menu: a sharper picture for a game drawn below 4K.
- **Frame generation** (**Settings > Graphics > Frame rate**, a game's settings or the in-game menu;
  off by default): while a game takes two refreshes a frame or more,
  [MihawkGen](https://github.com/mihawk-99/PS5_MihawkGen), the frame generation Eden uses, makes a
  picture between each two frames, so a game at 30 fps is shown at 60 (at 60 on a 120 Hz TV). A
  faster game is shown as it is. It costs the GPU about 2 ms a picture at 4K and adds a little delay.
- Amiibo, from the in-game menu (see [Amiibo, save states and cheats](#amiibo-save-states-and-cheats)).
- Text entry with Cemu's on-screen keyboard.

## Nintendo 3DS (Azahar)

- Based on Mihawk's PS5 build of Azahar, with dynarmic's ARM recompiler. A New 3DS is emulated.
- 1x to 10x internal resolution (6x, 2400x1440, by default), texture filters (Anime4K, Bicubic,
  ScaleForce, xBRZ, MMPX), and shaders compiled in the background so games don't stutter.
- **Frame generation**, as on the Wii U side (**Settings > Graphics**, a game's settings or the
  in-game menu; off by default): a 3DS game at 30 fps is shown at 60.
- **3D for red and cyan glasses** (**Settings > Graphics** or a game's settings; off by default): the
  3DS's 3D, both eyes' pictures in one as Azahar's anaglyph mode makes them, for cheap red and cyan
  glasses, with the 3D slider all the way up.
- Screen layouts: a large top screen with the bottom one beside it, the top screen only, side by
  side, or stacked; either screen can take the main spot.
- **Borders:** Midnight, Waves, Aurora, Shell or Playtendeux artwork around the screens in every layout, from
  **Settings > Screens** or the in-game menu.
- **Screen rotation** (**Settings > Screens** or the in-game menu's Screens and border), as on the DS
  side: upright, 90° right, upside down or 90° left, for the games held on their side like a book,
  for the side or one game. The touch screen turns with the screens.
- **Screen gap** (**Settings > Screens**, or a quick action in the in-game menu, on the DS side too):
  the two screens held apart, as the console's hinge holds them, one above the other, side by side or
  turned like a book.
- **Touch without the bottom screen** (**Settings > Screens** or the in-game menu, off by default, on
  the DS side too): with the top screen alone on the TV, the touchpad still touches the bottom screen,
  its cursor over the top one, for games that ask for a touch now and then (Star Fox 64 3D). A game
  can have its own.
- **The right stick as the stylus** (**Settings > Screens**, for the side or a game, off by default, on
  the DS side too): pushed, it touches the bottom screen in its middle and drags the touch; let go, the
  touch lifts. The stick is then no C-stick.
- DualSense: A on Circle and B on Cross like a real 3DS (or swapped), circle pad and C-stick on the
  sticks, ZL/ZR on L2/R2, motion from the gyro and accelerometer, and every button remappable in
  **Settings > Controls > Buttons**. The touchpad is the bottom screen.
- Save states, cheats and amiibo in the in-game menu, plus custom textures and mods.
- System region, language and CPU clock in **Settings > System**, with the 3DS Home Menu.
- Games in `.zip`, `.7z`, `.rar` and tar archives, unpacked once, the first time they start
  ([how](#games-in-archives)).
- Install CIA files (games, updates and DLC) from **Settings > Game files > Install a CIA file**.
- **Artic Base:** play a game straight from your own 3DS over the network. Start Artic Base on the
  3DS, open **Settings > Online > Artic Base** and enter the address the 3DS shows. The same page runs the Artic Setup Tool, which copies your 3DS's system files.
  The setup needs no keys from you: Azahar's own are built in, as in its official builds. An
  `aes_keys.txt` in `/data/playtendeux/system/3ds` takes the place of all of them, so leave it out
  unless it is complete; when it lacks what the setup needs, the 3DS's screen says so.
- An on-screen keyboard for games that ask for text.
- **The cameras see a picture:** put a PNG or JPEG in `/data/playtendeux/cores/azahar/camera`, or send one
  from a phone with the remote touch screen's **Add files to the PS5** (**3DS camera**), and both of
  the 3DS's cameras see the newest, fitted on white: a QR code for Pokémon's QR Scanner, a Mii or an
  Animal Crossing design to scan. It is read again each time the game turns a camera on. With no
  picture there, they see black.

## Nintendo DS (melonDS)

New in 4.0.0: a side of its own, in melonDS's green, to the right of the 3DS.

- melonDS 1.1's core, with its ARM recompiler in the executable memory the PS5 gives (its
  interpreter otherwise) and its software renderer on a thread of its own.
- **Internal resolution** (**Settings > Graphics**, for the side or a game, or the in-game menu's Graphics): 3D
  scenes at 1x to 4x the DS's 256 x 192, on both screens. 1x, the default, is melonDS's own renderer; above it
  Playtendeux draws the 3D itself, on the PS5's processor. Sprites and flat pictures stay as the DS has them.
  If a game slows down, go down a step.
- The two screens at 4K, with a **Sharp**, **Smooth**, **Square pixels** or **LCD** filter, in the same layouts
  and borders as the 3DS side's, set apart from them (**Settings > Screens**).
- **Screen rotation** (**Settings > Screens** or the in-game menu's Screens and border): upright, 90°
  right, upside down or 90° left, for Hotel Dusk and the other games held on their side, for the side
  or one game. The touchpad follows the bottom screen as the TV shows it.
- **Touch without the bottom screen**, as on the 3DS side: the touchpad touches the bottom screen
  while only the top one is shown.
- DualSense: A on Circle and B on Cross like a real DS, the left stick as a second D-pad, every
  button remappable (**Settings > Controls > Buttons**), the touchpad as the touch screen, and R3 held to blow
  into the microphone.
- Save states (five slots, each with a picture of the game as it was saved, as on the classics), melonDS's `.mch`
  cheats and the same in-game menu as the 3DS side's.
- Games in `.zip`, `.7z`, `.rar` and tar archives play as they are, as in melonDS's own frontend.
- No BIOS needed: melonDS's own replacements run most games. Your own DS's `bios7.bin`, `bios9.bin`
  and `firmware.bin` in `/data/playtendeux/system/ds` are used when they are there
  (**Settings > System**).
- **The microphone** (**Settings > System**, for the side or a game): what the DS hears while R3 is
  held. **Noise** (as before), **Silence**, or **A recording**: a WAV file (16-bit mono PCM, 8,000 to
  48,000 Hz, up to 16 MB) in `/data/playtendeux/cores/melonds/microphone/<the game's file name>.wav`, or
  `/data/playtendeux/cores/melonds/microphone.wav` for every game, played over and over while R3 is held. Nothing is
  recorded from a real microphone. A recording that cannot be read gives noise, and a notification.
- **Touch calibration** (**Settings > Screens > Touch**): moves the touchpad's cursor left, right, up or down
  (up to 20%) and scales it (50% to 150%), for a game where touches land off the mark. The remote
  touch screen is not changed.
- **The right stick as the stylus** (**Settings > Screens > Touch**, for the side or a game, off by default):
  pushed, it touches the bottom screen in its middle and drags the touch as far and as long as it is
  pushed; let go, the touch lifts. Metroid Prime Hunters aims that way. The stick's directions then do
  nothing else.
- **A GBA cartridge in Slot-2** (**Settings > System**, off by default): for the DS games that read a
  GBA game in their second slot, as Pokémon Diamond and Pearl's Pal Park does. Put the GBA game in
  `/data/playtendeux/roms/ds/slot2` named as the DS game's file, ending `.gba`, with its `.sav` beside it if it
  has one; the cartridge's save is then kept in `/data/playtendeux/saves/ds/slot2` (and in backups), and the
  files you put in `slot2` are never written. A DS game with no cartridge there starts with the slot
  empty. It does not play GBA games.
- **DSi games:** one made for the DSi alone, from a cartridge, plays as a DSi, with your own DSi's
  `dsi_bios9.bin`, `dsi_bios7.bin`, `dsi_firmware.bin` and `dsi_nand.bin` in the DS's BIOS folder. The NAND is
  written to as the DSi runs: keep a copy elsewhere. A DS game with DSi extras plays as a DS game.
- Not there: DSiWare (the DSi's downloads) and the DS's wireless.

## Nintendo Switch (Eden)

New in 5.0.0: a side of its own, in the Switch's red, to the right of the DS.

- [Eden](https://github.com/eden-emu/mirror), the Switch emulator, in Sword's PS5 port,
  [ProsperoEden](https://github.com/Swordpdf/ProsperoEden) (with this repository's `patches/eden`). It
  is a program of its own in the app's `eden/` folder: Play starts it with the game, and when the
  game ends it starts Playtendeux again, on the Switch side. A game's home screen tile closes the app
  instead, as on the other sides.
- **Settings** on the Switch side: the internal resolution (0.5x to 4x of the game's own 720p
  handheld or 1080p docked), upscaling to the size sent to the TV (FSR 1 among them), ASTC textures (compressed, or full
  quality for a game whose textures look blocky), FSR 1's sharpening, **anti-aliasing** (FXAA or
  SMAA; off by default), **frame generation** (ProsperoEden's own: a game at 30 fps shown at 60; off
  by default. It is Lossless Scaling's when your own copy of its `Lossless.dll`, from the Lossless
  Scaling you bought, is in `/data/playtendeux/cores/eden/user/lossless`, steadier and with fewer artefacts on grass and
  water; else MihawkGen's, which needs nothing. `boot.log` says which), the performance overlay, the volume, the sticks' deadzone, and in
  **System** docked or handheld, the **controller type** (automatic, Pro Controller, handheld, a
  Joy-Con pair or a single Joy-Con) and the **speed limit** (100% to 300%, or none: a game held to 30
  fps can reach 60 where the PS5 has the time to spare). A game can have its own of each (**Game
  settings**), as on the other sides.
- **The loading screen and the in-game menu are Playtendeux's**: a Switch game starts with the app's
  loading screen from its first moment (its cover, its name, what is loading), and **touchpad click
  + Options** opens the same in-game menu as on the other sides: graphics (the upscaling filter, FSR
  sharpening, anti-aliasing, frame generation when the game started with it on, the performance
  overlay), the speed limit, the volume, controls (docked or handheld, the controller type, vibration,
  the stick deadzone), **amiibo** (dumps in `amiibo/` touched to the controller when the game asks,
  as on the Wii U side), the room and who is in it, and Quit to the library. Each changes at once,
  and what you change is kept for the next games. The game runs on behind the menu with its
  controller still, as a Wii U game does.
- **Multiplayer** (**Settings > Online > Multiplayer** on the Switch side): ProsperoEden's rooms, in the app.
  Choose one of the public rooms (ProsperoEden's own featured rooms first) or a private one by its
  address, port and password, and a nickname; each Switch game then joins it as it starts, and you
  choose Local Wireless (or local play) in the game to play with the others in it. A room that
  cannot be joined brings you back to the library with why.
- **ProsperoEden's own screens never show**: its launcher is not opened from the app. A game that
  does not start, stops with an error or crashes comes back to Playtendeux's library, which says why,
  a home screen tile's game too.
- **Covers**: GameTDB's box art, or each game's own icon (**Settings > Online > Box art > Switch covers**).
- Your Switch's **keys** and **firmware** are needed, dumped from your own console: see
  [Game files](#nintendo-switch).
- Eden reaches `/data` as Playtendeux does: through etaHEN with `PPSA99360` in its app jailbreak list
  (or OnionHEN's `exact_title_ids`), else through its own helper and the console's ELF loader on port
  9021. Without it Eden reads no keys or games, and its launcher says so.
- **Mods and cheats**, each on or off (a game's **Game settings > Mods** and **Cheats**): the ones in
  the game's `mods` and `cheats` folders (see [Game files](#nintendo-switch)) and in its game folder,
  listed and grouped as Eden applies them, with a switch for all of them. Choices apply from the
  game's next start; the files are never moved.
- **Picture effects** (**Settings > Graphics > Picture effects**, or a game's): FSR sharpening,
  anti-aliasing, and Eden's ReShade looks over the
  picture (Anime, Cinematic, Clean, Dreamy, Retro, Vivid, or Off), or your own: `.fxp` presets in
  the game's `reshade` folder or in `/data/playtendeux/cores/eden/user/post_presets`.
- **Players** (**Settings > Players and saves > Players**): Eden's players, each with saves of their own. Choose who plays
  (remembered for each PS5 user), make a new one, rename one, or remove one from the list (their
  saves and settings stay; the list from before is kept as `profiles.dat.ecam-before`).
- Saves are Eden's, in `/data/playtendeux/saves/switch/user/save`. **Back up to USB** takes them, with
  Eden's user profiles, as it does every side's saves. A game's **Saves** backs up and restores that
  game's alone, and copies the chosen player's save to a USB drive (`Playtendeux-exports`, as folders
  another emulator can take) or takes one from it: `Playtendeux-imports/<title ID>` with the same
  folders, or a copy of Ryujinx's folder in `Ryujinx` on the drive. **Take a save** also lists the
  standalone ProsperoEden's players on the same PS5 (`/data/prosperoeden/user`), by name, for a game
  started there. Every file is copied and checked before the save is replaced (ProsperoEden's own is
  left as it was), and the save it replaces is kept in `/data/playtendeux/cores/eden/save-transfer-recovery`.

## Game files

A side's games folder can be on the PS5, a USB drive, or a network share (a computer or NAS over SMB
or NFS: **Settings > Game files > Network shares**). Each side looks through its
folder for new games when it opens, except a folder on a network share: with a large library that is
a long wait at every start, so the side shows the games it found there last time at once ("As found
last time" beside the Library's count). **Settings > Game files > Look for games now** looks again
after you add games; **Look on network shares at every start** brings back the look at every start.

### Wii U

Put games in `/data/playtendeux/roms/wiiu`, or pick another folder in **Settings > Game files** on the Wii U side.

```text
<game folder>/
├── Game.wua                        # Wii U archive: game, update and DLC in one file
├── Game.wux                        # or Game.wud
└── Game/                           # unpacked game
    ├── code/
    ├── content/
    └── meta/
```

Encrypted WUD and WUX dumps also need their disc keys in `/data/playtendeux/system/wiiu/keys.txt`. An
install from before that kept its folders keeps its keys, settings and storage where they were; the Setup
check shows the keys path in use ([One folder](SYSTEM-FOLDERS.md)). Unpacked update and DLC sources can go in `/data/playtendeux/roms/wiiu/updates` and `/data/playtendeux/roms/wiiu/dlc`;
**Updates and DLC** discovers them and installs them into Cemu's `mlc01` storage.

An unpacked game can also stay in a `.zip`, `.7z` or `.rar` archive, or a `.tar` (`.tar.gz`,
`.tar.xz` and the like), one game to an archive: its first folder by name with `code`, `content` and
`meta` in it is the game ([how it starts](#games-in-archives)). Updates and DLC are not read from
archives: unpack them, then install them from **Settings > Game files > Updates, DLC and mods**. In a `.7z`
or `.rar`, give the game's folder a name without accents or symbols such as ™: the app may not read
those names there. A `.zip` has no such limit.

### Nintendo 3DS

Put games in `/data/playtendeux/roms/3ds`, or pick another folder in **Settings > Game files** on the 3DS side.

- `.3ds`, `.cci`, `.cxi` and `.app` dumps, `.3dsx` and `.elf` homebrew, and Azahar's compressed
  formats (`.z3ds`, `.zcci`, `.zcxi`, `.z3dsx`) play directly. The library reads a compressed game's
  name, icon and box art as it does any other's.
- `.cia` files, and Azahar's compressed `.zcia`, are installed first from **Settings > Game files > Install a CIA
  file**; updates and DLC too. Azahar only installs fully decrypted CIAs, the game inside included.
- Dumps must be decrypted too: Azahar plays no encrypted game, whatever keys it has. Decrypt them on
  your 3DS first (GodMode9).
- A game can also stay in a `.zip`, `.7z` or `.rar` archive, or a `.tar` (`.tar.gz`, `.tar.xz` and
  the like), one game to an archive: its first ROM by name is the game, CIA files aside (they are
  installed, not played) ([how it starts](#games-in-archives)).

### Nintendo DS

Put games (`.nds`) in `/data/playtendeux/roms/ds`, or pick another folder in **Settings > Game
files** on the DS side. A save (`.sav`) beside a game is taken the first time it starts; from then on
saves are in `/data/playtendeux/saves/ds`.

A game can stay in its `.zip`, `.7z` or `.rar` archive, or a `.tar` (`.tar.gz`, `.tar.xz` and the
like): its first `.nds` by name is the game, read into memory when it starts, and nothing is
extracted. Its saves are named by the archive, as a game's are by its file.

### Nintendo Switch

Put games in `/data/playtendeux/roms/switch`, or pick another folder in **Settings > Game files** on the
Switch side. With the app installed on a USB drive or
the extended storage, the one folder is on that drive instead (see
[Everything on the app's drive](#everything-on-the-apps-drive)); the Setup check names the folder.

A folder on a network share works too, for the Switch 2 as well. Their emulators cannot read a share
themselves, so a game there is copied to the PS5 the first time it starts, with its progress on screen
(Circle cancels); a Switch game's newest update and its DLC on the share come with it. The next start
copies only what has changed, and with the computer off the game starts from its copy. The copies are kept
with the [games unpacked from archives](#games-in-archives) and make room the same way: each needs the
game's size, and 256 MB more, free. A Switch game's `mods`, `cheats` and `reshade` folders, in a folder of its
own on the share, are copied with it too, and again when something in them changes.

```text
/data/playtendeux/
├── system/switch/
│   ├── keys/
│   │   ├── prod.keys               your Switch's keys: Eden reads no game without them
│   │   └── title.keys
│   └── firmware/                   your Switch's firmware (its .nca files): many games need it
└── roms/switch/
    ├── Game [0100000000010000].nsp # a game, alone
    └── Another Game/               # or a game in a folder of its own,
        ├── Another Game.xci        #   with its update and DLC beside it
        └── Another Game [Update].nsp
```

- `.nsp` and `.xci` play directly. An update or DLC goes with its game when it is in the game's
  folder, beside the game, or in `/data/playtendeux/roms/switch/updates` (or a `/data/playtendeux/roms/switch/dlc` you make). This holds in
  any games folder, a USB drive's too: the title ID in a dump's name (`[0100...800]` for an update)
  says whose it is, and a file without one is read to tell. Eden's log says `Update and DLC beside the
  game` for the ones it took from beside a game. A game's page shows its update's version and how
  many DLC it has (`Update v1.2.0`, `2 DLC`), as Eden will run it.
- With your keys the library reads each game's own name and icon from its file (without them, it
  names a game by its file). Its box art and description come from GameTDB, which knows a Switch
  game by its name: the app looks it up by the game's own name, else its file's. A picture beside a
  game with its name (`Game.png` or `Game.jpg`) is its box art instead.
- A title ID in brackets in the file's name, as dumps have it, keeps the game's settings and its
  place in Recently played whatever the file is called.
- A standalone ProsperoEden's files in `/data/prosperoeden` are used while `system/switch/keys` has
  no keys.

#### Switch 2 games (experimental)

Switch 2 has its own side and uses [EglantinePS5](https://github.com/heydemoura/EglantinePS5), pinned
and built as a child runtime in the app. **This path is experimental and has not been verified on a
PS5.** The Switch 2 side hands a game folder to EglantinePS5 and returns to the same Playtendeux side
when the game exits. Playtendeux passes supported per-game resolution, upscaling, output, refresh,
frame-generation, audio, HUD, vibration, controller, language and performance settings at launch.
The child runtime is wired to Playtendeux's shared Switch in-game menu, including its loading view,
Touchpad click + Options controls, supported graphics/audio/controller settings, and return to the
library. This source integration has not yet been built or verified on a PS5; menu behavior is
experimental until a console report confirms it. **Touchpad click + Options** opens or closes the
menu; choose **Quit to library** there to leave the game. **Touchpad click + L1** remains an immediate
return to Playtendeux; unsaved progress is lost. Touchpad click + R1 toggles EglantinePS5's performance HUD.

- ExeFS and RomFS game dumps are folders, not `.nsp` or `.xci` files. Put each dump in a separate
  folder under the Switch 2 games folder (by default `/data/eglantineps5/roms`):

  ```text
  roms/
  └── Pokopia/
      ├── exefs/                      main, main.npdm, rtld, sdk and every subsdk*
      └── romfs/                      the whole RomFS
  ```

- The Switch 2 library lists these folders separately from Switch games. `main.npdm` supplies the
  title ID.
- `.nup` packages are listed too. So is a Switch 2 game dumped as an `.nsp` or `.xci`, when its title ID
  (read with your keys, or in brackets in its name, `[04...]`) is a Switch 2 one. Put it in the Switch 2
  games folder: the Switch's list leaves it out, as the Switch's emulator cannot play it. `cover.png` or `.jpg` in the game folder, or a named picture beside it, can provide cover
  art.
- Supply your own `prod.keys` under `/data/eglantineps5/keys` and firmware under
  `/data/eglantineps5/firmware`. Neither Playtendeux nor EglantinePS5 includes them. Keep updates and
  DLC with the game folder as EglantinePS5 expects.
- Switch 2 games show an **Experimental** marker on their game page. Do not assume compatibility or
  performance from a successful build; add a console report with the game, firmware, logs, controls,
  and what happened when returning to the launcher.

### Games in archives

The library lists an archive's game by its own name and icon, read where it is, and keeps what it
read (`archives.bin`, on each side), so that looking for games again reads only the archives that
changed.

A DS game is read into memory as it starts. A Wii U or 3DS game is unpacked first, the first time it
starts, into `/data/playtendeux/launcher/cache/archives`, with its progress on screen (Circle cancels); the copy
is kept for the next start and unpacked again only when the archive changes. Unpacking needs the
game's size, and 256 MB more, free where the data folder is: to make room, the copies used longest
ago are deleted by themselves. **Settings > Diagnostics > Game copies** shows how much the copies
take, and holding Cross deletes them. Saves stay: they go by the game's title ID, as they do for a
game outside an archive.

No games, keys, firmware or other copyrighted console data are included. Dump them from hardware and
software you own, and don't download or share them.

## Controls

| In a Wii U game | Action |
|---|---|
| Touchpad | GamePad touch screen cursor: click to tap, hold the click to drag |
| Touchpad click + Options | Open the in-game menu |
| Touchpad click + L1 | Switch the main screen between TV and GamePad |
| Touchpad click + R1 | Show or hide the second screen in the corner |

| In a 3DS or DS game | Action |
|---|---|
| Touchpad | Bottom screen cursor: click to tap, hold the click to drag |
| Touchpad click + Options | Open the in-game menu |
| Touchpad click + L1 | Swap the screens |
| Touchpad click + R1 | Next screen layout |
| Touchpad click + Square | Save state, to the slot chosen in the in-game menu (slot 1 at first) |
| Touchpad click + Triangle, held | Load state, from that slot |

**Settings > Controls > Buttons > Each button** on the 3DS and DS sides can also give a DualSense button one of
these, held (none has a button until you give it one):

- **Touch at the cursor:** touches the touch screen where the touchpad's cursor is, as a click of
  the touchpad does. Move your finger on the touchpad and hold the button to draw.
- **Fast forward:** the game runs as fast as it can while held.
- **Fast forward, on and off:** a press runs the game as fast as it can, and the next press puts it
  back to its speed.
- **Rewind** (DS): the game runs back, up to the last 15 seconds, while held, and goes on from
  there when you let go. The 3DS has no rewind.

The in-game menu opens on the left in the launcher's look: the game's cover and badges, four quick
actions along the top, then the settings, each category showing its current value. Up and Down
move (past the list's top onto the quick actions), Right or Cross opens a category, Left and Right
change a setting, and Circle closes a category or goes back to the game. Changes are kept for your
next games. A 3DS game pauses while its menu is open.

- **Quick actions:** Wii U: Resume, Screens (swap TV and GamePad), Graphic packs, Amiibo. 3DS and DS:
  Resume, Save state, Load state, Screens (next layout), Screen gap (on or off).
- **Both:** screens, picture, volume, controls, the performance overlay, and **Quit to the library**
  (hold Cross until the ring fills; unsaved progress is lost).
- **Wii U:** **Amiibo**, and a **Graphics** page with Cemu's **Accurate barriers** (on by default;
  off can be faster, but some games flicker) and **Async shader compile** (on by default; off waits
  for each new shader: stutter, but nothing drawn wrong).
- **3DS:** **Border**, **CPU clock**, **Speed limit** (100% by default; higher or None to
  fast-forward, for the current game only), and **Save states, cheats, amiibo**.

## Remote touch screen: a phone as the second screen

Your phone, tablet or computer can be the game's touch screen: the Wii U GamePad's screen, the 3DS's
bottom screen or the DS's touch screen, in its browser, with touch. Nothing to install. (dolphin78's
idea and prototype, #38.)

1. Turn on **Settings > Controls > Remote touch screen** (on the Wii U side, **Settings > System >
   Remote touch screen**), or **Remote touch screen** in a game's
   menu (touchpad click + Options). It stays on for your next games.
2. Put the phone on the same network as the PS5 and scan the QR code shown there, or type the address
   under it (`http://<the PS5's address>:8080/`; the first free port from 8080).
3. Start a game: the page shows the second screen, even when the TV doesn't. Tap or drag on it to
   touch: player 1's GamePad on the Wii U, the bottom screen on the 3DS and the DS. The DualSense
   stays the buttons, and the sound stays on the PS5.

- **What it costs:** nothing while no browser shows it. While one does, the PS5 copies that screen up
  to 30 times a second (on the Wii U and the 3DS from the GPU), so a game can run a little slower.
- **Privacy:** any device on your network can open the page and touch, and send files to the
  folders below. The traffic is plain HTTP on your local network. Turn it off on a network you share.
- **If the phone can't reach it:** guest Wi-Fi often keeps devices apart (client isolation); use the
  main network. The page shows "Waiting for video" until a game is running. A phone that goes to
  sleep or leaves the page lets go of its touch within a second, and reconnects when you come back.

### Adding files from a phone or computer

The same page has **Add files to the PS5** (or go to `http://<the PS5's address>:8080/files`): choose
where they go, choose the files, and **Send**. No FTP client and no USB drive. Each file shows its
progress, and goes straight into the app's folder for it:

| Where to | Goes to |
|---|---|
| Wii U, 3DS, DS and Switch games | each side's games folder, as **Settings > Game files** has it (not a network share) |
| Switch keys, Switch firmware | Eden's `keys/` and `firmware/` |
| Amiibo | `/data/playtendeux/launcher/amiibo` |
| e-Reader cards (GBA) | `/data/playtendeux/launcher/ereader` |
| 3DS camera | `/data/playtendeux/cores/azahar/camera`: the picture the 3DS's cameras see |
| Launcher music | `/data/playtendeux/launcher/music` |

A file of the same name that is there already is never replaced, and a file cut short (the phone
slept, the page was left) is removed, so send it again. A new game shows in the library the next time
its side opens, or at once with **Settings > Game files > Look for games now**. Wii U games go as WUA,
WUD or WUX files, or an unpacked game in an archive; a 3DS CIA sent this way is installed from
**Install a CIA file** as usual.

## Amiibo, save states and cheats

- **Amiibo (both).** Put your own amiibo dumps (`.bin`) in `/data/playtendeux/launcher/amiibo`. When a game asks
  for one, open the in-game menu: on the Wii U, **Amiibo** (Left and Right choose, Cross scans); on
  the 3DS, **Save states, cheats, amiibo > Amiibo**, then **Take the amiibo away** when the game is
  done. 3DS games can only write to an amiibo with your console's `aes_keys.txt`. No amiibo files
  are included.
- **Skylanders, Disney Infinity and LEGO Dimensions (Wii U).** **Settings > System > USB devices** switches on
  Cemu's emulated Skylanders Portal of Power, Disney Infinity Base or LEGO Dimensions Toypad; it is
  plugged in when a game starts. Put your figure dumps in `/data/playtendeux/launcher/figures/skylanders`,
  `infinity` or `dimensions`, then in the game open the in-game menu's **USB devices**: Left and Right
  put the next figure on a slot, and **Empty** takes it off. The game saves its progress into the dump,
  as it would on the toy. A real portal plugged into the PS5 isn't supported.
- **Save states (3DS).** Five slots per game; loading is held (hold Cross until the ring fills).
  Touchpad click + Square saves to the slot chosen in the menu, and touchpad click + Triangle, held a
  moment, loads it, without opening the menu (on the DS too); a PS5 notification says how it went.
  After a load, **Undo the last load** (held) puts the game back as it was just before it, for a
  wrong slot loaded by mistake.
- **Resume where you left off (3DS and DS).** **Quit to the library** saves a state of its own first
  (a moment longer), and the game's Options menu then has **Resume where you left off**, which starts
  the game and goes on from there. **Play** starts it as before. Not for Artic Base games.
  States made by earlier Playtendeux builds load too. Keep saving in the game as well.
- **Cheats (3DS).** Put a game's cheats in `/data/playtendeux/mods/3ds/cheats/<title ID>.txt` (16 hex
  digits, shown in the in-game menu), in the Gateway format desktop Azahar uses, and turn them on and
  off from the menu.
- **Custom textures (3DS).** Turn on **Settings > Graphics > Textures > Custom textures** (3DS) and put a pack in
  `/data/playtendeux/mods/3ds/textures/<title ID>/`.
- **Mods:** [below](#mods).

## Mods

Wii U games take Cemu's mods. A Cemu mod is a **graphic pack**: a folder with a `rules.txt` that
says which game it is for, and the files it brings:

- `content/`: files that take the place of the game's own (models, textures, text, levels);
- `aoc/`: the same for the game's DLC (the DLC must be installed);
- `code/`: files that take the place of the game's program files;
- patches (`patch_*.asm`) and shaders, as Cemu's community graphic packs have.

Most mods made for Cemu on a PC work as they are. Mods for the Wii U itself (SDCafiine, Aroma
plugins) don't: look for the Cemu version of a mod.

### Wii U mods from a USB drive

1. On a computer, unzip each mod (a `.zip`, `.7z` or `.rar` from a mod site) into its own folder.
2. Copy those folders into a folder named `playtendeux/mods` on a USB drive (exFAT or FAT32), so it looks
   like one of these:

   ```
   USB drive
   └── ps5cemu
       └── mods
           ├── Second Wind                ← a mod with a rules.txt (a graphic pack)
           │   ├── rules.txt
           │   └── content/...
           └── 00050000101C9400           ← a mod without a rules.txt, in a folder named
               └── Linkle Mod                by its game's title ID
                   └── content/...
   ```

3. Plug the drive into the PS5 and start Playtendeux on the Wii U side.
4. Either:
   - press **Options** on the game and choose **Add mods from USB**: a mod without a `rules.txt`
     and outside a title ID folder is given that game; or
   - open **Settings > Game files > Updates, DLC and mods > Mods from USB**: every mod on every drive is copied, and a mod
     without a `rules.txt` needs its title ID folder.
5. Turn the mod on: **Options** on the game, then **Graphic packs**, and press **Cross** on the mod
   (its folder there is *Mods*). Mods start **off**. A mod can also be turned on from the in-game menu
   (Touchpad + Options, **Graphic packs**); one that replaces files applies from the game's next start.

The copy can take a few minutes for a large mod: the launcher says how far it is. Copying a mod
again replaces the copy made before, so updating a mod is the same as adding it.

#### Finding a game's title ID

**Options** on the game, then **Show where it is**: the title ID is the 16-digit number there (it
can be written with or without the dash, `00050000-101C9400`). Breath of the Wild's are
`00050000101C9400` (US), `00050000101C9500` (Europe) and `00050000101C9300` (Japan).

### Where mods are kept

The paths below are the one folder's. An install from before that kept its folders keeps Cemu's
`graphicPacks` and `log.txt` where they were ([One folder](SYSTEM-FOLDERS.md)).

Mods added from a drive are copied to `/data/playtendeux/mods/wiiu/mods/`. Cemu finds a pack anywhere
in `/data/playtendeux/mods/wiiu`, so mods copied there with FTP or a file manager work too, as long as
each has its `rules.txt` (only mods added from a drive get one written for them).

To remove a mod, turn it off, or delete its folder from `/data/playtendeux/mods/wiiu/mods/` with FTP
or a file manager.

### Writing a rules.txt

A mod shared without a `rules.txt` gets this one when it is added from a drive. Write the same by
hand to add such a mod with FTP:

```ini
[Definition]
titleIds = 00050000101C9400
name = Linkle Mod
path = "The Legend of Zelda: Breath of the Wild/Mods/Linkle Mod"
description = Replaces Link with Linkle.
version = 6
```

`titleIds` can list several (`00050000101C9300,00050000101C9400,00050000101C9500` for every region).
`path` is where it shows in the Graphic packs list. Cemu's own documentation of graphic packs
describes the rest (presets, patches, shaders).

### When a mod does not work

- **It is not on the game's Graphic packs page:** its `rules.txt` names another title ID (another
  region of the game), or is missing. `/data/playtendeux/cores/cemu/log.txt` names the packs Cemu could not read.
- **The game does not change:** the folders inside the mod must be spelt `content`, `aoc` and `code`
  in lower case (mods added from a drive are fixed for you), and directly in the mod's folder.
- **The game crashes:** the mod may be for another version of the game (update it in **Updates and
  DLC**, or use the mod's version for yours), need the DLC, or clash with another mod or with a
  community pack that changes the same files: turn the others off and try again.
- **Breath of the Wild closes in a Champions' Ballad shrine:** Cemu's own wiki has the same crash on a PC, in
  the shrine at Death Mountain: turn off every graphic pack but FPS++, finish the shrine, then turn them on
  again.
- **Large mods** (whole overhauls of several GB) need the room on the PS5's storage: the copy says so
  when it runs out.

### 3DS mods

3DS games take LayeredFS mods, as Azahar on a PC does: put a mod's `romfs/` and `exefs/` folders in
`/data/playtendeux/mods/3ds/mods/<title ID>/`. Texture packs go in
`/data/playtendeux/mods/3ds/textures/<title ID>/`, with **Settings > Graphics > Textures > Custom textures** on.
With the data on the app's drive, these folders are in the `azahar` folder beside its
`Playtendeux-data` folder instead.

- **Names as Azahar writes them.** The PS5 tells capitals from small letters: `load`, `mods`,
  `romfs` and `exefs` in small letters, the title ID in 16 digits with capital letters (it starts
  `00040000`). A folder named otherwise is not read, and the game starts without the mod.
- **A mod for your game's region and version.** A mod's `exefs/` (`code.ips`, `code.bps`,
  `code.bin`, `exheader.bin`) patches the game's code, which differs between regions and versions:
  one made for another stops the game as it starts, and the app comes back to the library saying the
  game stopped. Use the mod's build for your copy (and its update, installed from a CIA, when the mod
  needs it). Without its `exefs/` folder, a mod's `romfs/` changes still apply.

## Online

- **Box art:** the first time a game shows up, the app downloads its cover from GameTDB
  (`art.gametdb.com`) by the ID on the game's box (a Switch game's is found by its name), in the
  background, into `/data/playtendeux/launcher/covers/boxart`. A failed download is tried again a few seconds
  later; a cover GameTDB doesn't have is asked for again after two weeks. **Settings > Online > Box art**
  turns the downloads off, and has *Download missing box art* and *Download all box art again*.
- **Updates:** when the app starts fresh, it asks GitHub for the latest release. When a newer
  Playtendeux is out, it asks whether to install it: **Update now** downloads the release, checks it
  against the release's SHA-256, puts its files in place of the old ones and starts the app again.
  Your games, saves and settings in `/data/playtendeux` stay as they are. Circle stops a download, and
  one that stalls for 30 seconds stops by itself. If the PS5 doesn't start the app again, the app says
  so: close it and start it from the home screen. **Settings > Online > Playtendeux updates** checks
  again. **Skip this version** stops the start from asking about that release (Settings > Online
  still finds it).
- **Graphic packs (Wii U):** the Cemu community graphic packs come from GitHub
  (`cemu-project/cemu_graphic_packs`), not with the app: the first time the Wii U side starts without
  any, they are downloaded in the background into `graphicPacks/downloadedGraphicPacks` (packs you
  copied there yourself count, and are not replaced). If that never finished, a game's Graphic packs page
  says so, and Cross downloads them. **Settings > Online > Community graphic packs** fetches a newer release.
- **Going back:** an update keeps the version it replaces in `/data/playtendeux/launcher/previous-version`, until
  the next update. **Settings > Online > Go back to** (held) puts it back and starts it, and the newer
  release is not offered at start again.

Without an internet connection, the libraries just show the game icons.

## Where files are stored

Everything is in **one folder**, `/data/playtendeux` (or on the app's drive:
[below](#everything-on-the-apps-drive)), by kind and then by console. Your game files can be anywhere else
too: Playtendeux finds them and plays them where they are.

```text
/data/playtendeux/
├── roms/                           your games, a folder for each console
│   ├── wiiu/                       default Wii U game folder
│   │   └── updates/, dlc/          unpacked updates and DLC, for Updates and DLC to install
│   ├── 3ds/                        default 3DS game folder
│   │   └── updates/, dlc/          CIA files to install (Install a CIA file)
│   ├── ds/                         default DS game folder
│   │   └── slot2/                  GBA games for Slot-2, <the DS game's file>.gba (and .sav)
│   ├── n64/, snes/, gba/...        every other console's (each side's Settings > Game files says)
│   └── switch/                     default Switch game folder
│       └── updates/, dlc/          updates and DLC, read where they are
├── saves/                          every console's saves
│   ├── wiiu/                       the games' saves and the Wii U accounts (Cemu's usr/save)
│   ├── 3ds/                        save data and extra data, as on a 3DS's SD card (Nintendo 3DS/...); states/
│   ├── ds/                         <game file>.sav; slot2/ (Slot-2 saves), states/
│   ├── switch/                     Eden's save folder: the games' saves in user/save
│   └── n64/, snes/, gba/...        each classic's saves, and its states/
├── mods/                           mods, graphic packs, texture packs and cheats
│   ├── wiiu/                       Cemu's graphic packs: the community's, mods/ (from USB), your own; reshade/
│   ├── 3ds/                        mods/<title ID>, textures/<title ID>, cheats/<title ID>.txt
│   ├── ds/cheats/                  <game file>.mch
│   ├── switch/                     mods/<title ID>/..., cheats/
│   └── nes/cheats/, snes/cheats/...
├── system/                         BIOS, keys and firmware
│   ├── wiiu/                       keys.txt (disc keys for encrypted dumps), otp.bin, seeprom.bin
│   ├── 3ds/                        aes_keys.txt, if you add it
│   ├── ds/                         bios7.bin, bios9.bin and firmware.bin, if you add them
│   ├── switch/                     keys/ (prod.keys, title.keys), firmware/
│   └── fds/, satellaview/, gba/... a classic's BIOS (disksys.rom, BS-X.bin...), and Mesen's HdPacks/
├── cores/                          each emulator's own files: nothing here is yours to add
│   ├── cemu/                       settings.xml, controllerProfiles/, mlc01/ (installed games, updates and DLC,
│   │                               the system), cache/ (shaders), log.txt
│   ├── azahar/                     sdmc/ (installed CIAs), nand/ (the 3DS's system), camera/, shaders/, log/
│   ├── melonds/                    microphone/ (recordings), archives.bin
│   └── eden/                       user/ (its NAND, the user profiles, post_presets/, lossless/), config/,
│                                   save-transfer-recovery/
└── launcher/                       the launcher's
    ├── ps5cemu.json                launcher settings
    ├── library.json                the library's games and their play time
    ├── cache/                      RADV's shader cache (radv/), and archives/: the Wii U and 3DS
    │                               games unpacked from archives
    ├── amiibo/                     your amiibo dumps (.bin)
    ├── ereader/                    your e-Reader card dumps (.raw, .bin), for the GBA's e-Reader
    ├── figures/                    Skylanders, Disney Infinity and LEGO Dimensions dumps (Wii U)
    ├── covers/                     game icons and box art (boxart/); switch/: the Switch's icons and names
    ├── music/                      your own launcher music (.mp3, .wav)
    ├── themes/                     your own launcher themes (.json)
    ├── es-de/                      ES-DE's settings, game lists and media
    └── logs/                       app logs: boot.log, and boot.prev.log to boot.4.log for the
                                    four sessions before, each with its Cemu log (cemu.prev.txt...);
                                    eden/: the Switch's program's
```

`folders.txt` at the top says where each part is that is not in its place above (kept where it was), and
what a move renamed. **Settings > Game files > One folder** shows where every system's saves are.

The Switch 2's program and the GameCube's and the Wii's (Porpoise X) keep their own folders,
`/data/eglantineps5` and `/data/porpoise`, as do the experimental N64 and NES programs (`/data/mupen64plus`,
`/data/fceumm`).

**An install from before** keeps its folders where they were (`/data/cemu`, `/data/azahar`, `/data/melonds`,
`/data/eden`, `/data/PS5SNES` and the classics' others, or all of them in `/data/playtendeux`, as before 5.0)
and keeps working there. A start asks once, **Everything in one folder**: **Move them** (Playtendeux restarts
and renames them into the one folder as it starts: a moment, nothing copied, nothing deleted), **Keep as they
are** (for good: only what is not there yet goes in the one folder) or **Not now** (asked again in a week).
Never moved: a games folder you chose, games anywhere else, and folders other apps use too (`/data/PS5N64`,
`PS5NES`, `PS5GBC` and `PS5GBA` unless you ask, `porpoise`, `eglantineps5`, `prosperoeden`, `mupen64plus`,
`fceumm`). **Settings > Game files > One folder** moves them later, says what could not move and why, and
**Put the folders back** undoes a move, which **Go back** to a version from before needs first.
`boot.log`'s `[folders]` lines say what each start did. [One folder](SYSTEM-FOLDERS.md) has the details.

**FTP and file managers:** every file and folder the app makes is open to every user (folders 0777,
files 0666), so an FTP client or a file manager can change or delete it, installed CIAs included.
Files an older version made are opened the same way as the app starts. Some may belong to another
user, usually from a session the HEN or elfldr's helper made root. Those are listed under `[files]`
in `boot.log`, and the next start asks elfldr's helper for root to open them. Without elfldr,
setting `/data/playtendeux` to 777 from a file manager opens them.

### Everything on the app's drive

With the app installed on a USB drive or the extended storage (ShadowMountPlus mounting it from
there), a `Playtendeux-data` folder at the top of that drive is the one folder, in place of
`/data/playtendeux`, laid out the same way. A first start on a drive makes that folder itself when there is
no `/data/playtendeux` yet.

A system's files already on the console's own storage stay there and are used there: the Switch's keys and
saves in `/data/eden`, the classics' saves in `/data`. A move only renames, and a rename can't take a folder
to another drive; **Settings > Game files > One folder** says which stay and why. `boot.log`'s `[paths]`
line names each system's folder, and the Setup check's **Storage** the one folder in use.

To move an install from before that keeps its data in `/data/playtendeux` to the drive: with the app closed,
copy everything in `/data/playtendeux` into a new `Playtendeux-data` folder at the top of the app's drive
(FTP or a file manager), start the app, check your games and saves are there, then delete what you copied
from `/data/playtendeux`. Game folders inside `/data/playtendeux` follow the data to the drive. An app
installed in `/data`, or mounted from an image, keeps `/data`.

**An older copy of the app left in `/data/homebrew`** beside one on a drive is not started again
after a game or an update, nor updated in place of the one you run: the app tells the copies apart
by their `eboot.bin`.
The drive's `playtendeux/mods` folder is still where Wii U mods are added from.

**Backups:** **Settings > Accounts and saves > Back up to USB** copies every side's saves, save
states, the Wii U's accounts and the Switch's user profiles (never the games) to
`Playtendeux-saves/<date and time>` on the first USB drive plugged in, with the settings:
`ps5cemu.json` (every side's and each game's own), Cemu's `settings.xml`, the controller profiles and
your themes. **Restore from USB** puts a backup back, moving what is there now to
`launcher/saves-before` first (the owning system's own `saves-before`, for one kept on another drive); when the backup has settings, Playtendeux then starts again to use
them. A game's own backup (its **Saves** page) holds its saves alone.

**Wii U saves from Cemu on PC:** with the game closed, copy
`mlc01/usr/save/00050000/<title ID>/user/<account>` from your PC to
`/data/playtendeux/saves/wiiu/00050000/<title ID>/user/80000001` (an install that kept its folders: Settings >
Game files > One folder says where the Wii U's saves are).

**3DS saves from Azahar or Citra on PC:** copy
`sdmc/Nintendo 3DS/<ID0>/<ID1>/title/00040000/<title ID>/data` to the same path under
`/data/playtendeux/saves/3ds/Nintendo 3DS/`. ID0 and ID1 are all zeros in Azahar, on PC and PS5.

## Reporting problems

For a game, look at its mark in the Library first (Playable, Issues or Not playable: how it runs on other
consoles), then [open an issue with the bug report form](https://github.com/premohq/Playtendeux/issues/new/choose).
It asks for your firmware, HEN, app version and logs, which almost every problem needs.

**Settings > Diagnostics** has what a report needs:

- **Setup check:** storage, game speed, and each system's games, keys and box art, with what to do for
  each.
- **Copy logs to USB:** puts the logs and settings in a dated `Playtendeux-logs-...` folder on a USB
  drive. The boot log in it says the app's version, the firmware and what the HEN gave the app. The app keeps the last five sessions' logs, so copy them soon after a problem and attach
  them to your report.
- **Clear shader caches** (hold Cross): for a game that crashes on a bad or shared cache.
  Games build them again as they run.

When a session ends in a crash, the next start says so once, with the crash report's first line,
so its log can be copied before it is pushed out by the next few starts.

A Wii U, 3DS, DS or classic game that crashed twice in a row is offered **Start without mods, cheats or changed
settings** the next time you play it: once with no graphic packs, mods, texture packs or cheats, and that
console's settings as they are at first. Your sound, languages, controls and screen layout stay, and nothing you
set is changed. If it plays that way, one of them is the cause.

The boot log also gets a `[memory]` line at a game's first frame (what is left for it) and, on the
Wii U, once a minute, a `[perf]` (Wii U) or `[perf3ds]` (3DS) line
every 10 seconds with the frame rate, and `[crash]` lines if an emulator crashes.

## Known issues

- The next game after a Wii U game restarts the app first, as Cemu cannot yet start a second game in
  one run, and a Wii U game keeps running behind the in-game menu.
- Batman: Arkham Origins needs its 60 FPS graphic pack turned off; with it on, it glitches and
  crashes once gameplay loads ([#15](https://github.com/premohq/Playtendeux/issues/15)).
- The 3DS's microphone, local wireless and online play aren't supported, and its cameras see a
  picture, not the room ([3DS camera](#nintendo-3ds-azahar)).
- 3DS texture filters are expensive at high internal resolutions; if a game stutters, try Texture
  filter: None first.
- The first start with a large Wii U shader cache takes a few minutes while Cemu builds the
  pipelines. The Wii U and the 3DS show the same loading screen as the Switch meanwhile (the game's
  cover and name), counting the shaders and pipelines as they are made ready.
- etaHEN is the most tested HEN; OnionHEN and others have had fewer reports so far.
