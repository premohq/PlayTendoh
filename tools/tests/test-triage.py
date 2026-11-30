#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/triage's extract.py, signatures.py and triage.py on reports made here, as fetch_reports.py keeps
# them: each report's facts (a crash's signal and addresses, a Switch game's loader status, a closed game's
# [hang] dumps as a hang), the facts cached and read again only when FACTS_VERSION moves, the real catalog
# well formed and a bad one refused, the first signature that fits winning, a fix in a build found by the
# versions when git can't tell (a regression) and a fix in a later build said as such, a summary with rates
# against another build and the words for players, a CSV of the problem reports, and nothing in what triage
# writes that names a console. Prints PASS lines; exits 1 on a failure.

import contextlib
import gzip
import io
import json
import os
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools", "triage"))
import extract  # noqa: E402
import signatures  # noqa: E402
import triage  # noqa: E402

failures = 0
CONSOLES = ["c0nsole0aaaa", "c0nsole1bbbb", "c0nsole2cccc", "c0nsole3dddd"]


def check(ok, what):
    global failures
    print(f"{'PASS' if ok else 'FAIL'}  {what}")
    failures += 0 if ok else 1


def report(i, result, side="wiiu", app="6.0.0", console=0, error=None, log="", logs=(), title="0005000010101d00", name="A Wii U Game"):
    return {"id": i, "received": 1764000000 + i * 60, "console": CONSOLES[console], "app": app, "commit": "",
            "side": side, "emulator": {"wiiu": "cemu", "switch": "eden", "3ds": "azahar"}.get(side, side), "titleId": title,
            "name": name, "result": result, "error": error, "seconds": 600 if result == "ended" else None,
            "firmware": "9.60", "model": "pro", "jit": True, "hen": True, "settings": {"wiiuResolution": 2},
            "log": log, "logs": [{"file": f, "text": t} for f, t in logs]}


def reports():
    crash_log = "[main] Playtendoh 6.0.0\n[crash] signal 11 at 0x1c8 (Cemu's handler)\n[crash] PS5: rip 0x8c40ab12, rsp 0x7ffd10, handler at 0x8c000000\n"
    hang_log = "[main] Playtendoh 6.0.0\n[hang] the GPU thread did not answer for 10 s\n"
    loader = "Loader status 28. Check this ROM, its keys and firmware; see stderr.log."
    rs = []
    # 6.0.0: three crashes on two consoles, one in a game a fix covers; a Switch game whose keys are too old on two
    # consoles; a hang; a no-start nothing catalogues; and games that ended
    rs.append(report(1, "crashed", console=0, error="Cemu crashed", log=crash_log))
    rs.append(report(2, "crashed", console=1, error="Cemu crashed", log=crash_log))
    rs.append(report(3, "crashed", console=2, error="Cemu crashed", log="[main] Playtendoh 6.0.0\n", title="0005000010199900", name="Fixed Game",
                     logs=[("log.txt", "Error: assertion failed in GX2 0x1234")]))
    rs.append(report(4, "failed", side="switch", console=1, error=loader, title="010015100b514000", name="A Switch Game"))
    rs.append(report(5, "failed", side="switch", console=3, error=loader, title="010015100b514000", name="A Switch Game"))
    rs.append(report(6, "closed", console=0, log=hang_log))
    rs.append(report(7, "failed", side="3ds", console=2, error="The game's file cannot be read", title="0004000000055d00", name="A 3DS Game"))
    for i in range(8, 14):
        rs.append(report(i, "ended", console=i % 4))
    # 5.1.0: fewer crashes, for the comparison
    rs.append(report(20, "crashed", app="5.1.0", console=0, error="Cemu crashed", log=crash_log))
    for i in range(21, 30):
        rs.append(report(i, "ended", app="5.1.0", console=i % 4))
    return rs


@contextlib.contextmanager
def quiet():
    out = io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
        yield out


