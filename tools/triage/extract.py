#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Each report fetch_reports.py kept, read once into a record of facts, for triage.py and the signatures to
match on (docs/CRASH-TRIAGE.md, its section 3's extract). Standard library only.

    python3 -B tools/triage/extract.py [--reports build/triage/reports] [--cache build/triage/facts.json]

The facts are cached by report id with FACTS_VERSION: bump it whenever what is read here changes, and every
report is read again. A report's console (a hash of its install ID) is kept in the cache to count consoles,
and never written anywhere else.
"""

import argparse
import glob
import gzip
import json
import os
import re
import sys

FACTS_VERSION = 1
REPO_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DEFAULT_REPORTS = os.path.join(REPO_ROOT, "build", "triage", "reports")
DEFAULT_CACHE = os.path.join(REPO_ROOT, "build", "triage", "facts.json")

# a report's result, as the guide names outcomes: left from its menu, did not start, crashed, closed under it
OUTCOMES = {"ended": "ok", "failed": "no-start", "crashed": "crash", "closed": "killed"}
# a line that says something went wrong, in Playtendoh's log or an emulator's (its first, as the place to look)
FATAL = re.compile(r"\b(fatal|panic|assert(ion)?( failed)?|abort(ed)?|unreachable|unhandled|out of memory|device lost|"
                   r"exception|segmentation fault|guest write waited|could not|cannot|failed)\b", re.I)
CRASH = re.compile(r"^\[crash\]\s*(.*)$")
SIGNAL = re.compile(r"\bsignal (\d+) at (0x[0-9a-f]+)", re.I)
RIP = re.compile(r"\brip (0x[0-9a-f]+)", re.I)
HANG = re.compile(r"^\[hang\]", re.M)
LOADER = re.compile(r"\bLoader status (\d+)\b")


def shape_text(text):
    """A line with what changes from one report to the next taken out (numbers, addresses, paths, names in
    quotes), so the same failure reads the same on every console."""
    text = re.sub(r"0x[0-9a-f]+", "0x…", text, flags=re.I)
    text = re.sub(r"<path>/\S+|/[\w.~-]+(?:/[\w.~ -]+)+", "<path>", text)
    text = re.sub(r"\"[^\"]{1,80}\"|'[^']{1,80}'", "\"…\"", text)
    text = re.sub(r"\b\d+(\.\d+)*\b", "N", text)
    return re.sub(r"\s+", " ", text).strip()[:160]


def log_lines(report):
    """(file, line) for Playtendoh's own log, then each emulator log the report carries."""
    for line in (report.get("log") or "").splitlines():
        yield "boot.log", line
    for log in report.get("logs") or []:
        if isinstance(log, dict):
            for line in (log.get("text") or "").splitlines():
                yield str(log.get("file") or "log"), line


def extract(report):
    """The facts of one report: what the signatures match on, and the lines worth reading."""
    error = (report.get("error") or "").strip()
    crash, hangs, fatal = [], [], []
    signal = fault = rip = ""
    hang = False
    for file, line in log_lines(report):
        line = line.rstrip()
        if not line:
            continue
        m = CRASH.match(line)
        if m:
            crash.append(m.group(1))
            if not signal and (s := SIGNAL.search(line)):
                signal, fault = s.group(1), s.group(2)
            if not rip and (r := RIP.search(line)):
                rip = r.group(1)
            continue
        if HANG.match(line):
            hang = True
            if len(hangs) < 3:
                hangs.append(line.strip()[:200])
            continue
        if len(fatal) < 3 and FATAL.search(line):
            fatal.append(f"{file}: {line.strip()[:200]}")
    loader = LOADER.search(error) or LOADER.search(" ".join(fatal))
    telling = ([f"[crash] {c}" for c in crash[:3]] or hangs[:3] or fatal[:3] or ([error] if error else []))[:3]
    outcome = OUTCOMES.get(report.get("result"), report.get("result") or "unknown")
    if outcome == "killed" and hang:
        outcome = "hang"  # closed after the frame stopped: the [hang] dumps say so
    first = crash[0] if crash else hangs[0] if hangs else fatal[0] if fatal else error
    return {
        "id": report.get("id"), "key": f"r{report.get('id')}", "received": report.get("received"),
        "console": report.get("console"),  # counted, never written out
        "app": report.get("app") or "", "commit": report.get("commit") or "",
        "side": report.get("side") or "", "emulator": report.get("emulator") or "",
        "game": (report.get("titleId") or "").lower(), "name": report.get("name") or "",
        "result": report.get("result") or "", "outcome": outcome, "seconds": report.get("seconds"),
        "error": error[:300], "loader": loader.group(1) if loader else "",
        "signal": signal, "fault": fault, "rip": rip, "hang": hang,
        "crash": " | ".join(crash[:3])[:400], "fatal": " | ".join(fatal)[:600],
        "firmware": report.get("firmware") or "", "model": report.get("model") or "",
        "jit": bool(report.get("jit")), "hen": bool(report.get("hen")),
        "settings": json.dumps(report.get("settings") or {}, sort_keys=True)[:400],
        "shape": shape_text(first or outcome), "telling": telling,
    }


def read_report(path):
    opener = gzip.open if path.endswith(".gz") else open
    with opener(path, "rt", encoding="utf-8") as file:
        return json.load(file)


def report_files(folder):
    return sorted(glob.glob(os.path.join(folder, "*.json")) + glob.glob(os.path.join(folder, "*.json.gz")))


def update(reports=DEFAULT_REPORTS, cache=DEFAULT_CACHE):
    """Every report's facts, reading only the reports the cache lacks (all of them when FACTS_VERSION moved)."""
    stored = {}
    try:
        with open(cache, encoding="utf-8") as file:
            kept = json.load(file)
        if kept.get("version") == FACTS_VERSION:
            stored = kept.get("facts", {})
    except (OSError, ValueError):
        pass
    facts, read = {}, 0
    for path in report_files(reports):
        name = os.path.basename(path).split(".")[0]
        if name in ("state", "index"):
            continue
        if name in stored:
            facts[name] = stored[name]
            continue
        try:
            facts[name] = extract(read_report(path))
            read += 1
        except (OSError, ValueError, KeyError) as error:
            print(f"extract: {os.path.basename(path)} could not be read: {error}", file=sys.stderr)
    os.makedirs(os.path.dirname(cache) or ".", exist_ok=True)
    staged = cache + ".new"
    with open(staged, "w", encoding="utf-8") as file:
        json.dump({"version": FACTS_VERSION, "facts": facts}, file, ensure_ascii=False)
    os.replace(staged, cache)
    return list(facts.values()), read


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--reports", default=DEFAULT_REPORTS, help="the folder fetch_reports.py fills")
    parser.add_argument("--cache", default=DEFAULT_CACHE, help="where the facts are kept")
    args = parser.parse_args(argv)
    facts, read = update(args.reports, args.cache)
    print(f"extract: {len(facts)} reports' facts ({read} read now, FACTS_VERSION {FACTS_VERSION}) in {os.path.relpath(args.cache)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
