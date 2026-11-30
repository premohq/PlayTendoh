#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The catalog of known causes (tools/triage/signatures.json): checked, and matched against a report's facts
(docs/CRASH-TRIAGE.md, section 3). Standard library only.

    python3 -B tools/triage/signatures.py --check     the schema, the regexes, the ids, tester-side words
    python3 -B tools/triage/signatures.py --fields    what a match can name (extract.py's facts)

Order matters: the first signature that matches a report wins, so a specific one goes above the generic
shapes at the end. In a signature's match, each item is an alternative; in one, every field's regex must
match (re.search) the fact as text.
"""

import argparse
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_CATALOG = os.path.join(HERE, "signatures.json")
STATUSES = ("open", "fixed", "partly-fixed", "tester-side", "upstream", "shape")
SCOPES = ("full", "partial", "per-game")
ID = re.compile(r"^[CHN]-[A-Z0-9]+(-[A-Z0-9]+)*$")
# the facts a match can name, and what each is (extract.py)
FIELDS = {
    "outcome": "ok, no-start, crash, killed, or hang (closed with [hang] dumps in the log)",
    "result": "the report's own: ended, failed, crashed, closed",
    "side": "wiiu, 3ds, ds, switch, switch2, gamecube, wii, n64, nes...",
    "emulator": "cemu, azahar, melonds, eden, eglantine, porpoise, a libretro core...",
    "game": "the title ID, 16 hex digits in small letters",
    "name": "the game's name, as the library has it",
    "app": "Playtendeux's version (6.0.0)",
    "commit": "the commit the build was made from",
    "error": "why it failed or crashed, as the app says it",
    "loader": "N of a Switch game's \"Loader status N\" (port/eden/load_status.h)",
    "signal": "the crash's signal number",
    "fault": "the crash's fault address",
    "rip": "the crashed instruction's address",
    "crash": "the first [crash] lines, joined",
    "fatal": "the first lines of the logs that say something went wrong, each with its file",
    "hang": "True when the boot log has [hang] dumps",
    "firmware": "the PS5's firmware (11.60)",
    "model": "base, slim, pro or unknown",
    "jit": "True when the app got JIT memory",
    "hen": "True when a HEN jailbroke the app",
    "settings": "the game's settings, as JSON",
    "shape": "the first telling line with its numbers, addresses and paths taken out (in FUNCTION, with a map)",
    "func": "the function the crash was in, or the first hung thread's, when symbols.py has a map of the build",
    "stack_funcs": "the stack's first functions, innermost first, joined by <",
    "threads_named": "each hung thread and the function it is in, NAME: FUNCTION joined by ;",
}


def load(path=DEFAULT_CATALOG):
    with open(path, encoding="utf-8") as file:
        catalog = json.load(file)
    return catalog.get("signatures", [])


def check(signatures):
    """What is wrong with the catalog, one line each: empty when nothing is."""
    problems, seen = [], set()
    for i, sig in enumerate(signatures):
        where = sig.get("id") or f"signature {i + 1}"
        if not ID.match(str(sig.get("id", ""))):
            problems.append(f"{where}: its id is not C-, H- or N- and capitals (C-AUDIO-OVERRUN)")
        if sig.get("id") in seen:
            problems.append(f"{where}: the id is used twice")
        seen.add(sig.get("id"))
        if not isinstance(sig.get("title"), str) or not sig["title"].strip():
            problems.append(f"{where}: no title")
        if sig.get("status") not in STATUSES:
            problems.append(f"{where}: status {sig.get('status')!r} is not one of {', '.join(STATUSES)}")
        if sig.get("status") == "tester-side" and not (sig.get("tell_testers") or "").strip():
            problems.append(f"{where}: tester-side, but no tell_testers words for the owner to paste")
        match = sig.get("match")
        if not isinstance(match, list) or not match:
            problems.append(f"{where}: match is not a list of alternatives")
            match = []
        for alternative in match:
            if not isinstance(alternative, dict) or not alternative:
                problems.append(f"{where}: an alternative is not {{field: regex}}")
                continue
            for field, pattern in alternative.items():
                if field not in FIELDS:
                    problems.append(f"{where}: no fact named {field!r} (--fields lists them)")
                try:
                    re.compile(pattern)
                except (re.error, TypeError) as error:
                    problems.append(f"{where}: {field}'s regex does not compile: {error}")
        for fix in sig.get("fixes") or []:
            if not isinstance(fix, dict) or not fix.get("build"):
                problems.append(f"{where}: a fix without the first build that has it")
                continue
            if fix.get("scope", "full") not in SCOPES:
                problems.append(f"{where}: a fix's scope {fix.get('scope')!r} is not one of {', '.join(SCOPES)}")
            if fix.get("scope") == "per-game" and not fix.get("games"):
                problems.append(f"{where}: a per-game fix with no games")
            for field, pattern in (fix.get("not_if") or {}).items():
                if field not in FIELDS:
                    problems.append(f"{where}: a fix's not_if names no fact {field!r}")
                try:
                    re.compile(pattern)
                except (re.error, TypeError) as error:
                    problems.append(f"{where}: a fix's not_if regex for {field} does not compile: {error}")
        if sig.get("status") in ("fixed", "partly-fixed") and not sig.get("fixes"):
            problems.append(f"{where}: {sig['status']}, but no fixes recorded")
    return problems


def text(value):
    return "" if value is None else str(value)


def fits(alternative, facts):
    return all(re.search(pattern, text(facts.get(field))) for field, pattern in alternative.items())


def match(signatures, facts):
    """The first signature whose match a report's facts fit, or None."""
    for sig in signatures:
        if any(fits(alternative, facts) for alternative in sig.get("match") or []):
            return sig
    return None


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--check", action="store_true", help="check the catalog")
    parser.add_argument("--fields", action="store_true", help="list the facts a match can name")
    parser.add_argument("--catalog", default=DEFAULT_CATALOG)
    args = parser.parse_args(argv)
    if args.fields:
        width = max(len(f) for f in FIELDS)
        for field, what in FIELDS.items():
            print(f"{field:<{width}}  {what}")
    if args.check or not args.fields:
        try:
            signatures = load(args.catalog)
        except (OSError, ValueError) as error:
            print(f"signatures: {args.catalog} could not be read: {error}", file=sys.stderr)
            return 1
        problems = check(signatures)
        for problem in problems:
            print(f"signatures: {problem}", file=sys.stderr)
        if problems:
            return 1
        print(f"signatures: {len(signatures)} in the catalog, all well formed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
