# Playtendeux 6.0: what's new

Everything since 5.1.0 (28 October 2026).

## A new name and a new look

- **Playtendeux:** the app's new name, now that it plays far more than the Wii U, 3DS, DS and Switch. Its
  mark is every console's controller in a ring, on the PS5's home screen and at the launcher's top left.
- **Every console its own look:** its colour, its controller, its motif and its backdrop. The consoles'
  marks are RetroArch's XMB Monochrome icons.
- **Liquid glass** on every screen: panels blur and bend what is behind them, and the focus glides from one
  item to the next instead of snapping.
- **Switching consoles is one move:** a console's games slide out and the next one's slide in, its colours
  and picture gliding with them, in the Library and in Settings.
- **A game starts in one picture:** its cover leaves the shelf for the loading screen, and the emulator
  goes on from there, with no flicker or black flash in between. Circle stops it while its console opens.
  The Switch, Switch 2, GameCube and Wii, programs of their own, go through a short fade to black.
- **Calmer sound:** a new, quieter launcher piece ("Drift") and soft, dry menu sounds at about half their
  old level. The end of a list no longer buzzes.
- Soft haptic ticks as you move through the launcher.
- **Christmas mode:** snow, lights and a hat on the logo, from 1 December to 6 January or when you say
  (Settings > Launcher).
- **What's new** shows once after an update.

## Ways to browse

- **Classic:** one console at a time, from a carousel of five controller tiles that L1 and R1 turn. The
  game in focus sits beside Recently played.
- **Orbit:** a dial of consoles L1 and R1 turn, with Playtendeux's logo in its middle: what you played last on
  every console.
  The game you are on fills the background: a picture of your last save state, else a screenshot
  (libretro's thumbnails, or the eShop's for Switch and Switch 2 games).
- **Console:** each console drawn after its own menu: the Wii U's icons, dock and speech bubble, the 3DS's icons,
  the Switch's row of tiles, the Wii's channels, and a shelf of cartridges or discs for the consoles that never had a menu.
- **The Timeline** (touchpad click): every console's games on one shelf, oldest to newest, each as its
  cartridge, card, disc or case.
- **EmulationStation (ES-DE)** as another launcher. It downloads when you pick it, and its games play in
  Playtendeux. Hold L1 as the app starts to get Playtendeux's own launcher back.
- The first start asks which one you want; **Settings > Launcher > Layout** changes it.

## 21 systems

New sides, each with its own settings, saves and in-game menu:

