#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Every emulator's settings in Settings (tools/settings-coverage.json).

Each setting an emulator has, as its own source names it (Azahar's settings.h, Cemu's settings.xml and
game profiles, ProsperoEden's and EglantinePS5's settings files and Eden's settings.h under each,
Porpoise-X's settings.ini, melonDS's arguments and config), is listed there as one of:

    ["row", ID, APPLIED]   a row of Settings (its id in port/frontend/shell), which the port applies
                           where APPLIED (optional) is written in one of the emulator's applied_in files
    ["port", WHY, APPLIED] one the port sets itself, for every game, and why
    ["none", WHY]          one that means nothing on a PS5 (a desktop window's, a debugger's), and why
    ["todo", WHAT]         one Settings does not have yet

It checks that every setting the emulator's source has (where .deps has it) is listed, that none listed
has gone from it, that every row named is in Settings' code and that the port still applies each where
the list says: a row taken out, or a setting no longer passed to its emulator, fails here. The settings
still to add are counted, and listed with --todo; --strict fails on them too.

    python3 -B tools/settings-coverage.py [--strict] [--todo] [--keys EMULATOR]
"""
import glob
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KINDS = ("row", "port", "none", "todo")


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8", errors="replace") as file:
        return file.read()


def source_text(source):
    """The source's text: its file in .deps (a pattern, where a folder is named for its commit), else the
    file at its pin (a checkout that is only its .git); None where neither is (CI fetches only some)."""
    found = sorted(glob.glob(os.path.join(ROOT, source["file"])))
    if found:
        return read(os.path.relpath(found[-1], ROOT))
    git = source.get("git")
    if git and os.path.isdir(os.path.join(ROOT, git["repo"])):
        pin = json.loads(read(git["pins"]))
        commit = next((s["commit"] for s in pin["sources"] if s["name"] == git["name"]), None)
        if commit:
            shown = subprocess.run(["git", "-C", os.path.join(ROOT, git["repo"]), "show", f"{commit}:{git['path']}"],
                capture_output=True, text=True)
            if shown.returncode == 0:
                return shown.stdout
    return None


def source_keys(source):
    """The settings the emulator's source names: each pattern's first group, within its region where it has one"""
    text = source_text(source)
    if text is None:
        return None
    keys = set()
    for pattern in source["patterns"]:
        region = text
        if "within" in pattern:
            match = re.search(pattern["within"], text, re.S | re.M)
            region = match.group(0) if match else ""
        keys.update(re.findall(pattern["regex"], region, re.M))
    return keys


def row_ids():
    """Every row id Settings' code names: the row builders' first string, and the tables of rows"""
    ids = set()
    shell = os.path.join(ROOT, "port/frontend/shell")
    for name in sorted(os.listdir(shell)):
        if not name.endswith(".cpp"):
            continue
        text = read(os.path.join("port/frontend/shell", name))
        ids.update(re.findall(r'\b(?:toggle|choice|slider|sub)\(\s*"([A-Za-z0-9:_\-]+)"', text))
        ids.update(re.findall(r'\baction\(\s*Kind::\w+,\s*"([A-Za-z0-9:_\-]+)"', text))
        # tables of rows: Porpoise's (its page, its key in Porpoise's files), the Switch's Performance switches
        ids.update(re.findall(r'^\s*\{"[a-z0-9]+", "([a-z_0-9]+)", Kind::', text, re.M))
        ids.update(re.findall(r'^\s*\{"([a-z0-9\-]+)", TrMark\(', text, re.M))
        # an emulator of its own's options on Settings > Emulator (emulator_options.cpp), each a row core:<key>
        if name == "emulator_options.cpp":
            ids.update("core:" + key for key in re.findall(r'^\s*\{"([A-Za-z0-9_.]+)", TrMark\(', text, re.M))
    return ids


def main():
    args = sys.argv[1:]
    coverage = json.loads(read("tools/settings-coverage.json"))
    if "--keys" in args:
        emulator = coverage["emulators"][args[args.index("--keys") + 1]]
        keys = source_keys(emulator["source"]) if emulator.get("source") else None
        print("\n".join(sorted(keys)) if keys is not None else "(the source is not in .deps)")
        return 0
    ids = row_ids()
    failures, todo, counts = [], [], {kind: 0 for kind in KINDS}
    for name, emulator in coverage["emulators"].items():
        settings = emulator["settings"]
        # where the port applies them: its own files, and an emulator's in .deps where it is fetched (CI's are)
        present = [path for path in emulator.get("applied_in", []) if os.path.isfile(os.path.join(ROOT, path))]
        applied = "\n".join(read(path) for path in present)
        unread = len(present) < len(emulator.get("applied_in", []))
        for path in emulator.get("applied_in", []):
            if path not in present and not path.startswith(".deps/"):
                failures.append(f"{name}: {path}, where its settings are applied, is not there")
        keys = source_keys(emulator["source"]) if emulator.get("source") else None
        if keys is not None:
            for key in sorted(keys - settings.keys()):
                failures.append(f"{name}: {key} is a setting of its source that the list does not have")
            for key in sorted(settings.keys() - keys):
                failures.append(f"{name}: {key} is listed, but its source no longer has it")
        for key, entry in settings.items():
            kind = entry[0] if entry else None
            if kind not in KINDS or len(entry) < 2 or not entry[1]:
                failures.append(f"{name}: {key}: {entry} is not one of {', '.join(KINDS)} with what it is")
                continue
            counts[kind] += 1
            if kind == "row" and entry[1] not in ids:
                failures.append(f"{name}: {key}: no row {entry[1]} in Settings")
            if kind in ("row", "port") and len(entry) > 2 and entry[2] not in applied and not unread:
                failures.append(f"{name}: {key}: \"{entry[2]}\" is not in {', '.join(emulator['applied_in'])}: its setting no longer reaches the emulator")
            if kind == "todo":
                todo.append(f"{name}: {key}: {entry[1]}")
        checked = "its source checked" if keys is not None else "its source not in .deps"
        print(f"{name} ({emulator['system']}): {len(settings)} settings, {checked}")
    for failure in failures:
        print(f"FAIL  {failure}")
    print(f"{counts['row']} in Settings, {counts['port']} set by the port, {counts['none']} with no meaning on a PS5, "
        f"{counts['todo']} still to add")
    if "--todo" in args:
        print("\n".join(todo))
    return 1 if failures or ("--strict" in args and todo) else 0


if __name__ == "__main__":
    sys.exit(main())
