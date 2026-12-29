# The report intake

Where Playtendeux's reports go (`docs/REPORTS.md` says what a report holds). A Cloudflare Worker with a
D1 database:

- `POST /v1/report`: one report from the app (64 KB at most). Checked against schema 1 and the sides and title IDs
  the app gives (`src/report.js`), limited to 20 a minute per install ID and 30 per network address, and to 50 a day
  from one network and 5,000 a day in all (past 25 MB of logs in a day, a report is kept without its logs:
  `wrangler.toml`'s `[vars]`), scrubbed again, and kept in D1 with its network's tag: four hex digits made from the
  address's first part (the first three numbers of an IPv4 one, groups of an IPv6 one), which some 256 networks
  share, so it names none. The address itself is never stored.
- `GET /v1/compatibility.json`: one row a game, no install ID, no log. Made every hour by the cron and kept, never
  for a request, so no request makes the intake read every report. It counts networks, not install IDs (which
  the sender makes up): a game's consoles are networks, each counts its newest five sessions of the game, a game's
  name is the one the most networks gave it, and its common error one two networks or more gave. A report that came
  with no log does not count: the app sends its log with every one.
- GitHub Pages reads the table every hour (`.github/workflows/pages.yml`), each game named as the owner's list or
  the app's databases name it (a Switch 2 game: as the eShop's list does, its title ID and name together)
  and the others left out (`tools/compat_feed.py`'s `named`), as `status.json`: the app's marks on the player's own
  games. No page shows it. `well` and `badly`, the networks a game went well on and did not, are what a mark goes by.
- `GET /v1/reports`: the reports themselves, logs and all, for the owner's and the project's maintainers' triage
  (`tools/triage/fetch_reports.py`), only with the `READ_TOKEN` secret (none set: 404, as if it were not there). Never
  cached. No install ID: each report has a `console`, a hash of it keyed by the token, the same for one console, to
  count them. Filters: `after` (an id: what came since, oldest first), `before` (the page after the newest), `since`,
  `side`, `emulator`, `title`, `app`, `commit` (its first characters), `result` (a comma between), `limit` (200 at
  most) and `logs=0`.
- Once a day, reports older than 180 days are deleted.
- Every hour, the table is made again and the site built from it (the Pages workflow started on `Playtendeux`, the main
  branch), so the console's `status.json` is never more than an hour old. GitHub's own hourly
  schedule in `pages.yml` stays, but GitHub runs it only every few hours.

The app holds no secret: only the intake's address, given at build time. The Worker holds two, if you
give them: `PAGES_TOKEN`, which can do nothing but start this repository's workflows, and `READ_TOKEN`, which
reads the reports back.

## Setting it up (about ten minutes, free)

Needs Node.js 18 or newer and a free Cloudflare account.

```bash
cd tools/log-intake
npx wrangler login
npx wrangler d1 create playtendoh-reports
```

Put the `database_id` it prints into `wrangler.toml`, in place of `REPLACE_WITH_THE_ID_WRANGLER_D1_CREATE_PRINTS`
(that file has no secret in it, so it can be committed), then:

```bash
npx wrangler d1 execute playtendoh-reports --remote --file schema.sql
npx wrangler deploy
```

`deploy` prints the Worker's address, for example `https://playtendoh-reports.<account>.workers.dev`.
Then:

1. **The app:** `tools/build-cemu.sh` builds this intake's address in
   (`https://playtendoh-reports.pixelnet321.workers.dev/v1/report`). Another intake: `make release
   PLAYTENDEUX_REPORT_URL=https://.../v1/report`; none: `PLAYTENDEUX_REPORT_URL=` (empty), and the app
   asks nothing and sends nothing.
2. **The site:** on GitHub, Settings > Secrets and variables > Actions > Variables, add `REPORTS_URL`
   = `https://playtendoh-reports.<account>.workers.dev` (no path). The Pages workflow then fetches the
   table every hour, or at once from Actions > Pages > Run workflow.
3. **Every hour, for sure:** on GitHub, Settings > Developer settings > Fine-grained tokens, make one for
   `premohq/Playtendeux` alone with Actions: Read and write, then `npx wrangler secret put PAGES_TOKEN`
   (paste it) and `npx wrangler deploy`. Without it the intake starts nothing, and the site waits for
   GitHub's schedule.

4. **The reports, for you and your agent:** make a long random token (`openssl rand -hex 32`), then
   `npx wrangler secret put READ_TOKEN` (paste it) and `npx wrangler deploy`. Keep it as you would a password:
   it reads every report. Then see *Reading the reports*.

## Upgrading an intake set up before reports had a network tag

The database needs the `net` column before the new Worker is deployed (until then the Worker can't keep a report,
and the app keeps it and sends it later). From `tools/log-intake`, in this order:

```bash
npx wrangler d1 execute playtendoh-reports --remote --command "ALTER TABLE reports ADD COLUMN net TEXT"
npx wrangler d1 execute playtendoh-reports --remote --file schema.sql
npx wrangler deploy
```

Reports kept before have no tag: the table counts each of their install IDs as a network, as it counted them before,
and leaves out those of a side or a title ID no copy of the app gives, which the intake takes no more.

## When someone sends fake reports

The app is open source and holds no secret, so nothing proves a report came from it, and anyone can send one. What
the intake does: it turns away a side or a title ID the app never gives; it counts networks rather than install IDs,
and a network's say in a game is five sessions, so one sender can't outvote the players or rename a game; it takes 50
reports a day from a network; and the site shows a game only under a name the owner's list or a database has. A
sender with many networks (a VPN's) still gets reports in, five sessions a game for each. To find them, and delete
everything their install IDs sent (from `tools/log-intake`; the table is made again within the hour):

```bash
npx wrangler d1 execute playtendoh-reports --remote --command \
  "SELECT net, install, side, title_id, name, result, datetime(received, 'unixepoch') AS at FROM reports WHERE title_id = 'THE_GAME'"
npx wrangler d1 execute playtendoh-reports --remote --command \
  "DELETE FROM reports WHERE install IN (SELECT install FROM reports WHERE title_id = 'THE_GAME' AND name = 'THE_NAME_THEY_GAVE')"
```

To turn a network away, put its tag (the `net` column) in `BLOCKED_NETWORKS` in `wrangler.toml` and `npx wrangler
deploy`. Some 256 other networks have the same tag: their reports wait in the app until it is taken out again. Reports
from before the tag have none to block, and the intake keeps no address to look up: nothing it holds says who sent a
report.

## Floods

Cloudflare's own DDoS protection stands in front of the Worker, and the Worker turns fake reports away cheaply (the
table is never made for a request), but every request counts against the free plan's 100,000 a day, turned away or
not. Past them the intake answers nothing until the next day: the app keeps its reports and sends them later, and the
site keeps its last table. For Cloudflare to drop a flood before it reaches the Worker, give the intake a route on a
domain of your own on Cloudflare and a rate limiting rule for it there (the free plan has one), then build the app
with that address (`PLAYTENDEUX_REPORT_URL`); or take Workers Paid, which has 10 million requests a month.

## Reading the reports

**With `tools/triage/fetch_reports.py`**, from the repository's folder, anywhere (`docs/CRASH-TRIAGE.md` says
how to triage them):

