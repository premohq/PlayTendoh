# Roadmap

What is left for Playtendeux to do, and nothing that is done: first what stands between **6.0** and its
release, then the console checks and stability work still open from the October rebuild, a release that
gives each emulator a folder of its own, and the longer list of ideas to pick from. Written 23 October
2026; on 9 November 2026 brought up to 6.0, and what was done taken out; on 24 November 2026 the
problems players still report added, and on 25 November all of them, with what 6.0 waits on
([Players' reports still open](#players-reports-still-open)); on 9 December the GitHub issues opened
since ([On GitHub](#on-github)); on 29 December the planned features checked against the code, and those that
fitted 6.0 written.

## 6.0: Playtendeux

The app's first release under its new name (Playtendeux), on `nightly`, where all pre-release work goes;
`Playtendeux`, the main branch, takes it once a build of it has been played on a console. Its code is written; nothing of it
has run on a PS5 yet.

### Before it ships, in order

1. **Switch 2 on Lichii's newest** (the owner, 9 November: "better than what is already out there; the
   PC build of Lichii runs stuff very well"). EglantinePS5's core is Lichii from 1 November with the
   port's 59 PS5 fixes over it; Lichii's `nx2` is 1,137 commits past that. Pulling Lichii's newer work
   into that base was measured (53 of its 360 changes fit) and set aside for a port onto Lichii's newest
   commit. Where it stands: the Vulkan port's 69 text anchors all match Lichii `d2eaae4`
   (`tools/prepare-vulkan-port.py`; where Lichii now does the same itself, Lichii's is kept: its compute
   read barrier, its draw submission policy with the PS5's 512-draw cap, its scratch-buffer release,
   its 16 MiB VMA blocks, its renamed pipeline cache writes). Left: the configure-time files
   (`headless/*.cmake`), the 54 of the 59 core fixes that conflict (the PS5 memory work first), a
   compile, the port's own checks, then the pin in `tools/deps.json` and `patches/eglantine` remade.
   The port's own core stays pinned until then: EglantinePS5 `972abeb` (10 November, Ocarina of Time into gameplay).
2. **Players' reports** ([For 6.0](#for-60)): the fixes already written, on GitHub and checked on a
   console; then the rest of that list fixed or settled by a log: the Switch's rest mode, its games on
   USB, Mario Kart 8 Deluxe, firmware 23 and the lost `keys` folder first.
3. **Translations: done** on 29 December, all 3,195 strings in all 27 languages, the earlier ones read again.
   A string added from here on shows in English until it is translated (`tools/lang.py check` lists them).
4. **One full build**, every step of `.github/workflows/tests.yml`, and the PC preview.
5. **On a console:** the launchers and the first start's question, the Buttons on each side, the
   GameCube and Wii pages, the reports' question, a Switch 2 game (a NUP one too), and the list under
   *To check on a console* below.
6. **Then** `Playtendeux` takes `nightly`, and the release is tagged there (`v6.0.0`: a build from the tag is a release, not a nightly).

### After it, as the owner set out

- **Builds for PC, Mac, Linux and Android** with this release, once a 6.0 build has been confirmed good
  on a console (the owner, 9 November): see *Later: Playtendeux beyond the PS5*.
- **The systems and features still missing** (the owner, 9 November: "add support for any console or
  feature named we don't support"): DSiWare ([D2](#d2)), and a look at the Color TV-Game (dedicated consoles with no game files: only if an
  emulator plays them). **Arcade is less of a concern** (the owner, same day): PlayChoice-10, Nintendo
  Super System, Aleck64, Triforce and Nintendo's own boards stay on this roadmap, after the rest.
- **Lichii's AMD work:** the PS5's GPU is AMD's; what Lichii has merged comes with its newest core.
  Its unmerged AMD branches (`capy/amd-prep-*`) to look at once the port builds.
- **The PS5 fixes the port leaves out at first**, each brought back measured on a console: the core
  fixes Lichii does not have in its own form, and the port's timers and probes that Lichii's code no
  longer has a place for (the draw phases, the shader costs, the configure phases).

## Now: finishing the rebuild

What is left of the October 2026 rebuild:

### To check on a console

None of the October rebuild has run on a PS5 yet: the PC preview draws the launcher, and the rest was
checked by reading and compiling. Before a release:

1. **3DS and DS back to the library:** quit a game, play another of the same side, quit again; then a
   Wii U game after a 3DS one (that one starts the app over, `--rom`), and Resume where you left off
   after it. The boot log says `back to the library in this process` each time.
2. **Screen gap:** the quick action on the 3DS and DS, in every layout and turned like a book; the
   touch screen still under the cursor.
3. **Graphic packs:** downloaded on the first Wii U start without them (`[packs]` in the boot log),
   and the packs a game has on still on after.
4. **An update from 5.0.1:** it installs, and `assets/graphicPacks` and the TGA borders are gone from
   the app's folder afterwards (moved into `previous-version`).
5. **Network shares:** a side on a share opens at once with "As found last time"; Look for games
   now finds a game added since.
6. **3DS borders** (now PNG) show in a game.
7. **Update timing (#78):** Check for updates answers in about a second; an update takes a minute or
   two, not 20 to 30, with no "0 of 0 MB" step; the boot log's `files unpacked in` and `moved into
   place in` give the install's own times (32.5 s and 17.7 s one at a time). Go back in Settings >
   Online still puts the release before back. Box art, the graphic packs, RetroAchievements and the
   Switch rooms still download.
8. **Play time:** a game played a few minutes shows them in the library and on its page, on each
   side; for the Switch, after the app comes back from Eden (`played for` in the boot log). Then
   **Settings > Play time** adds them up.
9. **Hide a game and Surprise me:** hide a game from its Options menu, start the app again: still
   hidden, found by Search and (with Settings > Launcher > Library filters on) the Hidden filter; Back
   in the Library. Surprise me from Sort, on a side with a filter in use.
10. **The DS's stylus stick:** Settings > Screens > Touch > The right stick as the stylus, then Metroid Prime
   Hunters: the aim follows the stick, and lets go with it. Off, the right stick's buttons work again.
   On the 3DS (Settings > Screens, asked for in #90), the same in a game that aims by touch, with the
   cursor drawn, in each layout, and the C-stick back once it is off.
11. **Light bars:** a Wii U game with two to four players, each DualSense in its own colour, and
   again after one is turned off and on. For L8, the boot log's `[pad] P1: device data` lines, with
   the battery's level as the PS5's menu shows it, to find which byte it is.
12. **The bar:** Library and Settings beside P1 and the clock, on every side and with four players.
13. **Switch updates and DLC** (`patches/eden/0018`): a game with its update and a DLC in a folder of
   its own on a USB drive chosen as the games folder; one loose in `roms/` with them beside it; one
   whose update has no title ID in its name. Each shows the update's version on its title screen and
   has its DLC, and Eden's log says `Update and DLC beside the game` for the loose ones.
14. **Everything on a USB drive** (`patches/eden/0019`): a first start of the app installed on a drive,
    with no `/data/playtendeux` and no Switch files on the console: `boot.log`'s `[paths]` line names
    `<drive>/eden`, a Switch game starts with keys, firmware and its update there, its save is kept
    there, and it is still there after the app starts again. Then an install from before on a drive
    whose Switch files are in `/data/eden`: they stay in use.
15. **An older copy left in `/data/homebrew`** with the app mounted from a USB drive (an image too):
    leaving a Wii U game, and an update, start and update the copy on the drive.
16. **Changing consoles and starting games, watched on a TV:** L1 and R1 in the Library and in Settings, fast
    and slow, show no jump or flash. A Wii U, a 3DS, a DS and an NES game each start from their cover to
    their first frame with no black in between (`patches/cemu` 0057 is the Wii U's part); a Switch game goes
    to black and comes out of it once. The same from Orbit's home, the Timeline and a home screen tile. At
    120 Hz the TV itself may still go dark for a moment as it changes mode.
17. **A Wii U game quit** comes back to the library in the same process (`beba65ac`). Then another Wii U game,
    and a 3DS one: each starts, the app starting over first, since Cemu cannot start twice in one process.
18. **Settings > Emulator:** one setting that shows on each of the Wii U, 3DS, DS, Switch and Switch 2 (the Wii U's
    downscaling, the 3DS's Custom layout, the DS's message, the overlay's corner on the Switch and the Switch 2),
    for the console and then for one game alone, another game of that console staying as the console has it. The
    Switch's and Switch 2's need their programs built with `patches/eden` 0033 and 0034 and `patches/eglantine`
    0095 to 0097, a Wii U game's Cemu profile `patches/cemu` 0058.
19. **Written in December, in the same build:** a DSi game with the player's own DSi files ([D2](#d2)); the Wii
    U's **Output resolution** (#133, below); the safe start ([S3](#s3)): a game that crashes twice offers it, the
    game's packs are off in it and on again after; a save state slot's picture ([G2](#g2)), and the **LCD**
    filter ([D4](#d4)), on the DS and a Game Boy game.

### Stability

- **The Wii U side still starts the app over** before the next game: quitting one comes back to the library
  in place now (`beba65ac`, item 17 above, not run on a console yet), but Cemu cannot start a second game in
  one process. Until it can, that restart stays, with its known ways of failing (#60, #68).
- **Upstream Switch fixes** (open PRs on Swordpdf/ProsperoEden, none tested on a PS5 by its author):
  taken as `patches/eden/0012` to `0014` (`21b8d87`): #287 (several updates of one game: the newest's
  version and control data), #289 (a full audio ring drops its oldest sound instead of stopping the
  game) and #298 (ExecuteProgram, for Metal Gear Solid: Master Collection's launcher). Check each on a
  console. Not taken yet: #285 (NSZ and XCZ games), #290 (a forwarded game moved into a game folder);
  take each once it is merged or tested on a console.
- **Switch games on 8.60** ([#72](https://github.com/premohq/Playtendeux/issues/72)): one report that
  they did not start on an earlier version; no log yet.

### Players' reports still open

Every bug players report on the Discord server and GitHub that no commit on GitHub fixes yet: a sweep of
the server (20 October to 24 November 2026, 146 people) and the open issues, checked against `Playtendeux`
at `f896fc1` on 24 November and brought up to date on 25 November. About sixty reports, fifty-three bugs;
below them, the features players asked for.
Players are counted, never named ([CRASH-TRIAGE.md](CRASH-TRIAGE.md)). Versions are the build each report
was made on: 5.1.0 is the public release, the 6.0 test build is 13 November's, the Switch 2 alpha the
testers' of 23 November. For logs, ask for **Settings > Diagnostics > Copy logs to USB**. Pick one up and
say so in its issue, or open one.

**Fix written** marks a fix that is written and not on GitHub yet, waiting on the owner's console test:
leave those be.

#### For 6.0

What 6.0 waits on: data lost, the app hung, several players, the 6.0 test build's own, or a log in hand.

1. **Wii U keys emptied after updating to 5.1.0** (3 players; data loss). `keys.txt` is 0 bytes after
   every start, a copy put back is emptied again, and the encrypted Wii U games leave the library.
   **Fix written:** the start's `fopen(..., "wx")` (`port/main_ps5.cpp`, from `3cb8349`) emptied it, the
   console's libc reading `"wx"` as `"w"`; the file is made with `O_CREAT | O_EXCL` now, and Cemu's key
   cache leaves a `keys.txt` it cannot read as it is (`patches/cemu` 0052). Still open: one player's
   Switch `keys` folder was gone after the update. 5.1.0 kept an existing `/data/playtendeux/eden` in use
   and deletes nothing, so the code shows no cause. Wanted: the boot log's `[paths]` and `[reorganize]`
   lines, which of `/data/playtendeux/eden/keys`, `/data/eden/keys` and `/data/ProsperoEden/keys` were there,
   and where the app is installed.
2. **Wii U games found but not listed** (6 players). Unpacked games (`code`, `content`, `meta`) are seen
   and never listed, where a `.wua` in the same folder is (5 players, 5.0.1 to 5.1.0); on the 6.0 test
   build, `.wux` games on the extended storage are counted and the library stays empty (1).
   **Fix written:** `Code`, `Content` and `Meta` in capitals, which Cemu's scan took and its mount then
   did not find (`patches/cemu` 0053). The `.wux` games need their disc keys, which item 1 emptied:
   check them again with that fix.
3. **Switch games that start in standalone ProsperoEden but not here** (5 players):
   - After rest mode no game starts, on any side (a player, and the owner has seen it; 6.0 test build).
     **Fix written** (`port/ps5/rest_mode.h`): a rest is seen, and the next game starts the app over first, as
     one after a Wii U game does. What a rest takes away is not known, so check on a console: rest, wake, start a
     game on two sides. If one still does not start: the boot log from its `[rest]` line on.
   - Games on a USB drive or a folder of the player's own start to a black screen on a 13.42 fat, where
     the same file plays from the internal storage (5.1.0, and again on the 6.0 test build). Eden's
     program asks for its own access (etaHEN's app jailbreak first) and proves it on `/data` and the
     system fonts alone, where the launcher asks the elevation helper again for a drive the HEN left out
     (#16); a game Eden could not see would say it could not find the file, not go black. **Fix written:**
     Eden's and the Switch 2's programs try the drives once their access is there and ask the launcher's
     helper for one refused, and a game still refused comes back as a file that cannot be read
     (`patches/eden` 0031, `patches/eglantine` 0094). Check on a 13.x console with a game on USB; if it
     still goes black: Eden's boot trace (`could not be read; Playtendoh's helper`, `forwarded game:`) and
     its `user/log/eden_log.txt`.
   - Mario Kart 8 Deluxe goes back to its loading screen right after the title's voice line, again and
     again (2 players, 5.0.1 and 5.1.0: #77's fix was the mods folder, not this); with CTGP-DX v1.1.1 it
     does not start at all (1). Nothing in Playtendeux starts a Switch game again once Eden has it: the
     loop is Eden's: it starts a game whose own code faults in its first minute again, up to four times
     (`Restarting the game:` in its log), then says `The game stopped:` and why. Wanted: those lines.
   - With Switch firmware 23 and its keys, the NCAs and keys are found and the games counted, and none
     is listed (5.1.0; older firmware works). Not what the code does: a file the keys cannot read is
     listed by its name, and 5.1.0 read them as 6.0 does. Wanted: the boot log's `[switch]` lines (files
     read, files that could not be, games listed) and the reason given for each file.
4. **Network shares** (6.0 test build). **Fix written** for three: a share with ES-DE's `covers`,
   `manuals` or `videos` folders beside the games was looked through forever and froze the app; a share
   could be added only on the Wii U, DS and 3DS pages; the list of shares stopped at seven, with no
   scrolling and no L1/R1. Written since: a Switch or Switch 2 game on a share is copied to the PS5 first
   ([#101](https://github.com/premohq/Playtendeux/issues/101), [N0](#n0)). Left: shares move to the
   system-wide settings.
5. **Breath of the Wild closes on entering a Champions' Ballad shrine** (Kamia Omuna; 2 players, 5.1.0;
   one got past it with a save backup). [Cemu's wiki](https://wiki.cemu.info/wiki/The_Legend_of_Zelda:_Breath_of_the_Wild)
   has a crash in the Champions' Ballad's Death Mountain shrine, gone with every graphic pack but FPS++ off: in
   the guide now, to be tried by these two. If it stays: `cemu.log` from it.
6. **Games that stop, with their logs already posted:**
   - 3DS: A Link Between Worlds closes after 40 seconds to 16 minutes
     ([#119](https://github.com/premohq/Playtendeux/issues/119), logs in the issue). **Fix written**
     (`patches/azahar` 0040): a texture copied from a surface that is not there. To play for half an hour on a
     console. Its cheats file held a web page, which is not the app's: 5.1.0
     downloads no cheats, and 6.0's download writes only an answer of 200.
   - 3DS: Inazuma Eleven 3 loads forever (`.3ds` and `.cci`), and Yo-kai Watch loops from a
     data-corruption error back to its logo (one player, 5.0.1, logs in the Discord post). A save the
     game cannot write reads to it as corrupt, and 5.0.1 already had #90's cause (`3e91e0d`, below):
     look in those logs for "Permission denied" under `/data/azahar` first.
   - Wii U: Hyrule Warriors loads forever (crash logs in the Discord's #logs, 19 November).
   - Switch: OpenBOR goes back to the library at once (5.0.1, logs in the Discord post).
   - 3DS: Metroid: Samus Returns and Dragon Quest VII stop on "Permission denied" under `/data/azahar`
     ([#90](https://github.com/premohq/Playtendeux/issues/90)). **Fix written** (`patches/azahar` 0038):
     Azahar's folders and files anyone's to write again, as 0028 meant, whatever the console's umask.
7. **The 6.0 test build's smaller ones:**
   - Breath of the Wild has no resolution, FPS or graphic pack choices and stays at 720p and 30 fps; most
     likely the community packs never downloaded. **Written:** the game's Graphic packs page says so, shows how
     the download stands and starts it with Cross.
   - Orbit leaves the 3DS's games out where Classic shows them (one player; not seen by the owner).
     Orbit draws the same list, and the same messages in its place, as Classic. Wanted: a photo and the
     boot log.
   - **Fix written:** the Game Boy, Game Boy Color, Super NES, Super Game Boy and Virtual Boy take `.zip`
     and `.7z`; the 3DS's fast forward goes past the TV's refresh (`patches/azahar` 0037); Copy logs to
     USB writes the files out to the drive (it said 18 were copied that were not there); the reports
     question is asked on a console whose start goes to the Setup check; a Switch 2 game started by its
     path goes to the Switch 2 side, where a `.nup` went to Cemu, which asked for keys.
8. **Switch 2, Phononenom's side** (12 players; send findings their way). New on the 6.0 test build and
   the 23 November alpha: Pokopia ignores the controller at its title (the controller type the launcher
   sends is the one Lichii reads: checked); Yoshi and the Mysterious Book draws
   wrongly, then closes after the first world's introduction; Kirby Air Riders, a black screen, choppy
   picture and sound, and opening the menu to quit freezes (logs in its #tested-games post; L1 and a
   touchpad click leave a game whose menu won't come, as on the Switch, now in the guide); Donkey Kong
   Bananza freezes with sound playing at the mine shaft's gem (logs; perhaps the memory wall), and stops
   at launch for another player (2 players); "barely boots anything past the menus" (one player: retest
   on Lichii's newest, step 1 above). Known to the side: Mario Kart World freezes the whole console or
   runs out of video memory (3 players), Ocarina of Time at 15 to 20 fps indoors (3), the memory wall at
   big loads (1). The testers want more of its games to start before 6.0.

#### After 6.0: one player each, a log first

One report each and no log yet: ask for one before anything else.

9. **Stops and freezes:** on the Switch, Tears of the Kingdom in the Depths
   ([#92](https://github.com/premohq/Playtendeux/issues/92), waiting on its Eden logs) and again after 12 and
   26 minutes on 5.1.0 ([#122](https://github.com/premohq/Playtendeux/issues/122): the launcher's boot logs
   only; most likely #97's fence-thread crash, which Eden then starts the game again after, and 6.0 has
   `patches/eden` 0020 for: wanted, Eden's `crash-*.txt` from the logs copied to USB), a Final Fantasy
   game that freezes every time where the PC plays it, and This War of Mine: Complete Edition's scavenger
   screen (the background blurs, nothing to pick, only Back works); on the Wii U, Mario & Sonic at the
   Rio 2016 Olympic Games, whose campaign stops with an error where single events play, and whose Mii has
   no head (most likely missing Mii files).
10. **Pictures:** on the Wii U, Devil's Third (every character a shadow, the blood blue; 5.0.0 and 5.0.1,
    [#135](https://github.com/premohq/Playtendeux/issues/135)). **Fix written** (`patches/cemu` 0059): what
    lies past a shadow map's far end is lit again, as with a D24 depth texture, which the PS5's GPU does not
    have. Worked out from reports of the same picture on AMD's other drivers, so to check on a console: the
    characters lit and the blood red, and the shadows of other Wii U games as they were. Also Need for
    Speed Most Wanted U (white trees), The Wind Waker HD (a texture glitch while panning; 6.0 test build);
    on the Switch, Silver Pines (its background flashes); on the 3DS, Pokémon Ultra Sun and Ultra Moon
    (blur, wrong models, and a custom texture pack closes it).
11. **Speed:** on the Wii U, Super Smash Bros. for Wii U (choppy) and Batman: Arkham Origins
    ([#15](https://github.com/premohq/Playtendeux/issues/15)); on the Switch, Mario & Luigi: Brothership
    (a minute of low frames at a time), Monster Hunter Generations Ultimate (under 30 fps), Metroid Prime
    Remastered (48 to 54 fps at area changes) and Yo-kai Watch (crackle and judder); on the 3DS,
    Majora's Mask 3D (17 to 20 fps in cutscenes).
12. **Wii U, from before:** a renamed account's name in games: Tekken Tag Tournament 2 still showed
    `player1:default`, Cemu's first account's name, after `patches/cemu/0045`, even with a new account:
    check on a console which account it ran on. Breath of the Wild's 60 fps packs: one makes the game
    slow motion, the other does nothing (5.0.1).

#### Asked for: features, after the bugs

What players asked for on the server, with how many: below every bug above. Where the roadmap already has
it, the link.

- **The DS's 3D above its own resolution, at 60 fps** (3 players, #100): [D5](#d5), written.
- **Settings that suit each game, picked for it** (3): [Settings for each game, picked by the
  app](#settings-for-each-game-picked-by-the-app).
- **Network shares for the Switch and the Switch 2** (2, #101): [N0](#n0), written.
- **The Wii Balance Board** (2): it pairs through the DolphinBar and the games do not see it. For Porpoise
  X; Phononenom has it on their list.
- **Netplay on the classics, and RetroAchievements' hardcore mode** (2 between them): hardcore is
  [T2](#t2).
- **Saves other emulators can use, and RomM's sync seeing the Switch's saves** (2, and #104's second
  comment).
- **Wii U discs, a real GamePad, and a disc drive for Wii discs** (2 between them): the GamePad was left
  out (#44, closed as not planned).
- **Switch 2 dumps as `.nsp`, not only `.nup`** (1): **written**: a `.nsp` or `.xci` whose title ID (read with
  the keys, or in its name) is a Switch 2 one (`04...`) is the Switch 2 side's, not the Switch's. Check on a
  console that Lichii plays one.
- **A European Wii U game in a language of the player's choosing** (1), as the Switch has: **written**
  (**Settings > System > Wii U language**).
- **The PS Move and PS Navigation controllers** (1): the owner will look.
- **Breath of the Wild in split screen** (1): needs an example of how it is done elsewhere.
- **The app closed when it stops answering** (1): the Switch and the Switch 2 have it (L1 and a touchpad
  click leave a game, and a stop that hangs starts the app again: Eden's `stop_limit.h`), now in the
  guide; the other sides with [S3](#s3).
- **A check that a game's files are not damaged** (1).
- **GBA link through Porpoise's own mGBA** (the team: Phononenom has a patch): for Porpoise X.
- **The Persona-style launcher back** (1): 5.1.0 made themes skins of one layout; as a theme,
  [L12](#l12).
- **Every system's files under one folder, `/data/playtendeux/<system>`** (1): [Next: a folder for each
  emulator](#next-a-folder-for-each-emulator).

Declined: other companies' systems (PlayStation, Genesis, Dreamcast, Neo Geo, MAME; 2 asked): Playtendeux
plays Nintendo's.

**Fixed in code, in no public build yet:** the Wii U installs stuck at 0% (#96; six players hit it on the
Discord, its most common Wii U complaint), the crash on reaching Settings > Play time (`724f692`; 2), the
Switch 2's own settings (`59f7245`; 2), Switch updates and DLC on an external drive (#106) and the
Switch's shaders built again at every start (#105), the player's own launcher music read as Off after a
game that starts the app again (#120, `711681e`), Wii U mods stuck at 0% (`b171274`, #96's fix,
which rewrote the mods copier too, a day after 5.1.0), and a large library's scrolling: a held direction
goes faster the longer it is held, a thousand games ten seconds away, not ninety (`11d9948`). A release
with them answers those players.

**Answered by the setup guide** (`471f65d`), the questions behind most of the server's help threads:
where each file goes (18 players), an app that won't start or isn't on the home screen (5), an old
version back after a restart, from two copies (3), Switch error 59 or Loader status 28 (2), Breath of the
Wild asking for a system update (2), Wii games on the Wii U side (1). Seven players asked for 6.0's
download ([#117](https://github.com/premohq/Playtendeux/issues/117)): it comes with the release.

### On GitHub

**The open issues on 9 November 2026**, and those opened since, to 9 December, each with what is left:

- **Fixed in 6.0's code, to close once it has run on a console:** #103 (120 Hz kept while the display
  settles), #104 (a save from standalone ProsperoEden), #105 (a stop's teardown time), #106 (update and
  DLC from any folder), #107 (the DS's RetroAchievements hash), #108 (Loader status 28 in words), #93
  (the touchpad's shortcuts with a Pro Controller), #94 (frame generation leaves the corner screen and
  menus alone), #96 (installs finish), #88 (real Wii Remotes through a DolphinBar), #82 (GameCube and Wii
  through Porpoise), #81 (Lossless Scaling's frame generation on the Switch), #120 (the player's own
  launcher music kept after a game, `711681e`), #110 (a single Joy-Con chosen shared by two players,
  below), #95 (the Wii U's corner screen as opaque as the player likes, below).
- **Waiting on a console run:** #97 (a run past ten minutes, `patches/eden` 0020), #92 (Tears of the
  Kingdom in the Depths: its Eden logs), #122 (Tears of the Kingdom again, on 5.1.0, which has no 0020:
  its Eden `crash-*.txt`).
- **Planned:** #99 (Lossless Scaling on the other sides: [F1](#f1)).
- **Written, waiting on a build and a console run:** #100 (the DS's 3D above its resolution: [D5](#d5)), #102 (a controller profile for each game: [G7](#g7)),
  #101 (Switch games on a share: [N0](#n0)).
- **Waiting on their reporters:** #90 (3DS games' errors: a fix written, above; the right stick as its
  touch, asked for there too, is written: `port/app/stylus_stick.h`), #72.
- **Opened since:** #119 (A Link Between Worlds closes after a random time: above); #121 (a Wii U
  library as a grid, and one for every console): the Console layout is one, in 6.0; #124 (a picture gallery
  for the USB devices' figures), a new screen, waiting on the owner's yes (CONTRIBUTING.md); #133 (a way to
  turn off the upscaling to 4K): **written**: the Wii U has the Switch's **Output resolution** (4K unless changed,
  the console's or one game's), and every Upscaling row names the size sent. To try on a console: a Wii U game at
  1080p, the library after it at its own size, then one at 4K, and 120 Hz with each; #135 (Devil's Third, above); #117, #131 and #134 (the README's
  6.0 download, not there until the release); #123 (empty, a duplicate: to close). The report intake's:
  #125 (anyone's reports on the table) and #126 (the table read whole for a request) are fixed in
  `tools/log-intake`, live once it is deployed (its README's upgrade), and a closed session no longer counts as
  a failure on the table (`4bdd824f`, live); #127 (no hourly site rebuild) wants the `PAGES_TOKEN` secret, and the
  Worker's log now says when it is missing. #128 (5.1.0 emptying the Wii U's `keys.txt`) is closed, its
  fix (`166e5af`) in 6.0.

**#95, the second screen's opacity. Done** (`patches/cemu` 0056). Of the sides, only the Wii U draws one
screen over the other (its corner screen, `patches/cemu` 0008): the 3DS's and DS's layouts keep their
screens apart, and the cores that have two (the Game & Watch's, the VS. System's) draw both in their own
picture. The corner is Cemu's backbuffer quad: below 100% it is drawn with a pipeline of its own that
blends it by its opacity, set for each draw. **Corner opacity**, in the Wii U's in-game Screens under its
corner screen and shown while that is on, goes 10% to 100% in steps of 10, Left and Right changing it as
Volume does; `cornerOpacity` is with the Wii U's game settings (`GameSettingNames`), 100 by default, and
left out of the reports as Volume is. Not built or run here. A side that one day draws a screen over
another takes the same row and setting.

**#110, two players on a left and a right Joy-Con.** Eden's Controller type is one for every player,
applied in four places in ProsperoEdenX: the session's start (`headless/main.cpp`, each player's
`controller_type`), the in-game menu (`EcamControllers`), a controller that joins during a game, and the
game's own controller screen (`headless/controller_applet.h`), where, with no type chosen, a game that
takes single Joy-Cons and no pair already gets a left one for players 1 and 3 and a right one for 2 and 4.
**Done, the owner agreeing** (`patches/eden` 0030): with Left or Right Joy-Con chosen, player 1 gets
that one and player 2 the other, as two people share a pair (3 and 4 the same again), in all four
places; a game that takes only the one chosen still gives it to every player; the row's help says so
in every language. A type for each player would have been four rows. Not built or run here: if
1-2-Switch still takes the second DualSense as player 1, Eden's log at its joining screen (its `Game
asks for ... players` and `EDEN_PLAYER` lines) tells the game's own screen from that DualSense's player.

### Launcher 6.0: what is left of its pictures

**The Timeline's real discs and cartridges.** The owner, 5 November 2026: the Timeline should show each
game's own disc, cartridge or card, as images from a database, instead of box art on a drawn shape
(`port/frontend/shell/timeline.cpp` draws the shape, its label the game's box art). GameTDB has discs
(`art.gametdb.com/<system>/disc/<region>/<ID>.png`, the 3D boxes in `cover3D`: checked on the Wii U, and its
Wii pages list them too), for what it covers, so the Wii U, the Wii and the GameCube can start there. The
cartridges and cards of the other systems have a source to find: a database with no account or key first,
as the screenshots below (`thumbnails.libretro.com` has box art, title screens and snaps, no media). The
drawn shape stays for a game with no picture. Done for the DS, 3DS and Switch cards (GameTDB's), and for the
libretro sides' cartridges, from the region each game file's name gives: the LaunchBox Games Database's
"Cart - Front" pictures (no account; `tools/render-carts.py` makes the table, the app fetches the pictures
from `images.launchbox-app.com`), which also gives those games their years on the ruler; a Game & Watch
game is its own unit, from the same pictures. Left: the Disk Card, the Satellaview's Memory Pak, the iQue
Card and VS. boards, which it has few or none of;
and a drawn Famicom or Super Famicom shape for a Japanese game it has no picture of.

**Orbit's background, the gaps:** the 3DS has no save-state picture yet (its frame needs reading back from
the GPU), the Wii U and the Switch have no save states to take one from, and Game & Watch has no screenshot
set anywhere without a key. Switch 2 games newer than blawar/titledb (Pokémon Pokopia, Kirby Air Riders,
Mario Tennis Fever, November 2026) have no screenshot until it lists them. IGDB has every console, its
pictures public (`images.igdb.com`), but its API wants a Twitch key, so only as a table made at build time.

### Settings for each game, picked by the app

The owner, 6 November 2026: **per-game settings on every side, with the emulator picking what suits each
game best**, so a game plays well the first time with nothing to set. The player's own choice always
wins: a row they changed stays theirs, and each game can go back to its picks.

- **What each side has to start from:** Porpoise's Picks and its per-game profiles on the GameCube and Wii
  (`recommended.ini`, `auto_picks`, a game's `game-settings/<ID>.ini`), which this can follow; a Wii U
  game's graphic packs and profile; a Switch game's own settings and performance switches; the classics'
  core options.
- **Where the picks come from:** a table in the app by game ID, as `port/app/gametdb` is, written from what
  is known to work (the compatibility list, the emulators' own per-game settings, players' reports).
- **What it has to respect:** nothing unmeasured turned on by itself (the rule for performance
  experiments), and a pick that makes a game worse has to be easy to report and take back.

### Every Nintendo system

The owner, 29 October 2026: **Playtendeux's scope is every Nintendo system there is an emulator for,
the obscure ones too, and Nintendo's arcade hardware.** The side switch is a carousel now, so the bar
takes any number of systems.

**How: libretro cores behind Playtendeux's own UI.** One libretro frontend of the app's runs every
core, and each system looks and works as the others do: its side in the carousel, its library with
box art, the game menu, the in-game menu (its screens, picture, volume, controls, save states, back
to the library) and its settings, all Playtendeux's. Adding a system is then mostly a core and a
library entry (its file types, its box art's source, its default folder), so more or less every
emulator libretro has comes in the same way. What the frontend has to do once, for all of them:

- **The core's calls:** `retro_load_game`, `retro_run` once a frame, the video it hands over
  (software frames, and a Vulkan context for the cores that render with one: ParaLLEl-RDP for the
  N64, Dolphin), the audio batches at the core's rate, `retro_get_memory_data` for the save RAM
  written to the system's saves folder, `retro_serialize` for the in-game menu's save-state slots,
  and the core options as rows of the system's settings.
- **The DualSense** mapped to the RetroPad per system, with the touchpad's shortcuts as on the other
  sides (Touchpad click + Options for the in-game menu).
- **Where a core lives:** in the app, linked in as now or loaded as a core file by the loader Porpoise
  already has (see [Next: every emulator in the app](#next-every-emulator-in-the-app)). The payload
  SDK's `dlfcn.c` is no way in: without a dynamic loader its calls fail (`tools/link.sh`).
- **Its own core per system first, the best one** (below), and a second core as a choice where one
  is faster.

**Each its own look**, as the first four sides have theirs: its colour (its row in `kSystems`: the side's
accent, its tile, the libretro in-game menu's), its controller drawn on its tile and in the mark at the
top left (every console's in a ring), and a backdrop motif of its own (`port/frontend/shell/consoles.cpp`:
the GameCube's cubes, the Wii's ripples, the N64's turning triangles, the SNES's four buttons, the NES's
pad and scanlines, the GBA's streaks, the GBC's coloured pixels, the Game Boy's dot matrix, the Virtual
Boy's red floor of lines, the Pokémon mini's bolts).

**The classic systems already added** (JMUtechnologies, PR #87 and PR #91) are to run on the best
emulator there is for each, replaced where they do not, maybe as libretro cores. This is the N64, the
NES, the Game Boy, the Game Boy Color and the Game Boy Advance. Not GameCube and Wii (Dolphin, through
Porpoise), and not the four sides the app began with (Wii U, 3DS, DS, Switch).

| System | Runs now (RETRO-INTEGRATION.md, GAMEBOY-INTEGRATION.md) | The best to try |
|---|---|---|
| N64 | PS5N64X (ParaLLEl-N64), Mupen64Plus as the other choice | Mupen64Plus-Next with ParaLLEl-RDP and ParaLLEl-RSP, ParaLLEl-N64's successor |
| NES | PS5NESX (FCEUmm), FCEUmm as the other choice | Mesen, the most accurate; Nestopia UE next |
| GB, GBC | PS5GBCX (mGBA 0.10.5's GB core) | SameBoy, the most accurate; Gambatte next |
| GBA | PS5GBAX (mGBA 0.10.5) | mGBA stays, at its newest |

**Still to add**, with the emulators to look at first (to check, each, for what it runs today):

| System | Emulators |
|---|---|
| SNES / Super Famicom, with Satellaview and Sufami Turbo | bsnes (the most accurate), Mesen 2, Snes9x for speed; the Sufami Turbo's two carts play now |
| Super Game Boy | bsnes; SameBoy's SGB mode (mGBA's plays it now) |
| Nintendo 64DD | ares, Mupen64Plus-Next (ParaLLEl-N64's core plays it now) |
| Game & Watch | MAME's handhelds (gw-libretro's simulator plays them now) |
| e-Reader | mGBA, with the GBA (written: its core takes the cards in the data folder's `ereader`, from the in-game menu) |
| iQue Player | MAME, where it runs it (the N64's core plays it now) |
| Color TV-Game | none known: discrete logic with no game files; to check MAME before promising it |
| Arcade: Donkey Kong, Donkey Kong Jr., Mario Bros., Popeye, Punch-Out!!, Radar Scope, Sheriff, Space Fever and the rest of Nintendo's own boards | MAME |
| Arcade: VS. System and VS. UniSystem, PlayChoice-10, Nintendo Super System | Mesen and FCEUmm (VS.), MAME |
| Arcade: Aleck64 (N64-based), Triforce (GameCube-based) | MAME (Aleck64); Dolphin's Triforce work, if any is current (upstream Dolphin has none) |

**Arcade is less of a concern** (the owner, 9 November 2026): the home systems above come first.

The arcade boards wait on **MAME** (GPL-2.0-or-later, so it can be linked; FBNeo's licence forbids that),
built with only Nintendo's drivers: its own build system and the libretro OSD made to work with the PS5's C
library, a piece of work of its own.

- **The donor apps give way to the frontend**: PR #87's and PR #91's systems move onto it, one at a
  time, as their best core runs there. Porpoise already runs Dolphin as a libretro core, so its
  frontend code is the place to start from (GameCube and Wii stay on Dolphin).
- Each core measured on the console, speed and accuracy, before it becomes a system's default
  (performance changes stay off until measured). The one it replaces stays a choice until then.
- Saves keep working: a core that writes them differently converts them once, the originals kept
  aside.
- None of PR #87's and PR #91's runtimes has been built for the PS5 or run on a console yet, so the
  first step is to build and qualify them, whichever cores they end up with.
- **Room for more systems in the code:** a system is a `ps5launcher::System` and a place in
  `kBarOrder` (`frontend/launcher.h`, `shell/shell_internal.h`); arrays sized by the side count
  (the catalogue's and the settings' lists, `lastLook`, `noticeRetro`) grow with it. Which sides
  are shown is a bit each in `ui.sides`, read with an upper limit (2047 for 11 sides) that grows too,
  and an `int` holds 31 of them: past that it needs a wider mask or a list of names.

### GameCube and Wii: Porpoise X as Eden is

The owner, 31 October 2026: Porpoise X (premohq/Porpoise-X) goes the way ProsperoEdenX went for the
Switch side: its UI taken out, Playtendeux's in its place, every one of its settings and features kept.
Its work is on its `ps5-ecam` branch (as ProsperoEdenX's `ps5`), which `tools/retro/sources.json` pins;
its `main` stays upstream's (4.0 now).

2. **None of its own screens** when Playtendeux starts it: no library, settings, memory cards, setup or
   update check; its UI's assets (fonts, images, sounds, themes) neither loaded nor packaged, only what
   the emulation reads (Dolphin's `Sys`, `recommended.ini`, the per-game profiles). **Started:** `3b36a08`
   (no menu music, sounds, jingle or cover downloads), `3a4b194` (no updates, home screen tiles or first
   start of its own, its folder kept in `/data/porpoise`), and at `196e291` the GBA link (#1), real Wii
   Remotes through a DolphinBar, the Switch 2's GameCube controller and a Swedish interface (Porpoise's
   #36, #37, #34), and at `8f42dd3` all of it on Porpoise 4.5, the owner's new base (the new look, PlayStation
   Move, the Controller Hub, Triforce, VRR). At `528557b`, Phononenom's in-game menu as Playtendeux's sheet (quick tiles, one list of
   categories, Controls with the button layouts, Customize Buttons and the live controller test), its loading
   screen, any player in any GameCube port and each GBA's own screen and button mode. Its fonts and theme stay until step 4's menu replaces its in-game one, which draws with them.
3. **Its settings in Playtendeux's Settings**, the GameCube and Wii sides' and a game's own: every row of
   its `add_game_rows` (Video, Enhancements, Graphics, Audio, Controls, System, Wii Remote), with its
   controller layouts and Wii Remote setup, written to its own files by `port/retro/porpoise_settings.cpp`
   (**done:** the files), in every language. Its menus' own (themes, library views, menu music) are
   Playtendeux's launcher's. **Started:** the two sides' Graphics, Controls and System pages and a game's
   (`port/frontend/shell/porpoise_rows.cpp`, a table of Porpoise's keys), with the rows Porpoise's own
   Settings shows before Show All Settings: internal resolution, anti-aliasing, widescreen, screen filter
   and its strength, frame generation and steady 30 fps, the frame rate counter, output resolution; button
   layout, vibration, the Wii controller and pointer; volume, Resume where you left off, the system
   language. Next: the rest of `add_game_rows` behind › rows (Enhancements' advanced options, Graphics,
   Audio, Controls, Wii Remote, Emulation, Console), then your layouts and the Wii Remote's setup; until
   then Emulator settings > Open emulator settings and saves has them in Porpoise's own menus.
4. **Playtendeux's loading screen and in-game menu** drawn by Porpoise's program over its frames, as Eden's
   (`port/eden/ingame.cpp` built into it): a `port/porpoise/ingame.cpp` with the session file the
   launcher writes (`ps5eden::WriteSession`'s), recording into Porpoise's present pass
   (`src/porpoise_vk.cpp`), its rows Porpoise's in-game actions (save states, the game's settings,
   controllers and the Wii Remote's pointer, fast forward, screenshot, cheats, back to the library).
5. **To check on a console** at each step: a GameCube and a Wii game started, played, quit back to the
   library; a setting changed in Playtendeux seen in the game.

### EmulationStation, the other frontend

**Started, 30 October 2026, not built yet.** ES-DE as a choice beside the launcher (Settings > Launcher >
Start in EmulationStation, when the app has it): Mihawk's PS5 port of ES-DE 3.5.0 (`esde-port` in
`tools/deps.json`: his patches/0001 and his PS5 glue), with Playtendeux's glue in place of his
(`port/esde/ps5`), only what Playtendeux's ES-DE uses linked into the program, and `patches/esde` (ES-DE's
scraper in its menu, its notes and log lines saying what Playtendeux does). The
launcher writes ES-DE's systems and game lists from its library before each start (`port/esde/esde.cpp`),
and every game ES-DE starts plays here and goes back to it (`port/esde/handoff.h`). Checked on the host:
the files ES-DE reads (`tools/tests/test-esde.sh`, and against ES-DE's own systems file), the handoff,
both patches applying to ES-DE 3.5.0, the glue compiling. Next:

- **`make esde` the first time**: `tools/build-esde.sh` builds it over the public PS5 OpenGL SDK 1.0.2
  (darkxex's copy of BlackBearReloaded's), where Mihawk builds it over his own OpenGL tree: the first
  build says whether that holds, then a console: the start from the launcher, a game from each kind of
  side (the Wii U's and the 3DS's in the app, the Switch's and the other sides' programs) and back,
  L1 at the start, Quit.
- **Its media from the launcher's covers**, so ES-DE has box art before its scraper runs.

### Switch 2

**Moving to Lichii's newest (the owner, 9 November 2026):** see *6.0: Before it ships*, step 1.

**The core is Lichii, as its PS5 port runs it (9 November 2026):** EglantinePS5 at its main of 10 November
(`972abeb`, past v1.000.110), whose core is zortos293/Lichii at `3140648a` with the port's 71 core patches over it (its
`tools/eglantine-patches`): NUP containers, Ocarina of Time, Mario Kart World's memory work on a PS5 without
Pro memory, and the JIT's code cache in pieces. Playtendeux adds one more from upstream Lichii until the port
has it (`patches/eglantine` 0015, its core patch 0076): Ocarina of Time's helper calls, whose rejected compute
programs stopped the GPU as the game entered a scene (10 November). The owner asked on 5 November for Lichii's all-in-one
(`9b1a32dbb1`, 956 commits on); that move was written (patches/eglantine 0010, in the history at 04c38d3) and
did not configure: the port patches the core by text anchors, and Lichii's rewritten sockets and GPU thread
moved more than fifteen of them, the multiplayer hardening's thirteen among them. Lichii gains about 200 commits a day, so a newer core comes by moving the port's pin when
its author moves his, or by a port of our own made on this base and proved on a console first. Multithreaded
recording (`EDEN_NX2_PARALLEL_RECORD`) stays off until measured on a console.

**Experimental; source integration wired, build and console verification pending.** The first Switch 2
experiment used Takoroka's
eden-nx2 support in ProsperoEdenX to identify Switch 2 NPDMs and scan ExeFS/RomFS game folders. That
code remains the library's format detector; it is not the Switch 2 runtime. Switch 2 games now have
their own side and launch through the pinned EglantinePS5 child runtime. The game page marks Switch 2
**Experimental**. The requested runtime is
[EglantinePS5](https://github.com/heydemoura/EglantinePS5), not an expansion of Porpoise-X; its
upstream commit is pinned in `tools/deps.json` and built by `make eglantine` in `.deps/eglantine`, with
`patches/eglantine` (`tools/eglantine-patches.sh`). Source work now adds a separate Switch 2 side and
catalogue, key/firmware setup checks, a child-runtime build/package step, staged game launch and
return to Playtendeux, separate settings and launch-time forwarding of the supported video, audio, control
and performance values. EmulationStation also receives the side and aliases existing Switch art.
None of this has been built or run on the console yet.

Still to do:

- **Keep the Lichii-derived core working as a PS5 child runtime:** the pinned EglantinePS5 revision's
  Eglantine submodule is [Lichii](https://github.com/zortos293/Lichii) source commit
  `3140648a668aaebf87bae2dea17512fdca125ba0`. Playtendeux
  packages the PS5-targeted EglantinePS5 port, not Lichii's desktop Linux binary. Port upstream changes
  only through the PS5 toolchain and preserve Playtendeux's launch, settings, shared in-game menu, and
  return path. Keep the core and PS5-port revisions pinned; recheck compatibility when either pin moves.
- **Build and review the child runtime:** run the pinned EglantinePS5 build and Playtendeux packaging;
  fix any upstream integration or toolchain failures. Do not describe this source work as a verified
  build until the build is actually run.
- **Shared in-game menu source path:** the child build now compiles Playtendeux's existing Switch menu
  into EglantinePS5, draws it in the Vulkan window pass, routes the DualSense menu controls, applies
  supported runtime settings (including controller style), and returns to the library from the menu.
  The session-file path is forwarded so apps using an external data root can find the same menu
  session. This is source integration only: build it and have a tester verify the menu, input,
  settings, loading display and return path on a console before calling it working. Unsupported
  Eden-only controls remain unavailable on Switch 2.
- **Console report:** testers report game-folder discovery on internal and external storage, a game
  launch, keys/firmware handling, controller behavior, settings, exit/return, logs and performance.
  Do not infer compatibility or performance from source review or a successful build.
- **Performance work follows the runtime:** measure EglantinePS5 on hardware first. Revisit
  eden-nx2-specific macro compiler and sparse-image work only if Eden-NX2 remains in use and a
  console report demonstrates the need.

### Lighter

- **`sce_sys/pic1.dds`** is a copy of `pic0.dds` (8 MB): check whether the console needs it.
- **Package size in the README** for the next release, and its notes.

### Cleaner code

- `shell_internal.h` is still one class for the whole launcher, and `shell/settings.cpp` about 2,700
  lines: split the settings pages into their own files, and the Library's, the hub's and the pages'
  state out of the class.
- Host tests for what was checked by hand: `ps5net::Resolve`'s cache; run the preview's scripts in CI
  (they need lavapipe). The catalogue's round trip (archive fields, play time), the update's unpacking
  and the DS screens' places have theirs now (`test-catalog.sh`, `test-update.sh`, `test-screens.sh`).

## Next: a folder for each emulator

A release of its own, once the rebuild has shipped and run on consoles, so that a known-good version
is there underneath it. **Effort:** M, most of it the paths saved in files and testing on each kind of
drive.

### Where it stands

The paths are in the code now, on this branch, with a layout that differs from the plan below: the
four folders sit beside `/data/playtendeux` rather than inside a new `/data/Playtendeux`, and the
launcher's own files stay in `/data/playtendeux`.

- **Also there:** `tools/separate-systems.py`, which copies instead, on a computer, with a full backup
  checked by hashes first; the app takes its copies by the same markers.
- **Still to do:** the `Playtendeux` names below (the data folder, `Playtendeux-data`, `ps5cemu.json`,
  the macros). **Go back** is held back after Reorganize even to a version that has the folders too:
  once one is out, compare versions there. Whether the folders stay beside `ps5cemu` or move inside a
  `/data/Playtendeux` is still the owner's choice.
- **Checked on a PC only:** host tests (`test-reorganize.sh`, `test-paths.sh`, `test-saves-paths.sh`,
  `test-eden-paths.sh`, `test-separate-systems.py`), the launcher preview's prompt and row, and a
  compile of every port source and Eden's changed files with the PS5 build's flags. To check on a
  console: Reorganize on `/data`, on a USB drive and on extended storage; Later, then the Settings row;
  a tile made before; Put back, then Go back; a power cut halfway (pull the plug during the start).

### What changes

The data folder is named after the app, and each emulator's files are in a folder named after it.
Today Cemu's lie at the top of `/data/playtendeux`, among the launcher's:

```
/data/PS5-ECAM/
  cemu/      settings.xml, mlc01/ (installed games and saves), games/, keys.txt, graphicPacks/,
             controllerProfiles/
  azahar/    as now
  melonds/   as now
  eden/      as now
  launcher/  its settings (ps5cemu.json now), library.json, covers/, themes/, music/, network shares
  amiibo/  cache/  logs/      shared by more than one side
```

The other old names go too: `Playtendeux-data` on a USB drive or extended storage, `ps5cemu.json`, and
in the code the `PS5CEMU_` macros and the `ps5cemu` names.

**What stays:** the app's title ID, `PPSA99360`. Every home screen tile starts the app by it, so a new
one would break them all, and a title ID can only be four letters and five digits anyway. The name on
the home screen is already Playtendeux. With the same app, an update needs no new install and leaves no
old app to delete: the in-app update replaces the files in place as it does now.

### How it goes

1. The update installs as any other.
2. At the first start of the new version, a prompt explains the change: **Reorganize** or **Not now**.
3. **Reorganize** moves the folders. They are on the same drive, so each move is a rename, not a copy:
   about 20 of them, under a second whatever the data's size (300 GB of Wii U games moves as fast as
   one file), with no free space needed. It works the same for data on a USB drive or extended storage.
4. **Not now** keeps the old layout working, and asks again later; Settings has the same button.

### What needs care

- **Paths saved in files:** Cemu's `settings.xml` (its MLC path and game folders), Azahar's config,
  Eden's `prosperoeden.json` (`game_files`), the launcher's `library.json`, and the caches keyed by path
  (`archives.bin`, `cache/switch-games.txt`, Eden's `covers/`). Each is rewritten from the old place to
  the new. `ps5paths::Relocated` (`port/app/paths.h`) already does this for data moved to a USB drive
  (#52): the same idea, for more folders.
- **Home screen tiles:** each one stores its game's full path (`--rom`, `port/app/forwarders.h`). A
  game in `/data/playtendeux/games` would no longer be there, so the new version translates an old path when
  a tile starts it: the tiles keep working, and nobody remakes them.
- **Eden's program has its folder built in:** `kDataDir` is `/data/playtendeux/eden` in
  `patches/eden/0003`. It changes there, and Eden is rebuilt (`tools/build-eden.sh`) and shipped in the
  same update.
- **Go back to the previous version** (Settings > Online, `ps5update::GoBack`): the release before would
  look for `/data/playtendeux`, find nothing and start as if new (nothing lost, but it looks lost). Go back
  moves the folders back first, or is not offered once they have moved.
- **A power cut halfway through:** each move is written down before it is made, so the next start
  finishes the reorganizing or puts everything back.
- **Backups** (`port/app/saves.h`) are stored by system, not by folder, so a backup from before
  restores into the new places; only its `settings/` names the old `ps5cemu.json`.
- **Saves** live inside these folders and move with them: nothing to convert.
- **To check on a console:** reorganizing on `/data`, on a USB drive and on extended storage; tiles made
  before; Go back after reorganizing; Not now, then Reorganize from Settings; an update from the
  release before straight to this one.

## Next: every emulator in the app

Asked for on 21 December 2026: "All the emulators should be embedded not a separate app", Eden,
Lichii, Porpoise and Cemu named. Every game plays in the app's own process, as the 3DS's, the DS's and
the libretro cores' do, and goes back to the library there with no restart. **Effort:** L, most of it
on consoles: memory, stopping a game cleanly, and speed against the separate programs. Steps 0 to 4
are written (22 December 2026) and pass their PC tests; none has run on a console yet.

**It may not cost speed** (the owner's rule, 22 December 2026). A core file does not make a game faster:
it is the same emulator, driver and recompiler, and what it brings is the library back without a restart.
So a side changes over only once its core has been measured on consoles, against its program with the same
games and settings, as no slower and not short of memory. Until then the core files are in no release:
`make release IN_APP=1` builds them, to measure, and every other build starts the programs as before.

### Where it stands

- **In the app:** Azahar (3DS) and melonDS (DS) linked in, started for a game and shut down after it
  (`ps5azahar`, `ps5melonds`); the libretro cores the same way (`ps5libretro`, `port/main_ps5.cpp`).
- **In the app, once a process:** Cemu (Wii U). Its stop is a clean one, desktop Cemu's End emulation
  (`StopGame`, `port/app/emulator.cpp`: the cores, then the GPU thread with the renderer and
  VideoOut), and the library shows after it. The next game starts the app over, because Cemu cannot
  yet start a second game in the same process.
- **Programs of their own,** started with LoadExec and starting the app again at the end: Eden
  (`eden/eboot.bin`, ProsperoEdenX), Lichii (`ps5eglantine`, EglantinePS5) and Porpoise X
  (`retro/porpoise`). Each draws Playtendeux's loading screen and in-game menu inside itself, from the
  session file the launcher writes (`ps5eden::WriteSession`, the theme's colours in it too).
- **What makes it possible:** Porpoise X already loads Dolphin as a separate core file into its own
  process and unloads it again: Mihawk's in-process ELF loader from his PS5 RetroArch
  (`src/core_loader_ps5.cpp`, GPL-3.0-or-later). It puts a core's code in executable direct memory
  (`ps5platform/exec.h`, as Azahar's recompiler uses), binds the core's imports by name to a table the
  program exports (`core_imports.inc`), and registers its unwind frames. A core has its own copy of
  everything it links, so Eden's and Lichii's `Common::`, Dynarmic and fmt never meet Azahar's or each
  other's: linked into one program, they would clash.
- **Shared already:** Eden's build pins the same RADV (PS5_Mesa `7b59ef27`), payload SDK fork
  (`b83202be`) and boilerplate as the app, fmt 12.1 and Boost 1.90 as the app has, and builds with
  emulated TLS (the loader does not take `PT_TLS`). Porpoise builds with this app's RADV and SDK fork.
- **Already run games one after another in one process:** Eden (its program's own loop, and a stop
  past 10 s starts the app again: `headless/stop_limit.h`) and Dolphin. Cemu does not.

### How it goes, in order

0. **Measure on a console first** (S): memory free at a game's first frame in the app against inside
   Eden's, EglantinePS5's and Porpoise's programs (the launcher's textures and GPU objects are given
   back before a game, `Gfx::Stop`; the linked-in emulators' code is not), and executable memory
   left once a JIT has its cache. The Switch 2 is the one at risk: Mario Kart World already needed
   memory work on a PS5 without Pro memory. **Written:** the boot log's `[memory]` line at each game's
   first frame (`port/ps5/memory_free.h`), in the app and, in the same words, in Eden's and
   EglantinePS5's programs' logs; Porpoise's program writes its own (`event=first picture`, in its
   trace), and in the app it is the app's line. The figures need a console.
1. **The loader in the app** (M): Porpoise's loader in `port/ps5/`, credited, with the app's own import
   table: the C and C++ runtime, the RADV the app links (one driver and one VideoOut for every core),
   audio, pads, files and network shares, and Playtendeux's services (log, settings, reports). Host
   tests: two small cores that define the same names load side by side and each calls its own, one
   unloads and loads again with its memory zeroed, and one that throws finds its frames. **Written:**
   `port/ps5/core_loader.h`, the list of what a core may import (`port/ps5/core_imports.txt`, kept by
   `tools/core-imports.py add CORE.so`), how a core is linked (`tools/core`), those tests
   (`tools/tests/test-core-loader.sh`), and the core and offset in a crash report. Step 2 uses it.
2. **GameCube and Wii first** (M): Porpoise X whole, with its Picks and per-game profiles, Wii Remotes,
   the DolphinBar, GBA link, Move, the microphone, its loading screen and its in-game menu, as one core
   file beside its program, which the app loads, plays a game with and unloads. Not a library linked in
   with the app's own menu over Dolphin's frames, as this step first said: everything the side does today
   comes with it, one source builds both, and a copy without the file plays by the program. **Written:**
   in Porpoise X, `tools/build-core.sh` and a small interface (`src/playtendoh_core.h`: run a game with
   the program's arguments, then return with every thread, port and GPU object given up); in the app,
   `port/retro/porpoise_core.h`, which hands it the controllers and the TV's output the driver has open,
   and puts back what a program would have taken with it. Dolphin is still a core file of its own, loaded
   by Porpoise's loader inside. Host test: `tools/tests/test-porpoise-core.sh`. Porpoise's part waits for
   its pin (`tools/retro/sources.json`) to move to it, and for an `IN_APP=1` build. Porpoise X's copy of
   the interface has the names from before Playtendeux's (`playtendoh_core_run` and the rest); the app's,
   `port/retro/runtime/playtendeux_core.h`, has Playtendeux's, and its loader takes either until Porpoise X
   takes the new ones. To see on a console: a
   game, back to the library (the boot log says `back to the library in this process`), another of the same
   side, then one of each other kind; 120 Hz output and V-Sync, which now go through the output the
   launcher opened; and a PlayStation Move, whose device bus the core loads itself, the app not being
   linked with it. The app now needs four more of the console's modules as it starts (HTTP, SSL, network
   state, sysmodule), as Porpoise's program does.
3. **The Wii U back to the library at once** (M, can go alongside 1 and 2): after `StopGame`, the
   launcher shows in the same process instead of starting over. Cemu's guest memory (`MemMapperPS5`),
   recompiler cache and threads have to be given back for that, and checked by starting another side's
   game straight after. A second Wii U game still starts the app over until Cemu's state resets
   (worth offering upstream to cemu-project); a stop past 5 s still does, as now. **Written:** the
   guest's memory and the recompiler's jump table are given back (`PS5Cemu_MemMapperTrim`), and frame
   generation's and ReShade's GPU objects with Cemu's device. The recompiled code's memory stays until
   the app starts over. After a Wii U game any game that plays in the app starts it over first. To see
   on a console: the library after a game (the boot log says `back to the library in this process, on
   the Wii U side`, and the two `[memory]` lines how much came back), then each kind of game after it.
4. **The Switch** (L): ProsperoEdenX builds Eden as a core file as well as its program (a `make core`
   beside its package), with the interface every core file has (step 2's). Its fault handler for fast
   memory is chained with the app's crash handler, not put in its place. The 10 s stop limit stays: past it
   the app starts over on the Switch side, as Eden's program does now. **Written:** in `patches/eden` 0030,
   `headless/core_entry.cpp`, `core.cmake` and `tools/build-core.sh`: the program's own frontend compiled
   again without what the app has (the driver, filesystem access, the crash report, OpenGL and the
   launcher), which ends with every thread, table and stream given up. Its heap is the program's own (an
   arena a thread, freed blocks kept by their thread), and so is that heap's place at the top of the pool:
   the app's has eight arenas for all threads, whose locks would slow shader compiles and the recompiler.
   It goes back to the app whole as the core is unloaded (`eden_heap_release`). In the app,
   `port/eden/eden_core.h`, over `port/ps5/core_play.h`, which Porpoise's side now uses too. The session
   file, the arguments and the result file stay for now, as the program takes them: one way in for both
   until the program goes (step 6), and then `port/app/menu_theme.h` can. ProsperoEden's driver fixes are
   the app's too in an `IN_APP=1` build (`patches/mesa` 0011-0014: they start every game's shader cache
   over). The app now needs two more of the console's modules as it starts, the PS5 keyboard's (for a
   game's text), as Eden's program does. The file is 42 MB, about 16 in the zip. Host test:
   `tools/tests/test-eden-core.sh`. To see on a console: the app still starting; a game, back to the
   library, another Switch game, then one of each other kind (which starts the app over first, as the 3DS's
   and the DS's do); the first-frame `[memory]` line against the program's; speed against the program; 120
   Hz output; a game that asks for text; a game left while it loads; and one whose stop hangs. An
   `IN_APP=1` build has the core; without `eden/eden_core.so` in the app's folder the program plays, to
   compare the two.
5. **The Switch 2 stays a program of its own.** Its games run short of memory with a whole process to
   themselves: `patches/eglantine` 0035 records a session whose heap held 1.92 GB, where a write waited 10 s
   for 2 MiB and the game ended. Started as a program it gets the console's memory with nothing of the app in
   it; inside the app, the app's own image alone is some 350 MiB, and what earlier games left behind comes on
   top. To look at again only if step 0's figures show room to spare on a PS5 without Pro memory. It starts
   from the same library, with the same menus, and goes back to it either way.
6. **A program leaves the package** only once its side's core has been measured on consoles as no slower,
   with memory to spare: `eden/` and `retro/porpoise`, with their own RADV and runtime copies. Until then a
   release plays by the program, and so does an `IN_APP=1` build whose core file is missing or of another
   version.

### What needs care

- **Memory:** the app's code and data stay while a core runs. The cores are loaded only for a game and
  unloaded after it, and the launcher's threads (library scans, music, covers) wait while one plays.
- **A crash or a hang takes the app with it,** where today it ends only the other program. The side
  is remembered before the game starts (as now), the crash report names the core, and a stop limit
  starts the app over on that side.
- **Speed:** each core measured against its own program with the same games and settings (frame
  rate, first frame, shader compiles) before it replaces it. The likely costs: the app's allocator in
  place of a core's own (Eden's core brings its own; Porpoise's program has the same kind as the app), and
  thread-locals in a core not yet built with emulated TLS (Eden's is).
- **One RADV:** Eden's and EglantinePS5's driver patches, if any differ from `patches/mesa`, join
  them there.
- **The owner's choices:** whether Lichii, an Eden with Switch 2 support, could later play both
  Switch sides as one core (only if it plays Switch games as well as ProsperoEdenX's Eden); and
  whether Cemu should become a core file too, so the app holds no emulator while a game plays (only if
  step 0 shows the Switch cores need that memory).
- **Licences:** Eden, Eglantine, Porpoise X and the loader are GPL-3.0-or-later, Dolphin
  GPL-2.0-or-later and Cemu MPL-2.0, which all go into the app's GPL-3.0-or-later as Azahar and
  melonDS already do.
- **To check on a console,** for each side as it moves: ten games in a row without a restart, the
  memory free at the library after each; every row of the in-game menu; save states; Quit while a game
  is loading; a stop held past its limit; a game started from EmulationStation and from a home screen
  tile; data on a USB drive; and the frame rate against the program it replaces.

## Later: Playtendeux beyond the PS5

The owner, 4 November 2026: **builds of the app for other platforms, down the road**: the PS4, Xbox
(UWP), PC (Windows), Linux, macOS, iOS and Android, and the Switch and Switch 2 themselves. The same
app on each, its launcher, library, in-game menus, settings and saves as they are here, its emulators
the ones each platform can run. The owner, 9 November 2026: **PC, Mac, Linux and Android with the 6.0
release, if possible**, started only once a 6.0 build is confirmed good on a console. The owner, 29 December
2026: the PC's is **an app of its own**, complete for 6.0. It is started, and its emulators start games on
Windows ([DESKTOP.md](DESKTOP.md) has how it stands), as is the Switch 2's ([below](#the-switch-2-started)). What
each needs:

- **The launcher and menus away from the PS5's own calls:** its Vulkan drawing (port/ui), the
  DualSense, the PS5's sound, files and notifications behind one small layer per platform, as
  `port/ps5` is the PS5's.
- **Each emulator's own builds for that platform** (Cemu, Azahar, melonDS, Eden, the libretro cores,
  Dolphin), pinned as here, where the platform allows them: Xbox's UWP and iOS limit JIT and
  executable memory, the Switches have their own homebrew toolchains, and the PS4 has less memory and
  an older GPU.
- **A package for each**, and the update check and its releases per platform.

### The Switch 2: started

Started 9 December 2026, ahead of the order above, as the desktop's is: [SWITCH2.md](SWITCH2.md) has
how each PS5 call is answered there, the plan and where it stands. **Nothing of it has run on a console
yet.**

- **Built:** the app as homebrew, `make switch2` (`switch2/CMakeLists.txt`, `port/switch2`):
  `build/switch2/app/playtendeux.nro`, for the Homebrew Menu, laid out as the desktop's. Every side is
  there; the Switch and Switch 2 sides list and start the games installed on the console, and the others
  list their games and keep their settings, and say their emulator is not in this version yet.
- **The Vulkan driver:** there is one already, so Mihawk's RADV is not ported: the Switch 2's GPU is
  NVIDIA's, and ouncebrew's [OunceVK](https://github.com/ouncebrew/ouncevk) is NVK with a Switch 2
  backend, pinned in `tools/deps.json` with [libounce](https://github.com/ouncebrew/libounce).
- **Next, in order:** the launcher on a console; the classics' libretro cores; melonDS, Azahar and
  Porpoise with kaiHEN's JIT memory; the Wii U last.
- **For the owner:** the buttons by place as on the desktop (B chooses, as Cross does), the words for the
  console ("this system", "your controller"), the font for what Lexend lacks (the console's shared fonts),
  and where this goes against 6.0 and the PC builds.

## Ideas

A list of things Playtendeux could do next: fixes, quality of life, new features and a few long shots.
Written 22 October 2026, against the code at `184f41f` (5.0.1 in progress). Nothing here is planned or
promised; it is a list to pick from.

Each idea was checked against the code first, so none of them is already in the app (what was checked
and left out is at the end); the ones done since are taken out. Where an idea comes from another emulator or launcher, it says which.

**Effort:** S is a day or two, M about a week, L more than that or needs research first.

### Stability and fixes

<a id="s3"></a>**S3. A safe start for a game that keeps crashing** (M) · **Written**, not yet tried on a console
After two crashes in a row with the same game, the launcher offers to start it once with nothing extra: no
graphic packs or mods, no cheats, the side's default settings (`port/app/safe_start.h`,
`ps5settings::Plain`). Several closed issues were this: #15 (Batman's 60 FPS pack), #20 (3DS cheats), #24 (a
graphic pack with `content/`). Left: the Switch, the Switch 2, the GameCube and the Wii, whose programs read
their mods and cheats themselves; Cemu's own Accurate barriers and Full sync, kept in its settings.xml.

<a id="s4"></a>**S4. Close out the A/B experiments** (M)
`port/frontend/settings.h` still has flags "on in 4.0.0's test builds, for the A/B that decides it"
(`idleSpinUs`, `schedulerSpinUs`, `idleEventsUs`, `isolateCores`, `tscClocks`, `driverClockTsc`,
`asyncSubmit`, `gpuWaitSleepUs`) and others off "until a console has measured it" (`fastTls`,
`heapThreadCache`). A hidden **Diagnostics > Benchmark** could play a game for a minute each way and
write a `[bench]` summary from the `[perf]` lines, so Discord testers can send numbers. Then settle the
defaults and delete the paths that lost.

<a id="s8"></a>**S8. Updates you can undo** (M) · **Done:** [`39c2657`](https://github.com/premohq/Playtendeux/commit/39c2657), all but the release notes before installing
`port/app/updates.cpp` moves the new files over the old ones. Keep what it replaces in a `previous/`
folder and offer **Settings > Online > Go back to 5.0.0**. While there: **Skip this version**, and the
release notes shown before **Update now** (What's new only shows after). Dolphin has update tracks for
the same reason.

<a id="s9"></a>**S9. Pause when the PS menu opens** (M)
Nothing checks the PS5's system state (no `sceSystemServiceGetStatus` anywhere), so a game runs on under
the PS menu and into rest mode. At least: pause 3DS and DS games and make an automatic save state
(G3 (done)) when the PS menu comes up or the console goes to rest mode, as most PS5 games pause there.

<a id="s10"></a>**S10. A real pause behind the Wii U and Switch menus** (L)
A known issue in the guide: a Wii U game runs on behind its in-game menu, and now a Switch game does too.
Cemu has no pause, so its cores would have to be held at the scheduler. On the Switch side, find out first
why ProsperoEden's port keeps `system.Pause()` out.

<a id="s11"></a>**S11. A compatibility list for every side, kept fresh** (S to M) · **Done:** the marks on the games, from the
reports players agree to send, fetched as the app starts (`port/app/compatibility.cpp`, `port/app/reports.h`)

### Quality of life: the launcher and library

<a id="l1"></a>**L1. Your own collections** (M) · **Done** for named ones (a game's Options > Collections)
Left: ones made by themselves from GameTDB's genre and players, which the app already has
(`port/app/gameinfo.h`).

<a id="l4"></a>**L4. More cover styles** (S to M)
`port/app/boxart.cpp` fetches GameTDB's 2D `coverHQ` and `cover`, and for 3D box art each game's scanned box
from the LaunchBox Games Database (`tools/render-carts.py` makes its table, `launchbox-boxes.tsv.gz`). GameTDB
also has full covers (front, spine and back). A theme or a setting could use them.

<a id="l5"></a>**L5. Game descriptions in your language** (M)
The app carries GameTDB's English databases only (`port/app/gameinfo.h`). GameTDB has German, French,
Spanish, Italian, Japanese and others. Download the one for the menus' language when it is chosen, to
keep the app's ZIP small.

<a id="l6"></a>**L6. Delete and uninstall from the game menu** (S to M) · **Done** for installed updates and DLC: the 3DS's (#80) and the Wii U's (`ps5emu::RemoveInstalled`); deleting a game not yet
The game menu has no delete. An installed 3DS CIA (and its update and DLC), or a Wii U update in
`mlc01`, can only be removed by FTP today (#58 was about that). Hold Cross to delete, with the saves kept
unless asked.

<a id="l8"></a>**L8. The time and the DualSense's battery in a corner** (S) · **Half done:** the time is in the bar's corner; for the battery, [`821a6e3`](https://github.com/premohq/Playtendeux/commit/821a6e3) logs the pad state's undescribed bytes, to find it on a console
As the PS5's home screen and Daijishou show them.

<a id="l10"></a>**L10. Saves for each PS5 user on the 3DS, DS and Switch** (M)
The Wii U side can give each PS5 user a Wii U account of their own (`accountPerUser`). The other sides
share one set of saves. Eden has user profiles of its own to map them to.

<a id="l11"></a>**L11. Who's player 2** (S to M)
On the Wii U, players 2 to 4 are the other signed-in users' DualSenses, with no way to choose who is
who. A sheet before
a game (or in the in-game menu) where each player presses Cross to take their place, as the Switch's
"Change grip/order" does. It matters for Nintendo Land and Mario Party 10.

<a id="l12"></a>**L12. Get themes** (M)
Themes are JSON files in `/data/playtendeux/themes`. A page that lists a community themes repository on
GitHub and downloads one, as ES-DE's theme downloader does.

<a id="l13"></a>**L13. Set up every emulator from a USB drive** (M to L) · asked for by the owner, 2026-11-04 · **Written**
(`port/frontend/shell/discover.cpp`, `port/app/discovery.h`), not yet tried on a console; what was asked for:
The Setup check (`port/frontend/shell/setup.cpp`) says what each side is missing and where to put it,
but the files still have to be copied by hand. Instead, a **Set up from USB** action there looks through
every connected drive (`ConnectedDrives()`) for what each emulator needs and puts each where it goes:
the Wii U's `keys.txt` and online files, the Switch's `prod.keys`/`title.keys` and firmware (for Eden and
EglantinePS5 alike), the 3DS's system files and `aes_keys.txt`, the DS's BIOS and firmware, the GameCube
and Wii's IPL and DSP files, and the libretro cores' BIOS (`disksys.rom`, the Super Game Boy's, the
Satellaview's), plus each side's game folders, offered as that side's games folder. Files are told
apart by name and contents (size and checksum for BIOS dumps, the keys files' entries), never by guess;
each found file is listed with where it will go before anything is copied, a file already there is kept
unless it is chosen, and the check runs again after, so each side's status shows what changed. The
first start's Setup offers it as soon as a drive is plugged in.

### Quality of life: in a game

<a id="g2"></a>**G2. Pictures and times on the save state slots** (M) · **Written** for the DS and the classics, not yet tried on a console
While the in-game menu's Save states page is open, the picture saved beside the chosen slot's state
(`ps5shots::SaveStatePicture`) stands where the game's cover is, and the slot says when it was saved. Left: the
3DS, whose states have a time but no picture yet: its frame can be read as the remote screen reads it.

<a id="g5"></a>**G5. Touch hotspots** (M)
A DualSense button that touches one fixed point of the touch screen: a game's map, its item menu, its
"Y" button on the bottom screen. Citra and Azahar call it "touch from button".

<a id="g7"></a>**G7. Buttons for each game** (M)
A game can have its own picture, sound and speed (`GameSettingNames`), but not its own buttons, turbo or
A/B. Dolphin and Cemu on a PC both have per-game controller profiles.

**Written** (#102), not yet built or run. On the 3DS, the DS, the Switch and the classics a game's own
buttons are in `gameButtons` in ps5cemu.json, all of them together (one swap is two of them), and its
turbo button is with its other settings (`GameSettingNames`). In the game, what its **Buttons** change is
the game's when it has settings of its own (**Settings for this game only**), else its system's; in the
launcher, **Game settings > Controls** has A and B, each button and the turbo button, with the Switch's
deadzone, as the GameCube's and Wii's games had already. A Wii U game's are each player's whole
controller, as Cemu's profiles keep it: **Settings for this game only**, now in its in-game menu too, saves
them as `controllerProfiles/game-<title ID>-player<1 to 4>.xml` beside the side's, loaded as the game starts
(`UseGameControllers`, `port/app/controllers.cpp`), and each player's touchpad click is the game's as well.
To try on a console: a button changed for one Wii U game, then another game and the first again.

<a id="g8"></a>**G8. Screenshots** (M)
A quick action or a hotkey that saves a PNG to `/data/playtendeux/screenshots/<game>/`, a gallery on the
game's page, and one picked as the game's background.

### The Switch side

Since ProsperoEden's launcher is no longer opened from the app (`1579f25`), these went with it.

<a id="n0"></a>**N0. Games on a network share** (M, #101)
The other sides play from an SMB or NFS share because their emulators run in the app, whose file
calls go through `port/ps5/netfs_files.cpp`. Eden and Lichii are programs of their own, so a `/net/...`
game is out of their reach.

**Written** (the owner's choice, 2026-12-11), not yet built or run: the launcher copies the game to the PS5
before it starts (`ps5archive::Copy`, `port/app/game_archives.cpp`), into the cache the games unpacked from
archives are in, under the same sheet. Each game has a folder there: its file, or its ExeFS and RomFS, and on
the Switch side its newest update and its DLC on the share (`ps5eden::SharedFiles`), which Eden finds as in
any game's folder of its own. A file is copied again only when its size or time changes; with the computer
off, the copy plays. To try on a console: how long a 15 GB game takes over a cable and over Wi-Fi, Circle in
the middle of one, an update added on the share after, and a start with the computer off. A Switch game's
`mods`, `cheats` and `reshade` folders beside it on the share are copied too, whole, and again when a file in
them changes; to try: a mod added on the share after the first start, and one taken away.

<a id="n3"></a>**N3. Updates and DLC, shown** (S to M) · **Done** for the Switch (`port/eden/addons.h`): the update's version as the game shows it and the DLC count, on its page and in Recently played
The library pairs a game with the update and DLC beside it, but does not show it. Show which version
will run and which DLC is there, on the game's page.

<a id="n5"></a>**N5. Switch games from a network share** (L)
A game on a share is copied to the PS5 first ([N0](#n0)). To play it from the share itself, with no copy to
wait for or keep, Eden would read through the app's `/net` layer (`port/ps5/netfs_files.cpp`), linked into
its program as `headless/ecam.cmake` links other Playtendeux sources. Only if the copies prove a nuisance.

### New features for each system

<a id="w1"></a>**W1. Wii U online with Pretendo** (L)
Cemu on a PC plays online through Pretendo Network with your own Wii U's `otp.bin`, `seeprom.bin` and
account files: Mario Kart 8, Splatoon, Smash. Nothing in the app wires it up. Needs a check of Cemu's
network and TLS paths on the console.

<a id="w2"></a>**W2. Import saves from USB** (S to M)
The guide explains how to copy saves from Cemu or Citra on a PC by FTP, path by path. A game's **Saves**
could import them from a USB drive itself, in the PC emulators' layouts, SaveMii's for the Wii U and
Checkpoint's for the 3DS. Apollo Save Tool does this on the PS4.

<a id="d2"></a>**D2. DSi games** (L) · **Written** for a cartridge's, not yet built or run
A game made for the DSi alone starts as a DSi (`port/melonds/core.cpp`), with the player's own `dsi_bios9.bin`,
`dsi_bios7.bin`, `dsi_firmware.bin` and `dsi_nand.bin` in the DS's BIOS folder (`system/ds`). The Setup check has
a row for them. Compiled and linked against melonDS on a PC. To try on a console: one DSi game, its save and a
save state, **Settings > Emulator > DSi sound processor** each way, and a DS game after it. Left: DSiWare, which
has to be installed in the NAND with its ticket and title metadata (melonDS's `ImportTitle`).

<a id="d3"></a>**D3. DS Wi-Fi through Wiimmfi** (L)
melonDS emulates the DS's wireless, and Wiimmfi still runs Nintendo WFC for Pokémon's GTS and Mario
Kart DS. The guide lists the DS's wireless as not there.

<a id="d4"></a>**D4. The DS's LCD look** (S to M) · **The grid is written**, not yet tried on a console
**LCD**, a screen filter for the DS and the libretro consoles: each pixel's red, green and blue side by side and
a thin seam around it, where a pixel is at least a few of the TV's (`port/melonds/shaders/screens.frag`). Left:
the DS screen's own colours, and frame blending for games that flicker sprites to fake transparency (the Game Boys'
cores have theirs), as RetroArch's handheld shaders do.

<a id="f1"></a>**F1. Lossless Scaling's frame generation on the other sides** (L, #99)
The Switch side generates frames with the player's own `Lossless.dll` (#81), else MihawkGen; the 3DS
and Wii U sides have MihawkGen alone (`port/cemu/FrameGenPS5.cpp`, Cemu patch 0042, Azahar patch
0033), the DS none. Eden's LSFG is a module of its own (`video_core/frame_gen/lossless_dll.h`, which reads the DLL's
shaders, and `renderer_vulkan/present/frame_gen.cpp`, the passes), GPL-3.0 as the app is: built into the
app once, beside MihawkGen in `FrameGenPS5`, the Vulkan sides would choose it as the Switch does
(`Lossless.dll` where the Switch side reads it). The request's order: the 3DS first, then the DS, the Wii U last.
Not in 6.0: its passes need the player's own `Lossless.dll` and a console to be run at all, and a wrong one
can hang the PS5's GPU, so it is written with both at hand.

<a id="d5"></a>**D5. The DS's 3D above its own resolution** (L, #100) · **Written**, not yet run on a console
Mario Kart DS and the other 3D games drawn at 2x to 4x, chosen as the 3DS side's internal resolution
is (the request asks for that same selector): **Internal resolution** on the DS's Graphics page, a game's own and
the in-game menu's. melonDS scales its 3D only in its OpenGL renderers, so above 1x the app has a renderer of its
own behind melonDS's interface (`port/melonds/render3d.h`): on the processor, in bands shared by a few threads,
the 2D engines' layers put together over it at the same size, and a game's captures (3D on both screens) kept at
it too. 1x is melonDS's software renderer, as before. Compared with it picture by picture on a PC
(`tools/tests/test-ds-3d.sh`). To check on a console: the speed at 2x to 4x (the `[perfds]` lines) in Mario Kart
DS and a Pokémon game, a game with 3D on both screens, a save state and rewind above 1x, and the menu's switch.

<a id="t2"></a>**T2. RetroAchievements hardcore mode** (M)
The DS's achievements are softcore only (`port/app/achievements.h`). Hardcore turns off states, rewind,
cheats and slow speeds, and adds leaderboards. Rich presence, and the badges' pictures in the menu, can
come with it. RetroArch, DuckStation and PCSX2 all offer it.

### The DualSense

<a id="h1"></a>**H1. The DualSense's microphone as the game's** (L, needs a test first)
The DS side has "R3 held to blow". The DualSense has a microphone: Nintendogs, Spirit Tracks' pan
flute, and the 3DS's and GamePad's microphones. First check that a HEN lets homebrew open it.

<a id="h2"></a>**H2. Adaptive triggers for ZL and ZR** (S to M)
A light stop halfway down, or resistance, set for each side or game, for racing games and shooters.
Check first that the payload SDK reaches `scePadSetTriggerEffect`.

### A phone or computer as a companion

The remote touch screen's HTTP server (`port/stream`) already reaches every phone on the network. It can
do more.

<a id="p2"></a>**P2. A phone as players 2 to 4** (M)
A page of touch buttons as a controller, for Wii U party games with more players than DualSenses, as
AirConsole does.

<a id="p3"></a>**P3. A phone's motion for the GamePad** (S to M)
The GamePad's gyroscope from the phone's own, for aiming in Splatoon from the phone's screen. Browsers
may only give motion over HTTPS, so check that first.

<a id="p4"></a>**P4. The library and the logs on the phone** (S to M)
A page listing your games, and the latest `boot.log` to attach to an issue from the phone. Goes with
S2 (done).

### Bigger and stranger

<a id="i3"></a>**I3. DS local play between two PS5s** (L)
melonDS 1.0 has local multiplayer over a LAN. Two PS5s on one network as two DSes: Mario Kart DS,
Pokémon trades and battles.

<a id="i5"></a>**I5. "Where you left off" cards** (M)
With [G2](#g2), G3 (done) and [G8](#g8): the launcher's home row shows the last picture of each game,
how long ago, and its play time, and Cross resumes it, like the PS5's own activity cards. The library
would look like your games, not their boxes.

<a id="i6"></a>**I6. Cheats you can download** (M) · **Written** (`port/app/cheat_fetch.cpp`): for the whole library or one
game, on every console that has them

### Checked and left out

These came up and are already in the app: play time, turbo buttons, themes and your own themes, favourites
and sorting, rewind and fast forward on the DS, five save state slots on the 3DS and DS, RetroAchievements
on the DS, the community graphic packs' updater, frame generation, FSR 1, home screen tiles, network
shares, games in archives, Wii U accounts for each PS5 user, Skylanders portals and the rest of the USB
devices, the GamePad's sound on the DualSense's speaker, Artic Base and Artic Setup, the remote touch
screen, and atomic writes of the settings and catalog files.

Left out on purpose: Wii U save states (Cemu has none), PS5 trophies (out of reach for homebrew), the
3DS's rewind (Azahar has none, and its states are large), and a real Wii U GamePad (#44, closed as not
planned).
