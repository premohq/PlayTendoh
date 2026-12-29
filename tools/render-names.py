#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
"""The games' names in the menus' languages, for the systems whose files have none: the classics', from
Wikidata, and the Wii's and the GameCube's, from GameTDB. (A Wii U, 3DS, DS or Switch game has its own names.)

    render-names.py TITLES_FOLDER [OUTPUT] [--from FOLDER]     default: port/app/gametdb/names.tsv.gz

TITLES_FOLDER has GameTDB's titles, wiitdb-<language>.txt, as Dolphin's source keeps them (Data/Sys; Porpoise X's
.deps/dolphin-src). Wikidata is asked for each system's games (query.wikidata.org, a few MB), its answers kept in
FOLDER, and read from there when they are there already. One line a name of a game, sorted, its fields separated by tabs:

    system  name  language=its name  language=its name...

system is nes (the VS. System's too), fds (only what the NES has not, or has as another game), snes, gb, gbc, gba, n64, vb, mini or gw, and name
the title as render-carts.py's words() has it, every other name of the game's included (GameTDB's lists of the
LaunchBox Games Database's names beside the output, launchbox-*.tsv.gz, join a game's names); or wii, and the disc's ID
without its region (RMC01: RMCE01's, RMCP01's and RMCJ01's). language is port/lang's code. Only a name that differs
from the English one: not another spelling, a shorter or longer form, or the Japanese one in Latin letters (one very
near it is kept for a word of the language's own, as Pokémon Émeraude is).

The file is committed, so a build needs no network. Wikidata's data is in the public domain (CC0); GameTDB's titles are
its and its contributors' (https://www.gametdb.com), which the app credits. Needs only Python's standard library.
"""

import collections
import difflib
import glob
import gzip
import importlib.util
import json
import os
import re
import sys
import unicodedata
import urllib.parse
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
spec = importlib.util.spec_from_file_location("render_carts", os.path.join(ROOT, "tools", "render-carts.py"))
carts = importlib.util.module_from_spec(spec)
spec.loader.exec_module(carts)
words = carts.words

URL = "https://query.wikidata.org/sparql"
# the app's system, and Wikidata's items for the consoles it stands for
PLATFORMS = {
    "nes": ["Q172742", "Q491640", "Q135321"],  # the NES, the Famicom, the Famicom Disk System
    "fds": ["Q135321"],                        # the last again: its Super Mario Bros. 2 is not the NES's
    "snes": ["Q183259", "Q1193565"],           # the Super NES, the Satellaview
    "n64": ["Q184839", "Q253044"],             # the Nintendo 64, the 64DD
    "gb": ["Q186437"],
    "gbc": ["Q203992"],
    "gba": ["Q188642"],
    "vb": ["Q164651"],
    "mini": ["Q1759168"],
    "gw": ["Q215034"],
}
# a game sold under another's English name, and the name it has of its own
SHARED = {"fds": {"supermariobros2": "supermariobroslostlevels"}}
SERIES = ["Q7058673", "Q196600"]  # a series or a franchise: no game of its own
# port/lang's code, and Wikidata's for it, the nearest first
LANGUAGES = {
    "ja": ["ja"], "ko": ["ko"], "zh-Hans": ["zh-hans", "zh-cn", "zh"], "zh-Hant": ["zh-hant", "zh-tw", "zh-hk", "zh"],
    "ru": ["ru"], "uk": ["uk"], "ar": ["ar"], "th": ["th"], "el": ["el"],
    "fr": ["fr"], "de": ["de"], "es": ["es"], "it": ["it"], "pt-PT": ["pt"], "pt-BR": ["pt-br", "pt"],
    "nl": ["nl"], "sv": ["sv"], "da": ["da"], "nb": ["nb"], "fi": ["fi"], "pl": ["pl"], "cs": ["cs"],
}
# a language of a script of its own has its names in it
SCRIPTS = {"ru": "CYRILLIC", "uk": "CYRILLIC", "ar": "ARABIC", "th": "THAI", "el": "GREEK"}
EAST = {"ja", "ko", "zh-Hans", "zh-Hant"}
# GameTDB's files, and the port/lang codes each is for
TITLES = {
    "ja": ["ja"], "ko": ["ko"], "zh_CN": ["zh-Hans"], "zh_TW": ["zh-Hant"], "ru": ["ru"], "fr": ["fr"], "de": ["de"],
    "es": ["es"], "it": ["it"], "pt": ["pt-PT", "pt-BR"], "nl": ["nl"],
}
# a disc's regions (its ID's fourth letter) whose title each language takes first; the Latin ones never Asia's
REGIONS = {"ja": "J", "ko": "K", "zh_CN": "CWEPJ", "zh_TW": "WCEPJ", "fr": "FP", "de": "DP", "es": "SP", "it": "IP", "nl": "HP", "pt": "PE", "ru": "RP"}
ASIA = "JKQTWC"
# the Virtual Console's games, by the first letter of their ID: their names are the classics'
VIRTUAL_CONSOLE = {"F": "nes", "J": "snes", "N": "n64"}


