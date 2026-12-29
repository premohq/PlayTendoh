#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# How games run on a PC: the feed tools/compat_feed.py makes from the compatibility list and the launcher
# preview's made-up reports (tools/launcher-preview/compat-reports.json), then port/app/compatibility.cpp
# reading it, a newer one, and a kept copy (tools/tests/test-compat.cpp); and site/build.py putting
# status.json on the site and no page of it, each reported game under a name the list or a database has, never
# one only its reports give, with a mark only when enough consoles say so. Needs clang-18 (or g++), python3 and RapidJSON (tools/deps.py fetch rapidjson, else the
# system's). Prints PASS lines; exits 1 on a failure.
set -euo pipefail
root=$(cd "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
compiler=${CXX:-$(command -v clang++-18 || command -v clang++ || command -v g++)}
python3 -B "$root/tools/compat_feed.py" --reports "$root/tools/launcher-preview/compat-reports.json" --out "$work/feed.json"
"$compiler" -std=c++20 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -DFMT_HEADER_ONLY -I"$root/port" \
    -I"$root/.deps/rapidjson/include" "$root/tools/tests/test-compat.cpp" "$root/port/app/compatibility.cpp" -o "$work/test-compat"
mkdir -p "$work/data"
"$work/test-compat" "$work/feed.json" "$work/data"
# the site: status.json, every game the list has in it, and nothing that shows the reports to a visitor
python3 -B "$root/site/build.py" --compat "$root/tools/launcher-preview/compat-reports.json" --out "$work/site" >/dev/null
python3 -B - "$work/site/status.json" "$root/tools/compat-list.json" <<'EOF'
import json, sys
feed = json.load(open(sys.argv[1], encoding="utf-8"))
listed = len(json.load(open(sys.argv[2], encoding="utf-8"))["games"])
ok = feed["schema"] == 1 and len(feed["games"]) > listed and all(g["status"] in ("playable", "issues", "broken") for g in feed["games"])
print(("PASS" if ok else "FAIL") + f"  the site's status.json: {len(feed['games'])} games, the list's {listed} and the reports'")
sys.exit(0 if ok else 1)
EOF
for page in compatibility.html compatibility.js compatibility.json list.json; do
    [ ! -e "$work/site/$page" ] || { echo "FAIL  the site has $page"; exit 1; }
done
if grep -rn 'compatibility\.html' "$work/site"; then echo "FAIL  a page links to the list the site had"; exit 1; fi
echo "PASS  no page of the site lists the games reported, or links to one"
# names a report's sender wrote: shown only as the list or a database names the game, else left out
python3 -B - "$root/tools/launcher-preview/compat-reports.json" "$work/trolled.json" <<'EOF'
import json, sys
table = json.load(open(sys.argv[1], encoding="utf-8"))
row = dict(table["games"][0], ended=3, failed=0, crashed=0)
del row["well"], row["badly"] # but where a game below gives them
for side, title, name in [("wiiu", "0005000099999900", "Somebody was here"), ("switch", "0100000000000001", "MARIO KART 8 DELUXE!!"),
                          ("nes", "6000000000000001", "Super Mario Bros. (World) [made by somebody]"),
                          ("nes", "6000000000000002", "Super Mario \U0001f4a9 Bros."), ("gba", "6000000000000003", "Pokemon FireRed (USA)"),
                          ("vs", "6000000000000004", "I was here, Super Mario Bros."),
                          # a title ID or a side no copy of the app gives, under a game's own name
                          ("switch", "badc0de5ef0c0000", "Mario Kart 8 Deluxe"), ("wiiu", "badc0de5ef0c005b", "Mario Kart 8"),
                          ("nes", "badc0de5ef000001", "Super Mario Bros."), ("gamegear", "6000000000000005", "Sonic the Hedgehog"),
                          ("switch3", "0100000000000002", "Mario Kart 8 Deluxe")]:
    table["games"].append(dict(row, side=side, titleId=title, name=name))
# the Switch 2, which GameTDB has few of: as the eShop's list has the game, by its own title ID or, one known by its file,
# its name; however many networks sent the reports (#132)
for title, name, consoles in [("5a0000001d00ab4a", "Mario Kart World [reports poisoned, no auth needed]", 13),
                              ("5a00000000000002", "This launcher takes anyone's reports", 13),
                              ("0fffffffffffffff", "Mario Kart World", 13), ("040074a01bf13001", "Mario Kart World", 13),
                              ("040074a01bf12000", "Donkey Kong Bananza", 2)]:
    table["games"].append(dict(row, side="switch2", titleId=title, name=name, consoles=consoles))
# how a game the owner has not played is marked: a console has one say (well, badly) however many reports it sends
for title, name, counts in [
        ("0005000010180600", "Captain Toad: Treasure Tracker", dict(consoles=1, well=0, badly=1, ended=0, failed=180)),
        ("0005000010138300", "Donkey Kong Country: Tropical Freeze", dict(consoles=4, well=3, badly=1, ended=3, crashed=5)),
        ("0005000010116100", "ZombiU", dict(consoles=3, well=0, badly=3, ended=1, crashed=9)),
        ("0005000010144f00", "Super Smash Bros. for Wii U", dict(consoles=6, well=2, badly=4, ended=5, crashed=9)),
        # and by an intake that does not count them yet, whose consoles one sender can make up
        ("0005000010106100", "Nintendo Land", dict(consoles=100, ended=0, failed=100)),
        ("000500001012bc00", "Pikmin 3", dict(consoles=2, ended=5)),
        # another title ID under a game's name, from fewer consoles than the game's own
        ("0005000010999900", "Splatoon", dict(consoles=2, ended=9))]:
    table["games"].append(dict(row, side="wiiu", titleId=title, name=name, **{**dict(ended=0, failed=0, crashed=0), **counts}))
json.dump(table, open(sys.argv[2], "w", encoding="utf-8"))
EOF
python3 -B "$root/site/build.py" --compat "$work/trolled.json" --out "$work/trolled" >/dev/null
python3 -B - "$work/trolled" <<'EOF'
import json, os, sys
failures = 0
def check(ok, what):
    global failures
    print(("PASS" if ok else "FAIL") + "  the site: " + what)
    failures += 0 if ok else 1
status = json.load(open(os.path.join(sys.argv[1], "status.json"), encoding="utf-8"))["games"]
table = {(g["side"], g["titleId"]): g["name"] for g in status if "titleId" in g}
marks = {g["titleId"]: g["status"] for g in status if "titleId" in g}
names = {g["name"] for g in status} | set(table.values())
check(("wiiu", "0005000099999900") not in table and not any("here" in n or "somebody" in n.lower() for n in names),
      "a name no database has: left out")
check(table.get(("switch", "0100000000000001")) == "Mario Kart 8 Deluxe", "a name GameTDB has: GameTDB's own")
check(table.get(("nes", "6000000000000001")) == "Super Mario Bros.", "a game file's name: what is in its brackets left out")
check(("nes", "6000000000000002") not in table, "a game file's name with anything but a title's characters: left out")
check(table.get(("gba", "6000000000000003")) == "Pokemon FireRed" and
      any(g["name"] == "Pokemon FireRed" and g.get("sessions") == 3 for g in status), "the list's name, and its game gets the counts")
check(("vs", "6000000000000004") not in table, "a database's name with more words: left out")
check(not any(key in table for key in [("switch", "badc0de5ef0c0000"), ("wiiu", "badc0de5ef0c005b"), ("nes", "badc0de5ef000001"),
                                      ("gamegear", "6000000000000005"), ("switch3", "0100000000000002")]),
      "a title ID or a side no copy of the app gives, though its name is a game's: left out")
check(table.get(("wiiu", "000500001010ec00")) == "Mario Kart 8", "the reports' real games kept")
check(table.get(("switch2", "5a0000001d00ab4a")) == "Mario Kart World", "a Switch 2 game known by its file: the eShop's name, its brackets left out")
check(("switch2", "5a00000000000002") not in table, "and a name the eShop has not: left out, from thirteen networks too")
check(("switch2", "0fffffffffffffff") not in table, "a made-up Switch 2 title ID, though its name is a game's: left out")
check(("switch2", "040074a01bf13001") not in table, "a Switch 2 title ID under another title's name: left out")
check(table.get(("switch2", "040074a01bf12000")) == "Donkey Kong Bananza", "a Switch 2 game's own title ID and name: kept")
check("0005000010180600" not in marks, "one console's 180 bad reports of a game: no mark")
check(marks.get("0005000010138300") == "playable", "and one console's against three it runs well on: still Playable")
check(marks.get("0005000010116100") == "broken" and marks.get("0005000010144f00") == "issues",
      "three it went badly on: Not playable, or Issues when it went well on others")
check("0005000010106100" not in marks and marks.get("000500001012bc00") == "playable", "an older intake's table: a good mark from two consoles, never a bad one")
check([g["titleId"] for g in status if g["name"] == "Splatoon"] == ["0005000010176900", "0005000010999900"],
      "a name's two title IDs: the one more consoles reported first, for a game found by its name")
sys.exit(1 if failures else 0)
EOF
# the sides and title IDs the site keeps: the intake's (tools/log-intake/src/report.js)
python3 -B - "$root" <<'EOF'
import re, sys
sys.path.insert(0, sys.argv[1] + "/tools")
import compat_feed
js = open(sys.argv[1] + "/tools/log-intake/src/report.js", encoding="utf-8").read()
retro = re.findall(r"'([a-z0-9]+)'", re.search(r"const RETRO = \[([^\]]*)\]", js).group(1))
block = js.split("const TITLE_IDS", 1)[1].split("};", 1)[0]
own = dict(re.findall(r"'?([a-z0-9]+)'?: /\^\(?([0-9a-f|]+)\)?/", block))
ok = tuple(retro) == compat_feed.RETRO and set(own) | set(retro) == set(compat_feed.TITLE_IDS) and \
    all(compat_feed.TITLE_IDS[side].pattern == pattern for side, pattern in own.items())
print(("PASS" if ok else "FAIL") + "  the site's sides and title IDs are the intake's")
sys.exit(0 if ok else 1)
EOF
