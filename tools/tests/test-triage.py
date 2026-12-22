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
import symbols  # noqa: E402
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
    crash_log = "[main] Playtendeux 6.0.0\n[crash] signal 11 at 0x1c8 (Cemu's handler)\n[crash] PS5: rip 0x8c40ab12, rsp 0x7ffd10, handler at 0x8c000000\n"
    hang_log = "[main] Playtendeux 6.0.0\n[hang] the GPU thread did not answer for 10 s\n"
    loader = "Loader status 28. Check this ROM, its keys and firmware; see stderr.log."
    rs = []
    # 6.0.0: three crashes on two consoles, one in a game a fix covers; a Switch game whose keys are too old on two
    # consoles; a hang; a no-start nothing catalogues; and games that ended
    rs.append(report(1, "crashed", console=0, error="Cemu crashed", log=crash_log))
    rs.append(report(2, "crashed", console=1, error="Cemu crashed", log=crash_log))
    rs.append(report(3, "crashed", console=2, error="Cemu crashed", log="[main] Playtendeux 6.0.0\n", title="0005000010199900", name="Fixed Game",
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

        # symbols: a build's map from an nm listing, and the crashes and hangs named from it
        listing = os.path.join(work, "nm.txt")
        with open(listing, "w") as f:
            f.write("0000000000001000 0000000000000100 T main\n"
                    "0000000000002000 0000000000000200 t (anonymous namespace)::Handler(int, __siginfo*, void*) [clone .llvm.123]\n"
                    "0000000000003000 0000000000000300 t handlerDumpingSignal(int, __siginfo*, void*)\n"
                    "0000000000003800 0000000000000010 b a_variable\n"
                    "0000000000004000 0000000000000100 t PS5Cemu_HangSignal\n"
                    "0000000000005000 0000000000000400 T Latte::DrawIndexed(unsigned int)\n"
                    "0000000000006000 0000000000000200 T GX2::SetShader(void*)\n"
                    "0000000000007000 0000000000000100 T OSSched::Run()\n")
        maps = os.path.join(work, "symbols")
        with quiet() as said:
            code = symbols.main(["--folder", maps, "make", "6.0.0", "--nm", listing])
        found = symbols.load("6.0.0", folder=maps)
        check(code == 0 and found and sorted(found.header["handlers"]) == ["cemu", "hang", "port"] and found.header["symbols"] == 7,
              "symbols: a map from an nm listing, its code only, every handler found (GNU nm's [clone] suffix too)")
        check(found.name(0x80005010, found.offset(0x80002000, "port")) == "Latte::DrawIndexed(unsigned int)" and
              found.name(0x80009999, found.offset(0x80002000, "port")) is None and
              found.name(0x80006300, found.offset(0x80002000, "port")) is None,
              "an address named through the handler's offset; past the code, or past a function's end, not named")
        named_reports = os.path.join(work, "named")
        os.makedirs(named_reports)
        port_crash = ("[crash] signal 11 at 0x10 (Playtendeux's own handler: Cemu does not run in this session)\n"
                      "[crash] PS5: rip 0x80005010, rsp 0x7ff0, handler at 0x80002000\n"
                      "[crash] PS5: code addresses on the stack (64 bytes): 80006010 80005020 80009999\n")
        hang = ("[hang] the picture stopped: where Cemu's GPU thread and emulated CPU cores are; handler at 0xa0004000\n"
                "[hang] LatteThread: rip 0xa0005100, code on the stack: a0005100\n"
                "[hang] OSSched[core=1]: rip 0xa0007010, code on the stack: a0007010\n")
        for r in [report(40, "crashed", console=0, error="Cemu crashed", log=port_crash),
                  report(41, "crashed", console=1, error="Cemu crashed", logs=[("log.txt", "PS5: fault address 0x0, handler at 0x90003000\nPS5: rip 0x90006050, rsp 0x1")]),
                  report(42, "closed", console=2, log=hang),
                  report(43, "crashed", side="switch", console=3, error="Eden crashed", log=port_crash)]:
            with open(os.path.join(named_reports, f"{r['id']:08d}.json"), "w") as f:
                json.dump(r, f)
        nfacts, _ = extract.update(named_reports, os.path.join(work, "named.json"))
        nby = {f["id"]: f for f in nfacts}
        check(nby[40]["handler"] == "0x80002000" and nby[40]["handler_kind"] == "port" and nby[40]["stack"][0] == "0x80006010" and
              nby[41]["handler_kind"] == "cemu" and nby[41]["rip"] == "0x90006050" and
              nby[42]["handler_kind"] == "hang" and nby[42]["threads"] == [["LatteThread", "0xa0005100"], ["OSSched[core=1]", "0xa0007010"]],
              "extract: each handler and its kind, Cemu's lines from its own log, the stack and the hung threads")
        n40, n41, n42, n43 = (triage.name(nby[i], maps) for i in (40, 41, 42, 43))
        check(n40["func"] == "Latte::DrawIndexed" and n40["stack_funcs"] == "GX2::SetShader < Latte::DrawIndexed" and
              n40["shape"] == "in Latte::DrawIndexed", "a crash in Playtendeux's handler: its function, its stack's, its shape")
        check(n41["func"] == "GX2::SetShader", "a crash in Cemu's handler, from Cemu's own log")
        check(n42["func"] == "Latte::DrawIndexed" and n42["threads_named"] == "LatteThread: Latte::DrawIndexed; OSSched[core=1]: OSSched::Run",
              "a hang: each thread's function")
        check(not n43.get("func"), "a Switch game's crash is its own program's: not named from the eboot's map")
        sig_func = os.path.join(work, "func.json")
        with open(sig_func, "w") as f:
            json.dump({"signatures": [{"id": "C-GX2-SHADER", "title": "In GX2::SetShader", "match": [{"func": "^GX2::SetShader$"}],
                                       "status": "open", "fixes": []}] + real}, f)
        nout = os.path.join(work, "named-out")
        with quiet() as said:
            code = triage.main(["--build", "6.0.0", "--csv", "--reports", named_reports, "--cache", os.path.join(work, "named.json"),
                                "--catalog", sig_func, "--symbols", maps, "--out", nout])
        nmd = open(os.path.join(nout, "6.0.0.md")).read()
        ncsv = open(os.path.join(nout, "6.0.0.csv")).read()
        check(code == 0 and "Symbols: 3 of 4 crashes and hangs named" in nmd and "C-GX2-SHADER" in nmd and "`in Latte::DrawIndexed`" in nmd,
              "triage: crashes named, a signature on a function, the shapes split by function")
        check("Latte::DrawIndexed" in ncsv.splitlines()[1] and ",function," in ncsv.splitlines()[0], "the CSV's function column")

    print("triage: all passed" if not failures else "triage: FAILED")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