def ask(query):
    request = urllib.request.Request(URL, urllib.parse.urlencode({"query": query}).encode(),
                                     {"Accept": "application/sparql-results+json", "User-Agent": "render-names/1.0"})
    with urllib.request.urlopen(request, timeout=70) as response:
        return json.load(response)["results"]["bindings"]


def wikidata(system, folder):
    """A system's games: the item, whether what follows is its name or another it goes by, its language and the words."""
    kept = os.path.join(folder, f"{system}.json") if folder else ""
    if kept and os.path.exists(kept):
        with open(kept, encoding="utf-8") as file:
            return json.load(file)
    platforms = " ".join("wd:" + item for item in PLATFORMS[system])
    names = sorted({"mul", "en", "en-gb"}.union(*LANGUAGES.values()))
    rows = []
    for kind, languages in (("label", names), ("altLabel", ["mul", "en", "en-gb", "ja"])):
        listed = ",".join(f'"{language}"' for language in languages)
        series = " ".join("wd:" + item for item in SERIES)
        for row in ask(f"""SELECT DISTINCT ?g ?t WHERE {{ VALUES ?p {{ {platforms} }} ?g wdt:P400 ?p ;
                {'rdfs:label' if kind == 'label' else 'skos:altLabel'} ?t . FILTER(LANG(?t) IN ({listed}))
                FILTER NOT EXISTS {{ VALUES ?c {{ {series} }} ?g wdt:P31 ?c }} }}"""):
            rows.append([row["g"]["value"].rsplit("/", 1)[1], kind, row["t"]["xml:lang"], row["t"]["value"]])
    rows.sort()
    if kept:
        os.makedirs(folder, exist_ok=True)
        with open(kept, "w", encoding="utf-8", newline="\n") as file:
            json.dump(rows, file, ensure_ascii=False, indent=0)
    return rows


def plain(name):
    """A name without what is in brackets at its end ("(video game)", "(1986)", GameTDB's "(US)" and "[WiFi]")."""
    name = " ".join(name.replace("\t", " ").split()).rstrip("`")
    while True:
        shorter = re.sub(r"\s*(\([^()]*\)|（[^（）]*）|\[[^\[\]]*\])$", "", name).strip()
        if shorter == name or not shorter:
            return name
        name = shorter


def folded(name):
    """A name as two are compared: its letters and digits, whatever their case, accents and width."""
    name = unicodedata.normalize("NFKD", name.replace("&", " and ")).lower()
    return "".join(c for c in name if c.isalnum())


# what own_name learns as it goes, for main's second time through: the English titles' words, and in each language those
# of the names it took that their English ones have not
ENGLISH, TAKEN = set(), collections.defaultdict(set)
TOO_NEAR = {"cristal"}  # a word nothing else teaches
JOINING = {"et", "und", "y", "e", "og", "och", "en", "ja", "i"}


def tokens(name):
    return {word for word in re.split(r"\W+", unicodedata.normalize("NFC", name).lower()) if word}


def translated(language, name, english):
    """Whether a name so near the English one still has a word of its language's own: Émeraude, but not Demo or a slip."""
    theirs = {folded(word) for word in tokens(english)}
    for word in tokens(name):
        if len(word) < 2 or folded(word) in theirs or word in JOINING or set(word) & set("āēīōū" if language == "de" else "āēīōūß"):
            continue
        if not word.isascii() or word in TOO_NEAR or (word in TAKEN[language] and word not in ENGLISH):
            return True
    return False


def own_name(language, name, english, others):
    """A game's name in a language, as the table has it; empty when it is only the English one written another way."""
    name = plain(name)
    mine, theirs = folded(name), folded(english)
    if not mine or mine == theirs:
        return ""
    if language in SCRIPTS:
        return name if any(unicodedata.name(c, "").startswith(SCRIPTS[language]) for c in name) else ""
    if language in EAST:
        return name
    # the Latin languages: a translation, or the title the game had there
    if any(c in "āēīōūĀĒĪŌŪ" and c not in english for c in name) or mine in others:
        return ""  # the Japanese name in Latin letters, or another one it goes by in English
    if mine.startswith(theirs) or theirs.startswith(mine) or difflib.SequenceMatcher(None, mine, theirs).ratio() > 0.88:
        return name if translated(language, name, english) else ""
    if re.search(r"\b(no|wa|wo|ni|ga) [A-Z]", name) and language not in ("es", "it", "pt-PT", "pt-BR"):
        return ""
    TAKEN[language] |= tokens(name) - tokens(english)
    return name


