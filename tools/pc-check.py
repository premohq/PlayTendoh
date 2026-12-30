#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
"""What the PC app (pc/, docs/DESKTOP.md) has to have an answer to in the PS5's version, looked for in the code, so
that a change to the PS5's app that the PC's knows nothing of fails here, by name, and not on a player's screen:

    pc-check.py           says what has none, and exits 1 when anything has
    pc-check.py --write   also writes docs/PC-PARITY.md, the list as it stands

  files       each of port/'s C++ files is built into the PC app (pc/CMakeLists.txt, or an emulator's in pc/), or pc/parity.json says why not
  calls       no PS5 system call (sce...) in the files both build but those pc/src answers
  words       each sentence that names the PS5, the DualSense or a button of its has the PC's own words
              (pc/lang/en-GB.po), and each language the PC has words in has them all
  paths       no folder of the PS5's (/data, /app0, /mnt...) in the code both build, but where pc/parity.json says why
  own words   each sentence only the PC says (pc/src) is in every one of those languages too
  parity      each system, screen, settings page, settings row and in-game menu row has its line in pc/parity.json:
              done; not on a PC, and why; or missing, and what of it. A row that is not on a PC is hidden there
"""

import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOURCE = "en-GB"
STRING = r'"((?:[^"\\]|\\.)*)"'
# what names the console, its controller or its buttons in the English the app is written in
CONSOLE = re.compile(r"PS5|DualSense|PlayStation|\b(Cross|Circle(?! pad)|Square(?! pixels)|Triangle|Touchpad|touchpad|Options)\b|\b[LR][123]\b|(?<!\w)/data\b|\b(?:the|your) TV\b|signed-in user")
PS5_PATH = re.compile(r'"(/(?:data|mnt|app0|user|system|system_ex|system_data|download0|preinst|dev)\b[^"]*)"')
PLAIN = {("", text) for text in (  # the word, not the button; and a TV that is the console's own, or a player's
    "Options", "The resolution sent to the TV. Applies to the next game.", "On the TV or in your hands: the same console.", "One console, on the TV or in your hands.")}
STATES = ("done", "not", "missing")


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as file:
        return file.read()


def code(path):
    """A C++ file without its comments, its lines where they were."""
    pattern = re.compile(r'//[^\n]*|/\*.*?\*/|("(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\')', re.S)
    return pattern.sub(lambda m: m[1] if m[1] else re.sub(r"[^\n]", " ", m[0]), read(path))


def sources(folder, ending=".cpp"):
    found = []
    for at, folders, names in os.walk(os.path.join(ROOT, folder)):
        folders.sort()
        found += [os.path.relpath(os.path.join(at, name), ROOT).replace(os.sep, "/") for name in sorted(names) if name.endswith(ending)]
    return found


def on_pc(text):
    """The lines a PC's build of a C++ file has, by its #ifdef PLAYTENDEUX_DESKTOP and __PROSPERO__."""
    lines, inside = [], []
    for line in text.split("\n"):
        directive = re.match(r"\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b(.*)", line)
        if not directive:
            lines.append("" if False in inside else line)
            continue
        lines.append("")
        kind, rest = directive[1], directive[2]
        if kind in ("ifdef", "ifndef", "if"):
            name = re.fullmatch(r"\s*(!?)\s*(?:defined\s*\(?\s*)?(\w+)\)?\s*", rest)
            true = {"PLAYTENDEUX_DESKTOP": True, "__PROSPERO__": False}.get(name[2]) if name else None
            inside.append(None if true is None else true != ((kind == "ifndef") != (name[1] == "!")))
        elif kind == "endif":
            inside.pop()
        elif kind == "elif":
            inside[-1] = False if inside[-1] else None
        elif inside[-1] is not None:
            inside[-1] = not inside[-1]
    return "\n".join(lines)


def unquote(text):
    return re.sub(r"\\(.)", lambda m: {"n": "\n", "t": "\t"}.get(m[1], m[1]), text)


def table(path):
    """A .po file's entries: (context, English) to the forms it has."""
    entries, now, field = {}, None, None
    for line in read(path).splitlines() + [""]:
        match = re.match(r'(msgctxt|msgid_plural|msgid|msgstr(?:\[\d\])?) ' + STRING + "$", line)
        if match:
            field = match[1]
            if field == "msgctxt" or (field == "msgid" and (now is None or "msgid" in now)):
                now = {}
            now[field] = unquote(match[2])
        elif line.startswith('"') and now is not None:
            now[field] += unquote(line[1:-1])
        elif not line:
            if now and "msgid" in now:
                entries[(now.get("msgctxt", ""), now["msgid"])] = now
            now = None
    entries.pop(("", ""), None)
    return entries


def forms(entry):
    return [value for key, value in entry.items() if key.startswith("msgstr")]


def said(path):
    """What a file says through Tr and its kin: (context, English)."""
    text = code(path)
    found = {("", unquote(m[1])) for m in re.finditer(r"\bTr(?:F|P|Mark)?\(\s*(?:[\w\[\]().>-]+,\s*)?" + STRING, text) if m[1]}
    return found | {(unquote(m[1]), unquote(m[2])) for m in re.finditer(r"\bTr(?:C|FC|PC|MarkC)\(\s*" + STRING + r",\s*" + STRING, text)}


