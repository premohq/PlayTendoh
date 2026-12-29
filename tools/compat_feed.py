#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""How each game runs, for the console: one small JSON every system shares (port/app/compatibility.h).

    tools/compat_feed.py [--reports TABLE] [--out FILE]

From the owner's statuses (tools/compat-list.json: a game the owner played, and how it runs) and, when given, the report
intake's table (GET /v1/compatibility.json: what players' consoles reported, site/build.py has it). The
site puts it at premohq.github.io/Playtendeux/status.json every hour; tools/package.sh bundles the list's
own (no reports) as assets/compatibility.json for a console that never got the site's. Players see it as the
marks on their own games in the launcher and nowhere else: no page lists it, so a made-up game shows to nobody.

    {"schema": 1, "generated": "2026-11-11T05:00:00Z", "games": [
      {"side": "wiiu", "titleId": "00050000101c9500", "name": "...", "status": "playable",
       "region": "USA, v208", "notes": "...", "consoles": 3, "sessions": 10, "ended": 9}]}

side: the launcher's side keys (launcher.h SideName). status: playable, issues or broken (Not playable).
titleId (16 hex digits), region and the counts only when there are any. The console finds a game
by side and title ID, else by side and name, compared without case, spaces or punctuation.

A game the owner gave a status keeps it; the reports give it their counts. A game only the
reports have gets a status by what consoles say of it (mark), each having one say however many sessions it
sent: a session that ended from the game's menu went well, one that did not start or crashed did not (closed
under it says nothing). Playable once it went well on two, and on two for each it did not. Issues, or broken
when it went well on none, once it went badly on three: a bad mark on a game that runs is what somebody
making reports up is after, and takes more than one of them.

