# Reports to the project

Playtendeux can send a short report to the project each time a game ends, so the owner and the project's
maintainers can see which games run, on which PS5 models and firmware, and what fails, without anyone
uploading logs by hand. This page lists everything a report holds. The app's code is
`port/app/reports.cpp` (what is kept and scrubbed), `port/app/report_send.cpp` (sending) and
`tools/log-intake` (where it goes).

## When

- **In a release, only with your yes.** Playtendeux asks once, on its first start (or the first start of
  6.0), and Settings > Accounts and updates > *Send reports* changes it at any time. Turning it off deletes the reports
  waiting to be sent and the install ID at once.
- **In a pre-release** (a nightly: a test build of what comes next, made from the `nightly` branch, `make`'s
  `CHANNEL`; it says "Pre-release 6.0.0 C" in a corner at all times, and its ZIP is named `-pre-C`), reports are on from its first start, so the problems testers hit
  reach the project. It still asks once, and *Not now* there, or Settings > Accounts and updates > *Send reports*,
  turns them off in every nightly after. A no given in a release is asked once more in a nightly; a yes
  from any build counts.
- **Never while you play.** As a game starts, the launcher notes it; when the launcher is back, that
  becomes a report in the data folder's `reports/outbox/`, and the outbox is sent a few seconds later,
  on its own, while the launcher is idle. Starting a game stops a send.
- A report that cannot be sent waits: at most 20 reports, 512 KB and 14 days, the oldest dropped first.
- A build from this repository sends to the project's intake. One built with `PLAYTENDEUX_REPORT_URL` set
  empty asks nothing and sends nothing.

## What a report holds (schema 1)

| Field | Example | What it is |
|---|---|---|
| `schema` | `1` | this table's version |
| `install` | `3f9c…` (32 hex digits) | a random number the app makes when you say yes, to count consoles. It is not your console's ID, and a new one is made if you turn reports off and on again |
| `app`, `commit` | `6.0.0`, `76f7fd0` | Playtendeux's version and the commit it was built from (which pins every emulator's revision) |
| `side`, `emulator` | `switch`, `eden` | the system and the emulator that ran the game: `cemu`, `azahar`, `melonds`, `eden`, `eglantine`, `porpoise`, a libretro core (`mgba`, `mesen`...) or a system's own program (`n64`, `mupen64plus`...) |
| `titleId`, `name` | `0100f2c0115b6000`, `The Legend of Zelda: Tears of the Kingdom` | the game, as the library names it (80 characters at most) |
| `started` | `1762700000` | when it started, in seconds |
| `result` | `ended`, `failed`, `crashed`, `closed` | left from its menu; did not start; crashed; or the app or console was closed under it |
| `seconds` | `2520` | how long it ran, when it ended from its menu |
| `error` | `The game's keys are missing` | why it failed or crashed, scrubbed as the log is (300 characters at most) |
| `settings` | `{"nxResolution": 2, "nxFrameGeneration": 1}` | the game's settings that change how it runs, as numbers. Not volume, language, region or controls |
| `firmware`, `model` | `11.60`, `pro` | the PS5's firmware, and `base`, `slim`, `pro` or `unknown` |
| `jit`, `hen` | `true`, `true` | whether the app got JIT memory and reached `/data` |
| `log` | | the last 120 lines (16 KB at most) of Playtendeux's own boot log for that session, scrubbed |
| `logs` | `[{"file": "core.log", "text": "…"}]` | the emulator's own logs of that session, for those that keep logs of their own (Cemu, Azahar, Eden, Lichii, Porpoise and the systems' own programs): at most three, a crash's or a hang's first, each its last lines (8 KB at most), scrubbed as the boot log. Eden's and Lichii's are their `logs/` (stderr, crash, hang, thread and stop reports) and their core's `eden_log.txt`. Only files the emulator wrote while the game ran, and only their names, never their folders |

## What a report never holds

Your PSN name, online ID or account ID; your console's serial number; IP or MAC addresses; your PS5
users' names; your RetroAchievements or SteamGridDB account, password, token or key; Switch room names,
passwords and nicknames; Wi-Fi names; network shares' addresses and logins; e-mail addresses; folder
names (every path is cut to `<path>/file.ext`); your saves; anything from a game's memory; your game
list.

The app scrubs the log and the error before a report is written (`ps5reports::Scrub`): the names it
knows (your PS5 users', your RetroAchievements user, room names and nicknames) wherever they are;
IPv4, IPv6 and MAC addresses; e-mail addresses; URLs and paths; what follows words such as `user`,
`token`, `password`, `ssid`, `serial`, `nickname` and `room`; and runs of 32 hex digits or more. The
intake scrubs the patterns again. `tools/tests/test-reports.sh` makes reports from a log full of
made-up personal data and fails if any of it is left.

## Where it goes

To the project's intake, a small service the owner runs (`tools/log-intake`). It keeps the reports in a
private database for 180 days, which only the owner and the project's maintainers can read. Of the sender
it keeps one thing, beside the report: a tag of four hex digits made from the first part of its network
address, which some 256 networks share, so it names none. The address itself is used only to limit how
many reports it takes and is never kept. The tag lets the table count networks rather than install IDs,
which anyone can make up, and lets the intake take only so many reports a day from one network. It
publishes one thing: a table with one row a game (how many consoles and sessions, how they ended, the
firmware and models seen), with no install ID, no tag and no log. Every hour, with the owner's own statuses
(`tools/compat-list.json`), the project's site makes `status.json` from it (`tools/compat_feed.py`): Playable,
Issues or Not playable for each game, which the app fetches as it starts and shows as a mark on the games you
have (Settings > Launcher > How games run turns them off). No page lists them, so a game somebody made up
shows to nobody.

A game only the reports know gets its mark from what consoles say, each having one say however many reports it
sends (a console is a network, as above): Playable once it went well on two, and on two for each it did not;
Issues, or Not playable when it went well on none, once it went badly on three. The list's own say comes first.
A report that came with no log does not count: the app sends its log with every one.

A game's name in a report is whatever its sender wrote, so `status.json` names a game only as
the owner's list does, or GameTDB or the LaunchBox Games Database (the databases the app carries) for
its system, or, for a Switch 2 game, the eShop's list of titles (its own title ID only under that title's name);
any other game is left out, and its reports stay in the private database. So is a game whose title ID
or system no copy of the app gives, whatever its name.
