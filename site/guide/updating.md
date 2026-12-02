# Updating

Playtendeux updates itself, and an update keeps your games, saves and settings: none of them are in the
app's own folder.

## From inside the app {#in-app}

When Playtendeux starts, it asks GitHub whether a newer release is out, and if one is, it offers it:

1. Choose **Update now**. It downloads the release (Circle stops it) and checks it against the release's
   checksum.
2. It puts the new files in place of the old ones and starts again, on the new version.
3. If the PS5 doesn't start it again by itself, close Playtendeux and start it from the home screen.

**Skip this version** stops it asking about that release at start. **Settings > Accounts and updates >
Playtendeux updates** checks again at any time.

After an update, Playtendeux opens once on what the new version brings.

![Settings > Accounts and updates: RetroAchievements, reports, a SteamGridDB key, and Playtendeux updates.](img/accounts-updates.jpg)

## Going back {#going-back}

An update keeps the version it replaced until the next update. **Settings > Accounts and updates > Go back
to** (hold Cross) puts it back and starts it, and the newer release isn't offered at start again.

## By hand {#by-hand}

1. Download the new ZIP and unzip it ([Install](install.md#download)).
2. Copy its `PPSA99360` folder over the one on the console, replacing the files.
3. Start Playtendeux.

Copy over **the copy you start**: if there are two, the home screen may start the old one
([keep one](install.md#one-copy)).

## From PS5CEMU-HAR or PS5-ECAM {#from-older}

Playtendeux was called PS5CEMU-HAR, then PS5-ECAM. The title ID has always been `PPSA99360`, so updating
from any of them is the same as above, and your games, saves and settings come with you:

- **Its first start as Playtendeux renames its folders:** `/data/ps5cemu` becomes `/data/playtendeux`, and
  a drive's `PS5CEMU-HAR-data` becomes `Playtendeux-data`. It renames them in place (nothing is copied,
  and nothing already there is written over), and settings, home screen tiles and backups made before
  still find everything. `boot.log`'s `[renamed]` lines say what it did.

- **Everything in one folder:** an install from before keeps its folders where they were, and goes on working
  there. A start then asks once whether to move them into `/data/playtendeux`, by kind and by console
  (**Move them**, **Keep as they are** or **Not now**); see [an install from before](files.md#older-install).
- **Updating to 6.0:** at its first start Playtendeux looks for games on your drives and in `/data`, and the
  new systems it finds games for (GameCube, Wii and the classics) appear in the bar by themselves; a system
  you had hidden stays hidden. A folder you chose for a system before is kept as it is. **Settings >
  Diagnostics > First-time setup** shows 6.0's layouts and the accessibility choices.
- Older versions' updaters (up to 4.0.1) still find the new release.