def rows(path, patterns):
    text = code(path)
    return [m[1] for pattern in patterns for m in re.finditer(pattern, text)]


def features():
    """The PS5's version, thing by thing, from its code: kind to names."""
    shell = code("port/frontend/shell/shell_internal.h")
    screens = re.search(r"enum class ScreenId\s*\{(.*?)\}", shell, re.S)[1]
    systems = re.findall(r'^\s*\{"(\w+)", "[^"]+", "[^"]*", "/data', read("port/retro/registry.h"), re.M)
    settings = "port/frontend/shell/settings.cpp"
    row = [r'\b(?:toggle|choice|slider)\("([\w-]+)"', r'\baction\([^,]+, "([\w-]+)"', r'\.id = "([\w:-]+)"']
    menus = [p for p in sources("port/app") if "/ingame" in p]
    found = {
        "systems": ["wiiu", "3ds", "ds", "switch", "switch2"] + systems,
        "screens": re.findall(r"^\s*(\w+)", screens, re.M),
        "pages": rows(settings, [r'pages\.push_back\(\{"([\w-]+)"', r'\bsub\("([\w-]+)"']),
        "rows": rows(settings, row) + rows("port/frontend/shell/discover.cpp", row) + rows("port/frontend/shell/shares.cpp", row),
        "menu": [name for path in menus for name in rows(path, [r'\{\s*"([a-z][\w-]*)", (?:Tr|TrC|ps5lang::Tr)\('])],
    }
    return {kind: list(dict.fromkeys(names)) for kind, names in found.items()}