A report's name is whatever its sender wrote, so a reported game is named only as the project can stand behind
(named): the list's name for it, else GameTDB's for its side, else, on the libretro sides, its file's name when the
LaunchBox Games Database has that game (port/app/gametdb, the databases the app carries); on the Switch 2, which GameTDB
has few of, as the eShop's list (switch-shots) has it: a game's own title ID only when the list has that title, under
its name. A game none of them knows is left out; its reports stay in the intake's private database.
"""

import argparse
import datetime
import functools
import gzip
import json
import os
import re
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIST = os.path.join(REPO_ROOT, "tools", "compat-list.json")
DATABASES = os.path.join(REPO_ROOT, "port", "app", "gametdb")

STATUSES = ("playable", "issues", "broken")
TITLE_ID = re.compile(r"[0-9a-f]{16}")
# The sides and the title IDs the app's libraries give their games, as the intake has them (tools/log-intake/src/report.js's
# TITLE_IDS: a test keeps the two in step): a game's own, else one made from its file. A table row with another side or a
# title ID no copy of the app gives (badc0de5ef..., a side named gamegear or switch3) was made up by its sender: left
# out, whatever its name, as the intake leaves it out once it is up to date.
RETRO = ("gamecube", "wii", "n64", "nes", "gb", "gbc", "gba", "snes", "vb", "pokemini", "fds", "sgb", "gw", "satellaview", "vs",
         "ique", "n64dd")
TITLE_IDS = {"wiiu": re.compile(r"0005"), "3ds": re.compile(r"0004|f"), "ds": re.compile(r"d5"), "switch": re.compile(r"01|5a"),
             "switch2": re.compile(r"0|5a"), **{side: re.compile(r"6") for side in RETRO}}

# The databases a side's games are named from (port/app/gametdb): GameTDB's (tools/render-gametdb.py; its Wii one has
# the GameCube's discs) by the side, and the LaunchBox Games Database's cartridge table (tools/render-carts.py) by its
# systems for the libretro sides, a side that plays another's games looking in that one's too
GAMETDB = {"wiiu": "wiiu", "3ds": "3ds", "ds": "ds", "switch": "switch", "switch2": "switch", "gamecube": "wii", "wii": "wii"}
CARTS = {"nes": ("nes",), "vs": ("nes",), "fds": ("nes",), "snes": ("snes",), "satellaview": ("snes",), "gb": ("gb", "gbc"),
         "gbc": ("gb", "gbc"), "sgb": ("gb", "gbc"), "gba": ("gba",), "n64": ("n64",), "ique": ("n64",), "vb": ("vb",),
         "pokemini": ("mini",), "gw": ("gw",)}
LEFT_OUT = {"the", "version", "edition", "a", "and", "of"}
# The sides whose games GameTDB has few of (the Switch 2's), named as the eShop's list (tools/render-switch-shots.py) has
# them: a game's own title ID (0...) only when the list has that title and the reports call it that; one known by its
# file (5a...) when the list or GameTDB has a game of its name. Made-up titles and title IDs stay out, however many
# networks send them (#132).
UNCOVERED = {"switch2"}
# what a game file's name may still hold once what is in brackets is left out: letters, digits, spaces and a title's
# punctuation; anything else (another script, symbols, emoji) is not a name any database has
FILE_TITLE = re.compile(r"[A-Za-z0-9 .,:;'\u2019!?&+/\-\u00e9\u00c9]+")


def key(name):
    """A name as the console compares it: lower case letters and digits only (compatibility.cpp's Key)."""
    return "".join(c for c in name.lower() if c.isalnum() and c.isascii())


def words(name):
    """A name as the databases are matched (tools/render-carts.py's words, boxart.cpp's Words): lower case, what is in
    brackets left out, letters and digits run together, without "the", "of", "and", "a", "version", "edition"."""
    for old, new in (("é", "e"), ("É", "e"), ("&", " and ")):
        name = name.replace(old, new)
    out, word, depth = [], "", 0

    def flush():
        nonlocal word
        if word and word not in LEFT_OUT:
            out.append(word)
        word = ""

    for byte in name.encode("utf-8"):
        c = chr(byte)
        if c in "([":
            flush()
            depth += 1
        elif c in ")]" and depth:
            depth -= 1
        elif not depth and byte < 0x80 and c.isalnum():
            word += c.lower()
        else:
            flush()
    flush()
    return "".join(out)


@functools.lru_cache(maxsize=None)
def gametdb(system):
    """GameTDB's titles of a system by their words: of several, one with nothing in brackets (not a demo's), for every
    region or America's, else the first by ID."""
    titles, ranks = {}, {}
    try:
        with gzip.open(os.path.join(DATABASES, system + ".tsv.gz"), "rt", encoding="utf-8") as f:
            for line in f:
                fields = line.rstrip("\n").split("\t")
                if len(fields) < 3:
                    continue
                title = " ".join(re.sub(r"\\(.)", lambda m: " " if m.group(1) in "tn" else m.group(1), fields[1]).split())
                plain = words(title)
                region = fields[2]
                rank = ("(" in title or "[" in title) * 2 + (region not in ("ALL", "NTSC-U") and "USA" not in region)
                if plain and (plain not in ranks or rank < ranks[plain]):
                    titles[plain], ranks[plain] = title, rank
    except OSError as e:
        print(f"compat_feed.py: no {system} titles ({e})", file=sys.stderr)
    return titles


@functools.lru_cache(maxsize=None)
def eshop():
    """The eShop's titles (switch-shots.tsv.gz): {title ID: its name's letters}, and those names; a name's e's left out, as
    the list's lose an é (render-switch-shots.py keeps only ASCII)."""
    ids = {}
    try:
        with gzip.open(os.path.join(DATABASES, "switch-shots.tsv.gz"), "rt", encoding="utf-8") as f:
            for line in f:
                fields = line.rstrip("\n").split("\t")
                if len(fields) >= 3 and TITLE_ID.fullmatch(fields[0].lower()) and fields[2]:
                    ids[fields[0].lower()] = fields[2].replace("e", "")
    except OSError as e:
        print(f"compat_feed.py: no eShop titles ({e})", file=sys.stderr)
    return ids, frozenset(ids.values())


def eshop_key(name):
    """A name as the eShop's list has it (render-switch-shots.py's key): what is in brackets left out, ASCII letters and
    digits in lower case, its e's left out."""
    name = re.sub(r"[(\[].*?[)\]]", "", name)
    return re.sub(r"[^a-z0-9]", "", name.encode("ascii", "ignore").decode().lower()).replace("e", "")


@functools.lru_cache(maxsize=None)
def carts():
    """The cartridge table's names (their words) by system: nes, snes, gb, gbc, gba, n64, vb, mini, gw."""
    names = {}
    try:
        with gzip.open(os.path.join(DATABASES, "launchbox-carts.tsv.gz"), "rt", encoding="utf-8") as f:
            for line in f:
                fields = line.split("\t", 2)
                if len(fields) >= 2:
                    names.setdefault(fields[0], set()).add(fields[1])
    except OSError as e:
        print(f"compat_feed.py: no cartridge names ({e})", file=sys.stderr)
    return names


def file_title(name):
    """A game file's name as the table shows it: what is in brackets left out (regions, revisions, a dump's marks),
    underscores as spaces; None when what is left holds anything but letters, digits and a title's punctuation."""
    out, depth = "", 0
    for c in name.replace("\u2122", "").replace("\u00ae", "").replace("\u00a9", ""):
        if c in "([":
            depth += 1
        elif c in ")]" and depth:
            depth -= 1
        elif not depth:
            out += " " if c == "_" else c
    out = " ".join(out.split()).strip(" -")
    return out if FILE_TITLE.fullmatch(out or "-") and words(out) else None


def given(side, title_id):
    """Whether some copy of the app gives a game on this side this title ID (TITLE_IDS; sixteen zeros: none read)."""
    return (isinstance(side, str) and side in TITLE_IDS and isinstance(title_id, str) and TITLE_ID.fullmatch(title_id) is not None
            and (TITLE_IDS[side].match(title_id) is not None or title_id == "0" * 16))


def trusted(side, name, listed, title_id=""):
    """The name the table may show for a game a report names, or None: the list's (listed: {(side, words): name}), else
    GameTDB's for the side, else, on a libretro side, the file's own name when the cartridge table has that game; on an
    UNCOVERED side, as the eShop's list has the game (its title ID's, or, a game known by its file, its name's)."""
    if not isinstance(side, str) or not isinstance(name, str):
        return None
    plain = words(name)
    if not plain:
        return None
    if (side, plain) in listed:
        return listed[(side, plain)]
    if side in GAMETDB:
        found = gametdb(GAMETDB[side]).get(plain)
        if side not in UNCOVERED:
            return found
        ids, names = eshop()
        if isinstance(title_id, str) and title_id.startswith("0"):
            # a title ID of the game's own: the list's title, called so
            return (found or file_title(name)) if ids.get(title_id) == eshop_key(name) else None
        return found or (file_title(name) if eshop_key(name) in names else None)
    if any(plain in carts().get(system, ()) for system in CARTS.get(side, ())):
        shown = file_title(name)
        return shown if shown and words(shown) == plain else None
    return None


def named(games, list_text=None):
    """The reports' games the table may show, each under the name trusted gives it, and how many were left out."""
    listed = {}
    for g in from_list(list_text) if list_text else []:
        listed.setdefault((g["side"], words(g["name"])), g["name"])
    kept, left = [], 0
    for game in games:
        if not isinstance(game, dict):
            continue
        name = given(game.get("side"), game.get("titleId")) and trusted(game.get("side"), game.get("name"), listed, game.get("titleId"))
        if name:
            kept.append({**game, "name": name})
        else:
            left += 1
    return kept, left


def from_list(text):
    """The owner's games (tools/compat-list.json): side, name, status, and a region when it matters."""
    games = []
    for g in json.loads(text).get("games") or []:
        if isinstance(g, dict) and isinstance(g.get("side"), str) and isinstance(g.get("name"), str) and g.get("status") in STATUSES:
            games.append({k: g[k] for k in ("side", "name", "status", "region") if isinstance(g.get(k), str) and g[k]})
    return games


def mark(row):
    """How a game only the reports have runs, by its row in the intake's table, or None while too few consoles have said."""
    ended = int(row.get("ended") or 0)
    told = ended + int(row.get("failed") or 0) + int(row.get("crashed") or 0)
    well, badly = row.get("well"), row.get("badly")
    if type(well) is int and type(badly) is int:
        if well >= 2 and well >= badly * 2:
            return "playable"
        return None if badly < 3 else "issues" if well else "broken"
    # a table from an intake that does not say yet, whose consoles may be install IDs one sender made up: no bad mark
    return "playable" if int(row.get("consoles") or 0) >= 2 and told and ended >= told * 0.8 else None


def from_reports(table):
    """The intake's games (site/build.py's compat_table), as the feed has them: a status only when they say enough."""
    games = []
    for row in table.get("games") or []:
        if not isinstance(row, dict) or not isinstance(row.get("side"), str) or not isinstance(row.get("titleId"), str):
            continue
        ended = int(row.get("ended") or 0)
        told = ended + int(row.get("failed") or 0) + int(row.get("crashed") or 0)
        game = {"side": row["side"], "name": str(row.get("name") or ""), "status": mark(row)}
        if TITLE_ID.fullmatch(row["titleId"]) and row["titleId"] != "0" * 16:
            game["titleId"] = row["titleId"]
        game.update(consoles=int(row.get("consoles") or 0), sessions=told, ended=ended)
        games.append(game)
    return games


def merge(listed, reported):
    """The list's games with the reports' counts and title IDs, then the reports' other games that have a status."""
    out = [dict(g) for g in listed]
    index = {(g["side"], key(g["name"])): g for g in out}
    for report in reported:
        mine = index.get((report["side"], key(report["name"])))
        if mine is not None:
            # the list's say, the reports' numbers (a game with two title IDs, two regions: the list's one row
            # adds them up, and keeps the first ID)
            if report.get("titleId") and "titleId" not in mine:
                mine["titleId"] = report["titleId"]
            for field in ("consoles", "sessions", "ended"):
                mine[field] = mine.get(field, 0) + report[field]
        elif report["status"] and (report.get("titleId") or key(report["name"])):
            out.append(report)
    # of a name's several title IDs, the one most consoles reported first: the console takes the first by a name
    out.sort(key=lambda g: (g["side"], key(g["name"]), -g.get("consoles", 0)))
    return out


def feed(list_text, reports=None, now=None):
    now = now or datetime.datetime.now(datetime.timezone.utc)
    given = (reports or {}).get("games")
    reported, _ = named(given if isinstance(given, list) else [], list_text)
    games = merge(from_list(list_text), from_reports({"games": reported}))
    return {"schema": 1, "generated": now.strftime("%Y-%m-%dT%H:%M:%SZ"), "games": games}


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--list", default=LIST, help="the owner's statuses (default: tools/compat-list.json)")
    parser.add_argument("--reports", help="the report intake's table (GET /v1/compatibility.json)")
    parser.add_argument("--out", default="-", help="where to write it (default: standard output)")
    args = parser.parse_args()
    with open(args.list, encoding="utf-8") as f:
        text = f.read()
    reports = {}
    if args.reports:
        try:
            with open(args.reports, encoding="utf-8") as f:
                reports = json.load(f)
        except (OSError, ValueError) as e:
            print(f"compat_feed.py: no reports ({e})", file=sys.stderr)
        if not isinstance(reports, dict) or reports.get("schema") != 1:
            reports = {}
    text = json.dumps(feed(text, reports), ensure_ascii=False, separators=(",", ":"))
    if args.out == "-":
        print(text)
    else:
        with open(args.out, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)


if __name__ == "__main__":
    main()
