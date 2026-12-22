#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""One build's reports, grouped by cause: what breaks and how often, what is new against another build,
whether the fixes worked, and what is on the players' side (docs/CRASH-TRIAGE.md, sections 4 and 5).
Standard library only.

    python3 -B tools/triage/triage.py --build 6.0.0
    python3 -B tools/triage/triage.py --build 6.0.0 --compare 5.1.0 --csv
    python3 -B tools/triage/triage.py --build 6.0.0 --game 0100f2c0115b6000
    python3 -B tools/triage/triage.py --privacy

--build is an app version (6.0.0) or the first characters of a commit (76f7fd0); all is every report. It
reads the reports fetch_reports.py kept (their facts through extract.py, unless --no-extract), applies the
catalog (signatures.json, the first match wins), and writes build/triage/out/<build>[-vs-<other>].md, and
with --csv a row for each crash, hang and no-start. A report is one game started, so rates are per 100 of
them. Consoles are counted, never written; a report is named by its key (r<id>).

A fix is in a report's build when its commit is an ancestor of the build's commit (git merge-base); when git
can't tell (a shallow checkout, a commit it lacks), the app versions are compared instead. A report that
still matches a signature whose fix its build has is a possible regression: check it (the guide's 5c)
before reopening anything.
"""

import argparse
import csv
import datetime
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import extract  # noqa: E402 (tools/triage)
import signatures as catalog  # noqa: E402
import symbols  # noqa: E402

REPO_ROOT = extract.REPO_ROOT
DEFAULT_OUT = os.path.join(REPO_ROOT, "build", "triage", "out")
PROBLEMS = ("crash", "hang", "no-start")
OUTCOMES = ("ok", "killed", "crash", "hang", "no-start")


# -- builds and fixes -------------------------------------------------------------------------------------

def version(text):
    """6.0.0 (or 6.0.0-debug, 6.0.0c) as a tuple to compare, or None."""
    m = re.match(r"^v?(\d+)\.(\d+)\.(\d+)", text or "")
    return tuple(int(x) for x in m.groups()) if m else None


def in_build(facts, build):
    if build == "all":
        return True
    if facts.get("app") == build or (version(build) and version(facts.get("app")) == version(build) and "." in build):
        return True
    return bool(re.fullmatch(r"[0-9a-f]{4,40}", build)) and (facts.get("commit") or "").startswith(build)


_ancestry = {}


def has_commit(fix_commit, report_commit):
    """True when fix_commit is in report_commit's history, False when not, None when git can't tell."""
    if not fix_commit or not report_commit:
        return None
    key = (fix_commit, report_commit)
    if key not in _ancestry:
        try:
            done = subprocess.run(["git", "-C", REPO_ROOT, "merge-base", "--is-ancestor", fix_commit, report_commit],
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=20)
            _ancestry[key] = True if done.returncode == 0 else False if done.returncode == 1 else None
        except (OSError, subprocess.TimeoutExpired):
            _ancestry[key] = None
    return _ancestry[key]


def fix_in(fix, facts):
    """Whether a report's build has a fix: by the commits, else by the versions; None when neither says."""
    known = has_commit(fix.get("commit"), facts.get("commit"))
    if known is not None:
        return known
    fixed, ran = version(fix.get("build")), version(facts.get("app"))
    if fixed and ran:
        return ran >= fixed
    return None


def fix_state(sig, facts):
    """For one report: regression, partial, not-covered, other-games, later (its build lacks the fix) or unknown."""
    states = []
    for fix in sig.get("fixes") or []:
        has = fix_in(fix, facts)
        if has is None:
            states.append(("unknown", fix))
        elif not has:
            states.append(("later", fix))
        elif fix.get("not_if") and catalog.fits(fix["not_if"], facts):
            states.append(("not-covered", fix))
        elif fix.get("scope") == "per-game" and facts.get("game") not in [g.lower() for g in fix.get("games") or []]:
            states.append(("other-games", fix))
        elif fix.get("scope") == "partial":
            states.append(("partial", fix))
        else:
            states.append(("regression", fix))
    order = ("regression", "partial", "not-covered", "other-games", "unknown", "later")
    return min(states, key=lambda s: order.index(s[0])) if states else (None, None)


def group_status(sig, reports):
    if sig is None:
        return "unmatched"
    if sig.get("status") in ("shape", "tester-side", "upstream") or not sig.get("fixes"):
        return sig.get("status", "open")
    counts, fixes = {}, {}
    for facts in reports:
        state, fix = fix_state(sig, facts)
        counts[state] = counts.get(state, 0) + 1
        fixes.setdefault(state, fix)

    def named(fix):
        return f"{fix.get('build')}" + (f" {fix['commit'][:9]}" if fix.get("commit") else "")

    parts = []
    if counts.get("regression"):
        parts.append(f"REGRESSION? {counts['regression']}")
    if counts.get("partial"):
        parts.append(f"partial fix in {named(fixes['partial'])}: {counts['partial']}")
    if counts.get("not-covered"):
        parts.append(f"not covered by {named(fixes['not-covered'])}: {counts['not-covered']}")
    if counts.get("other-games"):
        parts.append(f"per-game fixes for other games only: {counts['other-games']}")
    if counts.get("later"):
        parts.append(f"fixed in {named(fixes['later'])}")
    if counts.get("unknown"):
        parts.append(f"fix {named(fixes['unknown'])}: can't tell for {counts['unknown']}")
    return "; ".join(parts) or sig.get("status", "open")


# -- names, from a build's map ---------------------------------------------------------------------------

# the emulators whose games crash in programs of their own, with their own crash reports: no eboot map for them
OWN_PROGRAMS = ("eden", "eglantine", "porpoise")


def name(facts, folder):
    """The facts with the functions a crash or hang was in, when symbols.py has a map of the report's build:
    func, stack_funcs and threads_named, and the shape "in FUNCTION". Unchanged otherwise."""
    if facts.get("emulator") in OWN_PROGRAMS or not facts.get("handler"):
        return facts
    found = symbols.load(facts.get("app") or "", folder=folder) if facts.get("app") else None
    for size in (40, 12, 9, 7):
        if found or not facts.get("commit"):
            break
        found = symbols.load(facts["commit"][:size], folder=folder)
    if not found:
        return facts
    offset = found.offset(int(facts["handler"], 16), facts.get("handler_kind") or "cemu")
    look = lambda a: found.name(int(a, 16), offset) if a else None
    named = dict(facts)
    func = look(facts.get("rip"))
    stack = []
    for address in facts.get("stack") or []:
        f = look(address)
        if f and symbols.short(f) not in stack:
            stack.append(symbols.short(f))
    threads = [(t, look(rip)) for t, rip in facts.get("threads") or []]
    if not func and threads:
        func = next((f for _, f in threads if f), None)
    named["func"] = symbols.short(func) if func else ""
    named["stack_funcs"] = " < ".join(stack[:3])
    named["threads_named"] = "; ".join(f"{t}: {symbols.short(f) if f else 'not in the eboot'}" for t, f in threads)
    named["symbols"] = True
    if func:
        named["shape"] = f"in {named['func']}"
        where = f"in {named['func']}" + (f" < {named['stack_funcs']}" if named["stack_funcs"] else "")
        named["telling"] = [where] + [line for line in facts.get("telling", []) if line != where][:2]
    return named


# -- the summary ------------------------------------------------------------------------------------------

def consoles(reports):
    return len({r.get("console") for r in reports if r.get("console")})


def when(seconds):
    if not seconds:
        return "?"
    return datetime.datetime.fromtimestamp(int(seconds), datetime.timezone.utc).strftime("%Y-%m-%d %H:%M UTC")


def rate(n, starts):
    return f"{100.0 * n / starts:.1f}" if starts else "-"


def groups_of(reports, signatures):
    groups = {}
    for facts in reports:
        sig = catalog.match(signatures, facts)
        groups.setdefault(sig["id"] if sig else None, (sig, []))[1].append(facts)
    return groups


def summarize(build, reports, signatures, compare=None, other=None):
    lines = []
    title = f"Triage: {build}" + (f" against {compare}" if compare else "")
    lines += [f"# {title}", ""]
    starts = len(reports)
    received = [r.get("received") or 0 for r in reports]
    troubles = [r for r in reports if r.get("outcome") in ("crash", "hang")]
    named = sum(1 for r in troubles if r.get("func"))
    lines.append(f"{starts} reports (game starts) from {consoles(reports)} consoles, received "
                 f"{when(min(received)) if received else '?'} to {when(max(received)) if received else '?'}. "
                 + (f"Symbols: {named} of {len(troubles)} crashes and hangs named from the build's map (symbols.py)."
                    if named else "No symbols: symbols.py make BUILD ELF names the crashes, or tools/symbolize-crash.py one at a time."))
    lines.append("")

    # (a) totals
    lines += ["## Totals", "", "| Outcome | Reports | Consoles | Per 100 starts |" + (f" {compare} per 100 |" if compare else ""),
              "|---|---|---|---|" + ("---|" if compare else "")]
    for outcome in OUTCOMES:
        mine = [r for r in reports if r.get("outcome") == outcome]
        row = f"| {outcome} | {len(mine)} | {consoles(mine)} | {rate(len(mine), starts)} |"
        if compare:
            theirs = [r for r in other if r.get("outcome") == outcome]
            row += f" {rate(len(theirs), len(other))} |"
        lines.append(row)
    lines.append("")

    # (b) groups
    groups = groups_of(reports, signatures)
    other_groups = groups_of(other, signatures) if compare else {}
    ranked = sorted(((sid, sig, rs) for sid, (sig, rs) in groups.items() if sid is not None and any(r["outcome"] in PROBLEMS for r in rs)),
                    key=lambda g: -len(g[2]))
    lines += ["## Groups, the most reports first", "",
              "| Signature | Reports | Consoles | Games | Status |" + (f" {compare} per 100 | {build} per 100 |" if compare else ""),
              "|---|---|---|---|---|" + ("---|---|" if compare else "")]
    for sid, sig, rs in ranked:
        row = f"| {sid}: {sig.get('title', '')} | {len(rs)} | {consoles(rs)} | {len({r.get('game') for r in rs})} | {group_status(sig, rs)} |"
        if compare:
            theirs = other_groups.get(sid, (None, []))[1]
            row += f" {rate(len(theirs), len(other))} | {rate(len(rs), starts)} |"
        lines.append(row)
    if not ranked:
        lines.append("| (none) | | | | |")
    lines.append("")

    # (c) regressions
    lines += ["## Possible regressions", ""]
    found = False
    for sid, sig, rs in ranked:
        hits = [r for r in rs if fix_state(sig, r)[0] == "regression"]
        if hits:
            found = True
            fix = fix_state(sig, hits[0])[1]
            lines.append(f"- **{sid}**: {len(hits)} reports from {consoles(hits)} consoles in builds with its fix "
                         f"({fix.get('build')}{' ' + fix['commit'][:9] if fix.get('commit') else ''}: {fix.get('what', '')}). "
                         f"Check before reopening: the build really has the commit, the fix applies to the game and "
                         f"its settings, and it is the same failure. Reports: {', '.join(r['key'] for r in hits[:8])}")
    if not found:
        lines.append("None: no report matches a signature whose fix its build has.")
    lines.append("")

    # tester-side, with the words to give
    tester = [(sid, sig, rs) for sid, sig, rs in ranked if sig.get("status") == "tester-side"]
    if tester:
        lines += ["## On the players' side", "", "The owner decides whether to post these words.", ""]
        for sid, sig, rs in tester:
            lines.append(f"- **{sid}** ({len(rs)} reports, {consoles(rs)} consoles): \"{sig.get('tell_testers')}\"")
        lines.append("")

    # shapes split by game and line, a sub-key on several consoles being a new signature's candidate
    shapes = [(sid, sig, rs) for sid, sig, rs in ranked if sig.get("status") == "shape"]
    if shapes:
        lines += ["## Shapes, split", "", "A line on several consoles is a candidate for a signature of its own; one console alone is more often its setup.", ""]
        for sid, sig, rs in shapes:
            lines.append(f"### {sid}")
            lines.append("")
            subs = {}
            for r in rs:
                subs.setdefault((r.get("game"), r.get("name"), r.get("shape")), []).append(r)
            for (game, name, shape), sub in sorted(subs.items(), key=lambda s: (-consoles(s[1]), -len(s[1])))[:12]:
                lines.append(f"- {name or game} (`{game}`): {len(sub)} reports, {consoles(sub)} consoles: `{shape}` "
                             f"({', '.join(r['key'] for r in sub[:4])})")
                for line in sub[0].get("telling", [])[:1]:
                    lines.append(f"  - `{line[:180]}`")
            lines.append("")

    # (d) unmatched
    unmatched = [r for r in groups.get(None, (None, []))[1] if r.get("outcome") in PROBLEMS]
    lines += ["## Unmatched", ""]
    if unmatched:
        clusters = {}
        for r in unmatched:
            clusters.setdefault((r.get("outcome"), r.get("emulator"), r.get("shape")), []).append(r)
        for (outcome, emulator, shape), rs in sorted(clusters.items(), key=lambda c: (-consoles(c[1]), -len(c[1])))[:20]:
            lines.append(f"- **{outcome}, {emulator}**: {len(rs)} reports, {consoles(rs)} consoles, {len({r.get('game') for r in rs})} games: `{shape}`")
            for line in rs[0].get("telling", [])[:3]:
                lines.append(f"  - `{line[:180]}`")
            lines.append(f"  - reports: {', '.join(r['key'] for r in rs[:6])}")
    else:
        lines.append("None: every crash, hang and no-start matched the catalog.")
    lines.append("")

    if compare:
        problem = sum(1 for r in reports if r["outcome"] in PROBLEMS)
        theirs = sum(1 for r in other if r["outcome"] in PROBLEMS)
        rises = []
        for sid, sig, rs in ranked:
            before = len(other_groups.get(sid, (None, []))[1]) / len(other) if other else 0
            rises.append((len(rs) / starts - before if starts else 0, sid, len(rs)))
        lines += ["## Against " + compare, ""]
        lines.append(f"Crashes, hangs and no-starts: {rate(problem, starts)} per 100 starts in {build}, "
                     f"{rate(theirs, len(other))} in {compare}.")
        if rises and max(rises)[0] > 0:
            rise, sid, n = max(rises)
            lines.append(f"Without {sid}, the group that rose most: {rate(problem - n, starts - n)} per 100 starts.")
        lines.append(f"Mind the game mix (one popular game moves the total) and the counts: {starts} and {len(other)} reports.")
        lines.append("")
    return "\n".join(lines)


def write_csv(path, reports, signatures):
    with open(path, "w", encoding="utf-8", newline="") as file:
        out = csv.writer(file)
        out.writerow(["key", "received", "app", "commit", "side", "emulator", "game", "name", "outcome", "signature", "status",
                      "function", "firmware", "model", "jit", "hen", "shape"])
        for r in sorted(reports, key=lambda r: r.get("id") or 0):
            if r.get("outcome") not in PROBLEMS:
                continue
            sig = catalog.match(signatures, r)
            status = "unmatched" if sig is None else (fix_state(sig, r)[0] or sig.get("status"))
            out.writerow([r["key"], when(r.get("received")), r.get("app"), (r.get("commit") or "")[:9], r.get("side"), r.get("emulator"),
                          r.get("game"), r.get("name"), r.get("outcome"), sig["id"] if sig else "", status, r.get("func", ""),
                          r.get("firmware"), r.get("model"), r.get("jit"), r.get("hen"), r.get("shape")])


def privacy(out, facts):
    """Counts only: the console hashes and 32-hex-digit runs written in what triage made. 0 is the answer."""
    hashes = {f.get("console") for f in facts if f.get("console")}
    long_hex = re.compile(r"\b[0-9a-fA-F]{32,}\b")
    files = hits = runs = 0
    for name in sorted(os.listdir(out)) if os.path.isdir(out) else []:
        path = os.path.join(out, name)
        if not os.path.isfile(path):
            continue
        files += 1
        with open(path, encoding="utf-8", errors="replace") as file:
            content = file.read()
        hits += sum(content.count(h) for h in hashes)
        runs += len(long_hex.findall(content))
    print(f"privacy: {files} files looked at: {hits} console hashes, {runs} runs of 32 hex digits or more")
    return 1 if hits or runs else 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", help="an app version (6.0.0), a commit's first characters, or all")
    parser.add_argument("--compare", help="another build, for rates against it")
    parser.add_argument("--game", help="one game: its title ID, or part of its name")
    parser.add_argument("--csv", action="store_true", help="also a row for each crash, hang and no-start")
    parser.add_argument("--no-extract", action="store_true", help="the facts as cached, without reading new reports")
    parser.add_argument("--privacy", action="store_true", help="check what triage wrote for console hashes (counts only)")
    parser.add_argument("--reports", default=extract.DEFAULT_REPORTS)
    parser.add_argument("--cache", default=extract.DEFAULT_CACHE)
    parser.add_argument("--catalog", default=catalog.DEFAULT_CATALOG)
    parser.add_argument("--symbols", default=symbols.DEFAULT_FOLDER, help="where symbols.py keeps the builds' maps")
    parser.add_argument("--out", default=DEFAULT_OUT)
    args = parser.parse_args(argv)
    if not args.build and not args.privacy:
        parser.error("--build (or --privacy)")

    if args.no_extract:
        try:
            import json
            with open(args.cache, encoding="utf-8") as file:
                facts = list(json.load(file).get("facts", {}).values())
        except (OSError, ValueError) as error:
            print(f"triage: no facts cached in {args.cache}: {error}", file=sys.stderr)
            return 1
    else:
        facts, _ = extract.update(args.reports, args.cache)
    if args.privacy and not args.build:
        return privacy(args.out, facts)
    facts = [name(f, args.symbols) for f in facts]

    signatures = catalog.load(args.catalog)
    problems = catalog.check(signatures)
    if problems:
        print("triage: the catalog has problems (signatures.py --check):\n  " + "\n  ".join(problems), file=sys.stderr)
        return 1

    def chosen(build):
        rs = [f for f in facts if in_build(f, build)]
        if args.game:
            g = args.game.lower()
            rs = [f for f in rs if f.get("game") == g or g in (f.get("name") or "").lower()]
        return rs

    reports = chosen(args.build)
    other = chosen(args.compare) if args.compare else None
    if not reports:
        print(f"triage: no reports for {args.build}" + (f" and {args.game}" if args.game else "") +
              f" among {len(facts)} (fetch_reports.py fetches them)", file=sys.stderr)
        return 1
    os.makedirs(args.out, exist_ok=True)
    safe = lambda s: re.sub(r"[^\w.-]+", "_", s)
    base = safe(args.build) + (f"-vs-{safe(args.compare)}" if args.compare else "") + (f"-{safe(args.game)}" if args.game else "")
    md = os.path.join(args.out, base + ".md")
    with open(md, "w", encoding="utf-8", newline="\n") as file:
        file.write(summarize(args.build, reports, signatures, args.compare, other or []))
    print(f"triage: {len(reports)} reports of {args.build}, {sum(1 for r in reports if r['outcome'] in PROBLEMS)} crashes, hangs and "
          f"no-starts: {os.path.relpath(md)}")
    if args.csv:
        path = os.path.join(args.out, base + ".csv")
        write_csv(path, reports, signatures)
        print(f"triage: {os.path.relpath(path)}")
    return privacy(args.out, facts) if args.privacy else 0


if __name__ == "__main__":
    sys.exit(main())