def main():
    with tempfile.TemporaryDirectory() as work:
        folder = os.path.join(work, "reports")
        os.makedirs(folder)
        for r in reports():
            name = os.path.join(folder, f"{r['id']:08d}.json" + (".gz" if r["id"] % 2 else ""))
            data = json.dumps(r).encode()
            if name.endswith(".gz"):
                with gzip.open(name, "wb") as f:
                    f.write(data)
            else:
                with open(name, "wb") as f:
                    f.write(data)
        cache = os.path.join(work, "facts.json")

        # extract
        facts, read = extract.update(folder, cache)
        by = {f["id"]: f for f in facts}
        check(len(facts) == 23 and read == 23, "extract: every report read, .json and .json.gz")
        check(by[1]["outcome"] == "crash" and by[1]["signal"] == "11" and by[1]["fault"] == "0x1c8" and by[1]["rip"] == "0x8c40ab12",
              "a crash: its signal, fault address and rip from the [crash] lines")
        check(by[4]["outcome"] == "no-start" and by[4]["loader"] == "28", "a Switch game that did not start: its loader status")
        check(by[6]["outcome"] == "hang" and by[6]["telling"] == ["[hang] the GPU thread did not answer for 10 s"] and by[8]["outcome"] == "ok",
              "closed with [hang] dumps is a hang, its dump the telling line; ended is ok")
        check(by[3]["fatal"].startswith("log.txt: Error: assertion failed") and "0x…" in by[3]["shape"] and by[3]["key"] == "r3",
              "the first fatal line, with its file; the shape without its address; the report's key")
        _, read = extract.update(folder, cache)
        check(read == 0, "the cache: nothing read again")
        with open(cache) as f:
            kept = json.load(f)
        kept["version"] = extract.FACTS_VERSION - 1
        with open(cache, "w") as f:
            json.dump(kept, f)
        _, read = extract.update(folder, cache)
        check(read == 23, "FACTS_VERSION moved: every report read again")

        # the catalog
        real = signatures.load()
        check(not signatures.check(real), "the real catalog is well formed (signatures.py --check)")
        bad = [{"id": "x", "title": "", "match": [{"nothing": "("}], "status": "tester-side", "fixes": [{"scope": "most"}]}]
        problems = signatures.check(bad)
        check(len(problems) >= 5, f"a bad catalog refused, in {len(problems)} lines")
        check(signatures.match(real, by[4])["id"] == "N-NX-KEYS-TOO-OLD", "Loader status 28 on the Switch: the keys are too old")
        check(signatures.match(real, by[1])["id"] == "C-SIGNAL" and signatures.match(real, by[3])["id"] == "C-CRASH",
              "crashes fall to the generic shapes, a signal's first")
        check(signatures.match(real, by[8]) is None, "a game that ended matches nothing")

        # a catalog with a fix: in 6.0.0 for one game, and one in 6.0.1 for another
        catalog = os.path.join(work, "signatures.json")
        mine = [
            {"id": "C-GX2-ASSERT", "title": "A GX2 assertion", "match": [{"outcome": "^crash$", "fatal": "GX2"}], "status": "fixed",
             "fixes": [{"build": "6.0.0", "commit": "", "scope": "full", "what": "the GX2 call checked"}], "tell_testers": None},
            {"id": "C-WIIU-SIGNAL", "title": "Cemu's crash at 0x1c8", "match": [{"outcome": "^crash$", "side": "^wiiu$", "fault": "^0x1c8$"}],
             "status": "fixed", "fixes": [{"build": "6.0.1", "commit": "", "scope": "full", "what": "later"}], "tell_testers": None},
        ] + real
        with open(catalog, "w") as f:
            json.dump({"signatures": mine}, f)
        out = os.path.join(work, "out")
        with quiet() as said:
            code = triage.main(["--build", "6.0.0", "--compare", "5.1.0", "--csv", "--reports", folder, "--cache", cache,
                                "--catalog", catalog, "--out", out])
        md = open(os.path.join(out, "6.0.0-vs-5.1.0.md")).read()
        check(code == 0 and "13 reports (game starts) from 4 consoles" in md, "triage: the build's reports and consoles")
        check("| crash | 3 | 3 | 23.1 |" in md and "| 10.0 |" in md, "totals per 100 starts, against the other build")
        check("C-GX2-ASSERT" in md and "REGRESSION? 1" in md, "a fix in 6.0.0 with a report in 6.0.0: a possible regression (by the versions)")
        check("C-WIIU-SIGNAL" in md and "fixed in 6.0.1" in md, "a fix in a later build: fixed in 6.0.1")
        check("Your Switch keys are older" in md and "2 reports, 2 consoles" in md, "the players' side, with the words to give them")
        check("### N-NO-START" in md and "A 3DS Game (`0004000000055d00`): 1 reports, 1 consoles" in md and "`The game's file cannot be read`" in md,
              "a shape split by game and line, with its telling line")
        check("## Unmatched" in md and "Without N-NX-KEYS-TOO-OLD" in md, "the unmatched part, and the rate without the group that rose most")
        rows = open(os.path.join(out, "6.0.0-vs-5.1.0.csv")).read().splitlines()
        check(len(rows) == 1 + 7 and rows[0].startswith("key,received"), "a CSV row for each crash, hang and no-start")

        # privacy
        written = md + "\n".join(rows)
        check(not any(c in written for c in CONSOLES), "no console hash in the summary or the CSV")
        with quiet() as said:
            code = triage.main(["--privacy", "--no-extract", "--cache", cache, "--out", out])
        check(code == 0 and "0 console hashes, 0 runs" in said.getvalue(), "--privacy: nothing found, counts only")
        with open(os.path.join(out, "leak.txt"), "w") as f:
            f.write(f"seen on {CONSOLES[2]}, install 0123456789abcdef0123456789abcdef\n")
        with quiet() as said:
            code = triage.main(["--privacy", "--no-extract", "--cache", cache, "--out", out])
        check(code == 1 and "1 console hashes, 1 runs" in said.getvalue() and CONSOLES[2] not in said.getvalue(),
              "--privacy: a console's hash and an install ID found, and not printed")

        with quiet() as said:
            code = triage.main(["--build", "6.0.0", "--game", "a switch game", "--no-extract", "--cache", cache, "--catalog", catalog, "--out", out])
        check(code == 0 and os.path.exists(os.path.join(out, "6.0.0-a_switch_game.md")), "--game: one game's reports, by part of its name")
        with quiet() as said:
            code = triage.main(["--build", "9.9.9", "--no-extract", "--cache", cache, "--out", out])
        check(code == 1 and "no reports for 9.9.9" in said.getvalue(), "a build with no reports says so")

    print("triage: all passed" if not failures else "triage: FAILED")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