def matches(name, listed):
    """The entry of a name: its own, or that of a folder or a family it is in ("port/cemu/", "porpoise*")."""
    if name in listed:
        return name
    wide = [key for key in listed if (key.endswith("/") and name.startswith(key)) or (key.endswith("*") and name.startswith(key[:-1]))]
    return max(wide, key=len) if wide else None


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    parity = json.loads(read("pc/parity.json"))
    wrong = []
    say = wrong.append

    # files
    listed = re.search(r"set\(launcher_sources(.*?)\)", read("pc/CMakeLists.txt"), re.S)[1].split()
    built = {"port/" + name for name in listed}
    # and those built with an emulator's headers, in its tree
    for name in ("cemu", "melonds", "azahar", "porpoise", "eden"):
        built |= {"port/" + name for name in re.findall(r"\$\{(?:PORT|PLAYTENDEUX\}/port)\}?/(\S+?\.cpp)", read(f"pc/{name}/CMakeLists.txt"))}
    used = {kind: set() for kind in parity}
    for path in sources("port"):
        entry = matches(path, parity["files"])
        if path not in built and not entry:
            say(f"files: {path} is not built into the PC app, and pc/parity.json does not say why")
        elif path not in built:
            used["files"].add(entry)
    for path in sorted(built):
        if not os.path.isfile(os.path.join(ROOT, path)):
            say(f"files: pc/CMakeLists.txt names {path}, which is gone")

    # calls
    answers = "\n".join(code(path) for path in sources("pc/src"))
    for path in sorted(built):
        if not os.path.isfile(os.path.join(ROOT, path)):
            continue
        for name in sorted(set(re.findall(r"\b(sce[A-Z]\w+)\s*\(", on_pc(code(path))))):
            if not re.search(rf"\b{name}\s*\(", answers):
                say(f"calls: {path} calls {name}, which pc/src does not answer (port/platform/platform.h is for what both have)")

    # paths: a system's in the registry goes through ps5paths::OnConsole
    for path in sorted(built | {p for p in sources("port", ".h") if re.match(r"port/(app|eden|frontend|libretro|melonds|platform|retro|ui)/", p)}):
        if path == "port/retro/registry.h" or path.startswith("port/retro/runtime/") or not os.path.isfile(os.path.join(ROOT, path)):
            continue
        for line in on_pc(code(path)).split("\n"):
            if "OnConsole(" in line or "ConsoleRoot()" in line or re.search(r'\bTr[A-Z]*\("/', line):
                continue
            for literal in PS5_PATH.findall(re.sub(r'(?:\+|/) "/(?:user|data|system)\b[^"]*"|\{"/cores".*', "", line)):
                entry = matches(f"{path}: {literal}", parity["paths"])
                if entry:
                    used["paths"].add(entry)
                else:
                    say(f"paths: {path} has {literal!r}, a folder of the PS5's: a PC's is ps5paths' or platform's to say")

    # words
    console = table(f"port/lang/{[n for n in os.listdir(os.path.join(ROOT, 'port/lang')) if n == 'de.po'][0]}")
    own = table(f"pc/lang/{SOURCE}.po")
    # said on the PS5 alone, its other platforms' sentence beside it: kOnPs5 ? Tr("...") : Tr("...")
    ps5 = set()
    for path in sorted(built) + sources("port", ".h"):
        if os.path.isfile(os.path.join(ROOT, path)):
            ps5 |= {unquote(m[1]) for m in re.finditer(r"kOnPs5 \? (?:\w+\()*Tr[A-Z]*\((?:\s*\w+,)?\s*" + STRING, code(path))}
    for key in sorted(console):
        texts = [key[1], console[key].get("msgid_plural", "")]
        if any(CONSOLE.search(text) for text in texts) and key not in own and key not in PLAIN and key[1] not in ps5:
            say(f"words: {key[1]!r} names the PS5 or its buttons, and pc/lang/{SOURCE}.po has no words of the PC's for it")
    spoken = set().union(*(said(path) for path in sources("pc/src")))
    alone = {key for key in spoken if key not in console and key not in own}
    needed = set(own) | alone
    for key, entry in sorted(own.items()):
        if "msgid_plural" in entry and "msgstr[1]" not in entry:
            say(f"words: pc/lang/{SOURCE}.po: {key[1]!r} has no words for more than one")
    for path in sources("pc/lang", ".po"):
        language = os.path.basename(path)[:-3]
        if language == SOURCE:
            continue
        has = table(path)
        lacking = sorted(key for key in needed if key not in has or not all(forms(has[key])) and key not in own)
        for key in lacking[:5]:
            say(f"words: {path} lacks {key[1]!r}")
        if len(lacking) > 5:
            say(f"words: {path} lacks {len(lacking) - 5} more")
        for key, entry in has.items():
            source = own.get(key)
            if not source:
                continue
            tokens = [sorted(set(re.findall(r"\[\w+\]|\{\d\}", " ".join(forms(e))))) for e in (source, entry)]
            if tokens[0] != tokens[1]:
                say(f"words: {path}: {key[1]!r} has {tokens[1]} for {tokens[0]}")

    # parity
    found = features()
    for kind, names in found.items():
        for name in names:
            entry = matches(name, parity[kind])
            if not entry:
                say(f"parity: {kind}: {name!r} is new: say in pc/parity.json whether the PC app has it")
            else:
                used[kind].add(entry)
    for kind, entries in parity.items():
        for name, state in entries.items():
            if state.split(":")[0] not in STATES or (state != "done" and not state.partition(":")[2].strip()):
                say(f"parity: {kind}: {name!r} is {state!r}: done, \"not: why\" or \"missing: what\"")
            if name not in used[kind]:
                say(f"parity: {kind}: {name!r} is in pc/parity.json and no longer in the code")

    hidden = set(re.findall(r'"([\w-]+)"', re.search(r"kNot\[\] = \{(.*?)\}", code("pc/src/own_settings.cpp"), re.S)[1]))
    absent = {name for name, state in parity["rows"].items() if state.startswith("not")}
    missing = {name for name, state in parity["rows"].items() if state.startswith("missing")}  # hidden until it does something, or not
    for name in sorted((hidden - missing) ^ absent):
        say(f"parity: rows: {name!r} is " + ("hidden on a PC (HasRow, pc/src/own_settings.cpp), and pc/parity.json does not say why" if name in hidden else
            "not on a PC by pc/parity.json, and shown (HasRow, pc/src/own_settings.cpp)"))

    if "--write" in sys.argv[1:]:
        write(parity, found)
    for line in wrong:
        print("FAIL " + line)
    count = sum(state.startswith("missing") for entries in parity.values() for state in entries.values())
    print(f"pc-check: {len(wrong)} without an answer; {count} entries of pc/parity.json still missing on the PC")
    return 1 if wrong else 0


def write(parity, found):
    titles = {"systems": "Systems", "screens": "Screens", "pages": "Settings pages", "rows": "Settings rows", "menu": "In-game menu", "files": "Parts not built in", "paths": "The PS5's folders"}
    lines = ["# The PC app beside the PS5's", "", "Written by `python3 -B tools/pc-check.py --write` from the code and [pc/parity.json](../pc/parity.json); do not edit it.", ""]
    for kind, title in titles.items():
        names = found.get(kind) or list(parity[kind])
        states = {}
        for name in names:
            state, _, why = parity[kind].get(matches(name, parity[kind]) or "", "missing: not looked at").partition(":")
            states.setdefault((state, why.strip()), []).append(name)
        done = sum(len(n) for (state, _), n in states.items() if state == "done")
        lines += [f"## {title}", "", f"{done} of {len(names)} done." if kind not in ("files", "paths") else f"{len(names)} listed.", ""]
        for (state, why), some in sorted(states.items(), key=lambda item: STATES.index(item[0][0])):
            label = {"done": "Done", "not": "Not on a PC", "missing": "Missing"}[state]
            lines.append(f"- **{label}**{': ' + why if why else ''}: " + ", ".join(f"`{name}`" for name in some))
        lines.append("")
    with open(os.path.join(ROOT, "docs", "PC-PARITY.md"), "w", encoding="utf-8", newline="\n") as out:
        out.write("\n".join(lines).rstrip("\n") + "\n")


if __name__ == "__main__":
    sys.exit(main())