- **Switch 2** (experimental), on EglantinePS5 with Lichii's core, using your own keys and firmware, from
  JMU Technologies (#109). NUP
  games are found too, and the side has its own folders for games, updates, DLC, keys and firmware.
- **GameCube and Wii** on Porpoise X (Dolphin), with Playtendeux's in-game menu.
- **Nintendo 64, NES, Famicom Disk System, VS. System, Super Nintendo, Satellaview, Game Boy, Game Boy
  Color, Game Boy Advance, Super Game Boy, Virtual Boy, Pokémon mini and Game & Watch** on libretro cores
  inside the app.
- **iQue Player**, on the N64's core.
- Games inside `.zip`, `.7z` and `.rar` archives play on the libretro sides.

## Library

- **Collections:** group your games your way from a game's Options > Collections. Each collection is a
  pill on the Library's filter row (Square > Collections in Orbit). From JMU Technologies (#115).
- **Box art, whole and in 3D:** covers are never cut to a slot's shape. 3D box art shows each game's own
  box as it was scanned (the LaunchBox Games Database's), its flat cover where there is none.
- Covers for the libretro sides from libretro's thumbnails, found even when the file's name differs from
  the database's.
- A Switch 2 game's cover is its NUP's own icon when it has one, or a picture you put beside the game
  with the same name (`.png` or `.jpg`).
- Old "no cover" marks are looked for again.

## In-game menu

- **One menu for every emulator, in three designs:** Classic's full-height glass sheet, Orbit's dial, or
  Console's, after the console's own menu. It matches your layout, or keeps the one you choose
  (Settings > Launcher > In-game menu), in your theme's colours.
- **Buttons, without leaving the game:** give each of the console's buttons its DualSense button, with a
  live controller test and a drawing of the DualSense beside the list (Zacksly's PS5 Button Icons).
- **Reset** for the DS and the libretro sides.
- **Save states** show the game as each slot was saved, on the DS and the libretro sides.
- **CRT and Curved CRT** screen filters for the libretro consoles (Picture and sound), and **LCD**, a
  handheld screen's fine grid, for them and the DS.
- The libretro sides show the game's box art, and a picture size and shape.

## GameCube and Wii (Phononenom's beta, #114)

- Porpoise's in-game menu as Playtendeux's sheet.
- Controls by player, with button layouts; any player in any port; each GBA's own page.
- Memory cards and saves per game; a game's setups, cheats and patches; Auto Boost.
- A Wii game's banner and title screen in the launcher.
- Porpoise's everyday settings on the sides' own Settings pages, and per game.

## Settings and setup

- **Settings** has its pages across the screen, with a page's rows in a column crossing them.
  **Settings > Launcher > Classic Settings** has the page rail back.
- **Controls for the classics:** their buttons, stick and turbo button in Settings, and for one game.
- **Settings > Emulator**, on every console but the GameCube and Wii, has every setting of its emulator that
  no other page has: Cemu's, Azahar's, melonDS's, Eden's, Lichii's and each libretro core's. A game can have
  its own.
- **System folders:** each system's folder as a switch, all together in the data folder by default.
- **The Setup check** puts first what needs you, and groups the rest.
- **A safe start:** a game that crashed twice in a row can start once without mods, cheats or changed settings
  (Wii U, 3DS, DS and the libretro sides).
- **RetroAchievements** on the libretro sides.
- **NES HD packs** (Mesen's texture packs) in `/data/PS5NES/system/HdPacks`, as a folder or a zip.

## Reports, if you say yes

- Asked once: when a game ends, Playtendeux sends a short report (the game, how it ran, its settings, the
  emulator's own log lines, the PS5's firmware and model, nothing about you). Never while you play.
- They make the marks on your games: Playable, Issues or Not playable, made again every hour. Each console has
  one say, and a bad mark takes three. The website no longer has a list. **Settings > Online** turns reports off.

## Wii U

- **Real Wii Remotes:** an original Wii Remote or Wii Remote Plus through a Mayflash DolphinBar (mode 4),
  with its pointer, motion and Nunchuk. Choose **Real Wii Remote** as a player's controller (Project
  Porpoise's USB layer, by CroCop86).
- Installs no longer sit for hours at 0 %, and a copy cut short is never listed as a game (#96).
- The touchpad's shortcuts work with a Pro Controller, in games that read only the GamePad (#93).
- Frame generation leaves the second screen, the menus and the notifications as they are (#94).
- **Output resolution** (Settings > Graphics): send the TV 4K, 1440p or 1080p, for every game or one (#133).
- 120 Hz output is kept while the display settles into it, on the Wii U and the 3DS (#103).
- A game's Graphic packs page says when the community packs were never downloaded, and downloads them.
- Cemu itself is the newest, of 27 December 2026.
- Less for the PS5 to do in every game: a faster recompiler, render targets kept compressed, far fewer waits between
  drawing steps, and textures and stored shaders prepared on several cores.
- Each game builds its shaders again the first time it starts after this update.

## Switch

- Games no longer end after 6 to 10 minutes (#97).
- A game's update and DLC apply from any folder of the games folder (#106).
- Leaving a game no longer cuts off its shader cache's write (#105).
- A save taken from standalone ProsperoEden on the same PS5 (#104).
- A game that needs newer keys says so, not "Loader status 28" (#108).
- A game on a network share plays: it is copied to the PS5 the first time it starts, with its update, DLC,
  mods and cheats (#101).
- Mods in a game's own folder apply in every games folder, the ones Playtendeux found by itself too.
- eShop pictures load even when the console's DNS cannot find the eShop's server.

## Switch 2

- Playtendeux's loading screen, performance overlay and in-game menu, as on the Switch side.
- A game's own performance switches, overlay and stick deadzone reach Lichii (#112).
- The Switch 2 side starts from the GPU settings EglantinePS5 tests its games with (fast GPU on,
  reactive flushing off).
- **The Legend of Zelda: Ocarina of Time** goes further on a PS5: its scenes' compute shaders now
  translate, the draws that froze the GPU are skipped (some trees show without their leaves), and the stop
  with error 2010-0212 after loading is fixed.
- How a game ended is recorded, so a normal quit no longer reads as a crash and play time counts.

## DS and 3DS

- **The DS's 3D games drawn sharper:** Internal resolution, 1x to 4x, for the side or a game, or while you play
  (Settings > Graphics, #100).
- A cause of The Legend of Zelda: A Link Between Worlds closing after a while is fixed (#119).
- The right stick can be the stylus, for games that aim by touch (Settings > Screens).
- The DS's RetroAchievements find the game's set again (#107).
- **DSi games** from a cartridge play, with the BIOS, firmware and NAND from your own DSi.

## Under the hood

- After the console has been in rest mode, the next game starts from a fresh Playtendeux: some players could start
  no game until they closed the app.
- The app's image is back under 400 MiB; a larger image restarted the console as the app started, and the
  build now refuses one.
- Danish, and every new string in every language.
- Games show their names in the menus' language on every system, where a game has one: ゼルダの伝説 in
  Japanese, Pokémon Rouge in French. The classics, the GameCube, the Wii and the Switch had only their
  file's or their English name before.
- The repository is now premohq/PlayTendoh.