class Chinese:
    """Chinese names from the one script into the other, a character at a time, as the names that have both show it."""

    def __init__(self, pairs):
        votes = (collections.defaultdict(collections.Counter), collections.defaultdict(collections.Counter))
        for simplified, traditional in pairs:
            if len(simplified) == len(traditional) and sum(a == b for a, b in zip(simplified, traditional)) * 3 >= len(simplified):
                for a, b in zip(simplified, traditional):
                    votes[0][b][a] += 1
                    votes[1][a][b] += 1
        self.maps = [{c: best for c, seen in own.items() for best, count in seen.most_common(1)
                      if best != c and count > 1 and count * 2 > sum(seen.values())} for own in votes]

    def to(self, language, name):
        return "".join(self.maps[language == "zh-Hant"].get(c, c) for c in name) if language in ("zh-Hans", "zh-Hant") else name


def same_game(folder):
    """The names the LaunchBox Games Database has for one game, from its tables: {system: [names, names...]}."""
    groups = collections.defaultdict(lambda: collections.defaultdict(set))
    for table in ("launchbox-boxes.tsv.gz", "launchbox-carts.tsv.gz"):
        with gzip.open(os.path.join(folder, table), "rt", encoding="utf-8") as lines:
            for line in lines:
                system, key, rest = line.rstrip("\n").split("\t", 2)
                system = {"fds": "nes", "satellaview": "snes", "n64dd": "n64"}.get(system, system)
                if "=" in rest:  # its pictures, which no other game has
                    groups[system][rest].add(key)
    return {system: [names for names in own.values() if len(names) > 1] for system, own in groups.items()}


def classics(folder, beside, virtual_console, pairs):
    table = {}
    every = {system: wikidata(system, folder) for system in PLATFORMS}
    chinese = collections.defaultdict(dict)
    for rows in every.values():
        for item, kind, language, name in rows:
            if kind == "label" and language.startswith("zh-"):
                chinese[item].setdefault("zh-Hans" if language in LANGUAGES["zh-Hans"] else "zh-Hant", name)
    script = Chinese(pairs + [(own["zh-Hans"], own["zh-Hant"]) for own in chinese.values() if len(own) == 2])
    for system in PLATFORMS:
        games = collections.defaultdict(lambda: {"label": {}, "altLabel": []})
        for item, kind, language, name in every[system]:
            if kind == "label":
                games[item]["label"][language] = name
            else:
                games[item]["altLabel"].append(name)
        # each name's game: by its own name first, then another in English, then the one it had in Europe
        tiers = [collections.defaultdict(set) for _ in range(3)]
        named = {}
        for item, game in games.items():
            label = game["label"]
            english = label.get("en") or label.get("mul") or label.get("en-gb") or ""
            if not english or english.startswith("list of"):
                continue
            for name in [english] + game["altLabel"]:
                ENGLISH.update(tokens(name))
            others = {folded(name) for name in game["altLabel"] if name.isascii() or not re.search(r"[\u3040-\u9fff]", name)}
            own = {}
            for language, codes in LANGUAGES.items():
                found = next((label[code] for code in codes if code in label), "")
                if found and (found := own_name(language, found, english, others)):
                    own[language] = script.to(language, found)
            named[item] = own
            tiers[0][words(english)].add(item)
            for name in game["altLabel"] + [label.get("mul") or "", label.get("en-gb") or ""]:
                tiers[1][words(name)].add(item)
            for language in ("fr", "de", "es", "it", "pt", "nl", "sv"):
                tiers[2][words(label.get(language) or "")].add(item)
        keys = {}
        for tier in tiers:
            for key, items in tier.items():
                if len(key) < 2 or key in keys:
                    continue
                items = sorted(items, key=lambda item: (-len(named[item]), item))
                if tier is tiers[0] or len(items) == 1:
                    keys[key] = dict(named[items[0]])
        # what Wikidata lacks, as Nintendo sold it again on the Virtual Console
        for key, own in virtual_console.get(system, {}).items():
            for language, name in own.items():
                mine, theirs = keys.get(key, {}).get("ja"), (keys.get(words(name)) or {}).get("ja")
                if mine and theirs and mine != theirs:
                    continue  # another game's name: the title was given to two
                keys.setdefault(key, {}).setdefault(language, name)
        for names in beside.get(system, []):
            known = [keys[key] for key in sorted(names) if keys.get(key)]
            if known and all(one == known[0] for one in known):
                for key in names:
                    if not keys.get(key):
                        keys[key] = known[0]
        for key, name in SHARED.get(system, {}).items():
            keys[key] = keys.get(name) or table[("nes", name)]
        for key, own in keys.items():
            if own and not (system == "fds" and table.get(("nes", key)) == own):
                table[(system, key)] = own
    return table