```bash
export PLAYTENDEUX_REPORTS_TOKEN=...   # READ_TOKEN's value
python3 -B tools/triage/fetch_reports.py --new                       # what came since the last fetch
python3 -B tools/triage/fetch_reports.py --since 2d --side switch2 --result crashed,failed
python3 -B tools/triage/fetch_reports.py --since 2026-11-20 --match 6.0.0 --index-only
```

Each report goes into `build/triage/reports` (git ignores it: never commit one) with its logs, and the tool
prints what came in: each side's endings and the games that crash or fail the most, with how many consoles.
**A Claude Code session in the cloud** needs no token in its environment: add `READ_TOKEN`'s value as the
environment's network secret for `playtendoh-reports.pixelnet321.workers.dev` (Authorization, Bearer), and the
session's requests to the intake carry it; tell the session to run `fetch_reports.py --new` before it works on
a fix.

The table on the site covers most questions. For the rest, SQL on the private database (from
`tools/log-intake`). What fails, grouped by game and by why, the most frequent first:

```bash
npx wrangler d1 execute playtendoh-reports --remote --command \
  "SELECT side, title_id, name, emulator, result, substr(error, 1, 100) AS why, COUNT(*) AS times, COUNT(DISTINCT coalesce(net, install)) AS consoles,
   datetime(MAX(received), 'unixepoch') AS last FROM reports WHERE result != 'ended' GROUP BY side, title_id, result, why ORDER BY times DESC LIMIT 50"
```

A game's latest crash, with the boot log and the emulator's own logs (`emulator_logs`: Cemu's,
Azahar's, Eden's, Lichii's, Porpoise's or a system program's, as JSON):

```bash
npx wrangler d1 execute playtendoh-reports --remote --json --command \
  "SELECT received, app, commit_id, emulator, firmware, model, error, log, emulator_logs FROM reports
   WHERE title_id = '0100f2c0115b6000' AND result = 'crashed' ORDER BY received DESC LIMIT 1"
```

Everything from one release, to see what it broke: `... WHERE app = '6.0.0' ...`.

## Cost

Free up to Cloudflare's free plan's limits: 100,000 requests a day, 5 GB of D1 (a report is 2 to 40 KB with
its logs, so some 200,000 reports at the most) and 5 million D1 rows read a day. The table, made every hour, reads
every row once: 24 reads of every row a day, under the limit up to about 200,000 reports; a request for it reads a
row or two. The day's limits (`DAILY_REPORTS`, `DAILY_LOG_BYTES`) keep a flood of reports from filling the 5 GB: 25 MB
of logs a day is 4.5 GB in 180 days. Past those limits, Workers Paid is 5 USD a month.

## Tests

`node test.mjs` (also run by `tools/tests/test-reports.sh`, which gives it a report the app's own code
wrote): what is taken and turned away, the second scrub, that the published table has no install ID
and no log and counts networks, and the Worker itself answering as the app expects (201, 400, 403, 413, 415, 429),
its daily limits and the hourly table, over SQLite made from `schema.sql` (`node:sqlite`: Node 22.13 or newer,
skipped on older).