def discs(folder):
    """GameTDB's titles: the Wii's and the GameCube's by their IDs without the region, and the Virtual Console's."""
    titles = {}
    for path in sorted(glob.glob(os.path.join(folder, "wiitdb-*.txt"))):
        language = os.path.basename(path)[len("wiitdb-"):-len(".txt")]
        with open(path, encoding="utf-8-sig") as lines:
            titles[language] = dict(line.rstrip("\n").split(" = ", 1) for line in lines if " = " in line and not line.startswith("TITLES"))
    if "en" not in titles:
        sys.exit(f"no wiitdb-en.txt in {folder}")

    def group(game_id):
        return game_id[:3] + game_id[4:6]

    english = {}
    for game_id, name in sorted(titles["en"].items()):
        english.setdefault(group(game_id), plain(name))
        if game_id[3:4] not in "FDSIHXY":  # sold in one country: its title there
            ENGLISH.update(tokens(name))
    own = collections.defaultdict(dict)
    for language, codes in TITLES.items():
        first = REGIONS[language]
        order = lambda game_id: (first.find(game_id[3:4]) % 9, "EPJ".find(game_id[3:4]) % 9, game_id)
        for game_id, name in sorted(titles.get(language, {}).items(), key=lambda row: order(row[0])):
            key = group(game_id)
            if language not in ("ja", "ko", "zh_CN", "zh_TW") and game_id[3:4] in ASIA:
                continue  # its Japanese name in Latin letters
            if key not in english or name.startswith(("自制", "自製")):  # players' own discs
                continue
            for code in codes:
                if found := own_name(code, name, english[key], set()):
                    own[key].setdefault(code, found)
    # a region's edition by another publisher: the same game by the same title
    by_title = collections.defaultdict(dict)
    for key, names in sorted(own.items()):
        for code, name in names.items():
            by_title[(key[:3], folded(english[key]))].setdefault(code, name)
    table, virtual_console = {}, collections.defaultdict(dict)
    for key, name in english.items():
        found = {**by_title.get((key[:3], folded(name)), {}), **own.get(key, {})}
        if not found:
            continue
        if len(key) == 5:
            table[("wii", key)] = found
        elif len(key) == 3 and key[0] in VIRTUAL_CONSOLE and len(words(name)) >= 2:
            virtual_console[VIRTUAL_CONSOLE[key[0]]].setdefault(words(name), found)
    pairs = [(plain(name), plain(titles["zh_TW"][game_id])) for game_id, name in titles.get("zh_CN", {}).items() if game_id in titles.get("zh_TW", {})]
    return table, virtual_console, pairs


def main():
    args = sys.argv[1:]
    source = None
    if "--from" in args:
        at = args.index("--from")
        source = args[at + 1]
        del args[at:at + 2]
    if not args:
        sys.exit(__doc__)
    output = args[1] if len(args) > 1 else os.path.join(ROOT, "port/app/gametdb/names.tsv.gz")
    beside = same_game(os.path.join(ROOT, "port/app/gametdb"))
    for _ in range(2):  # the first time to learn each language's words
        table, virtual_console, pairs = discs(args[0])
        table |= classics(source, beside, virtual_console, pairs)
    lines = "".join("\t".join([system, key] + [f"{language}={name}" for language, name in sorted(own.items())]) + "\n"
                    for (system, key), own in sorted(table.items()))
    with gzip.GzipFile(output, "wb", compresslevel=9, mtime=0) as out:
        out.write(lines.encode("utf-8"))
    counts = collections.Counter(system for system, _ in table)
    print(f"{output}: {len(table)} names of games ({', '.join(f'{system} {count}' for system, count in counts.items())}), "
          f"{os.path.getsize(output) // 1024} KiB", file=sys.stderr)


if __name__ == "__main__":
    main()
