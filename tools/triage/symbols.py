#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""A build's functions, kept as a small map, so triage.py can name the function each crash was in
(docs/CRASH-TRIAGE.md, section 3's symbols). Standard library only, and llvm-nm (or nm) to make a map.

    python3 -B tools/triage/symbols.py make 6.0.0 dist/ps5cemu-v6.0.0.elf
    python3 -B tools/triage/symbols.py make 6.0.0 --nm listing.txt        from `llvm-nm -C -n -S` saved before
    python3 -B tools/triage/symbols.py list
    python3 -B tools/triage/symbols.py name 6.0.0 0x8c40ab12 --handler 0x8c000000 [--own]

A map is build/triage/symbols/<build>-<program>.map.gz: the ELF's code symbols, sorted, and where its crash
handlers are. The eboot is not loaded at the ELF's addresses: a crash report gives its handler's address
(Cemu's handlerDumpingSignal, or Playtendeux's own when Cemu did not run), so the load offset is that less
the handler's place in the ELF, as tools/symbolize-crash.py finds it. An address outside the map's code is
not named: it is another program's, or another build's. The program is the eboot (ps5cemu: Cemu, Azahar,
melonDS and the libretro cores); the Switch's and Switch 2's programs crash in their own reports.
"""

import argparse
import bisect
import gzip
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.dirname(os.path.dirname(HERE))
DEFAULT_FOLDER = os.path.join(REPO_ROOT, "build", "triage", "symbols")
# the crash handlers, as tools/symbolize-crash.py has them
HANDLERS = {"cemu": "handlerDumpingSignal(int, __siginfo*, void*)",
            "port": "(anonymous namespace)::Handler(int, __siginfo*, void*)",
            "hang": "PS5Cemu_HangSignal"}
CODE = set("TtWw")
LINE = re.compile(r"^([0-9a-fA-F]+)(?: ([0-9a-fA-F]+))? ([A-Za-z]) (.+)$")


def nm_tool():
    for name in ("llvm-nm-18", "llvm-nm", "nm"):
        if shutil.which(name):
            return name
    return None


def parse_nm(text):
    """[(address, size, name)] of the code symbols in an nm listing (-C -n, with or without -S), sorted."""
    symbols = []
    for line in text.splitlines():
        m = LINE.match(line.strip())
        if not m or m.group(3) not in CODE:
            continue
        symbols.append((int(m.group(1), 16), int(m.group(2), 16) if m.group(2) else 0, m.group(4)))
    symbols.sort()
    return symbols


def handlers_in(symbols):
    found = {}
    for address, _, name in symbols:
        for kind, handler in HANDLERS.items():
            # the port's handler is local to its file, and may carry an LTO suffix: llvm-nm's " (.llvm.N)",
            # GNU nm's " [clone .llvm.N]"
            if kind not in found and (name == handler or name.startswith((handler + " (", handler + " [", handler + "."))):
                found[kind] = address
    return found


def path_of(build, program="ps5cemu", folder=DEFAULT_FOLDER):
    return os.path.join(folder, f"{re.sub(r'[^\w.-]+', '_', build)}-{program}.map.gz")


def make(build, symbols, program="ps5cemu", folder=DEFAULT_FOLDER, source=""):
    if not symbols:
        raise ValueError("no code symbols: is it the unstripped ELF?")
    last = symbols[-1]
    header = {"build": build, "program": program, "handlers": handlers_in(symbols),
              "text": [symbols[0][0], last[0] + max(last[1], 1)], "symbols": len(symbols), "source": source}
    os.makedirs(folder, exist_ok=True)
    path = path_of(build, program, folder)
    with gzip.open(path + ".new", "wt", encoding="utf-8") as file:
        file.write(json.dumps(header) + "\n")
        for address, size, name in symbols:
            file.write(f"{address:x} {size:x} {name}\n")
    os.replace(path + ".new", path)
    return path, header


class Map:
    def __init__(self, path):
        with gzip.open(path, "rt", encoding="utf-8") as file:
            self.header = json.loads(file.readline())
            self.addresses, self.sizes, self.names = [], [], []
            for line in file:
                address, size, name = line.rstrip("\n").split(" ", 2)
                self.addresses.append(int(address, 16))
                self.sizes.append(int(size, 16))
                self.names.append(name)

    def offset(self, handler, kind):
        """How far above the ELF's addresses the eboot was loaded, from a report's handler address: Cemu's
        ("cemu"), Playtendeux's own ("port") or the hang dump's ("hang")."""
        place = self.header["handlers"].get(kind)
        return None if place is None or handler is None else handler - place

    def name(self, runtime, offset):
        """The function a runtime address is in, or None outside this map's code."""
        if runtime is None or offset is None:
            return None
        address = runtime - offset
        start, end = self.header["text"]
        if not start <= address < end:
            return None
        i = bisect.bisect_right(self.addresses, address) - 1
        if i < 0:
            return None
        if self.sizes[i] and address >= self.addresses[i] + self.sizes[i]:
            return None
        return self.names[i]


_maps = {}


def load(build, program="ps5cemu", folder=DEFAULT_FOLDER):
    """A build's map, or None when none was made."""
    key = (build, program, folder)
    if key not in _maps:
        path = path_of(build, program, folder)
        _maps[key] = Map(path) if os.path.exists(path) else None
    return _maps[key]


def short(name, most=90):
    """A function's name without its arguments, for a summary's line."""
    name = re.sub(r"\(.*\)( const)?$", "", name)
    return name if len(name) <= most else "…" + name[-most + 1:]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    m = sub.add_parser("make", help="a build's map, from its unstripped ELF or a saved nm listing")
    m.add_argument("build", help="the app version (6.0.0) or commit the reports carry")
    m.add_argument("elf", nargs="?", help="the build's unstripped ELF (dist/ps5cemu-vVERSION.elf)")
    m.add_argument("--nm", help="an nm listing (-C -n -S) instead of the ELF")
    m.add_argument("--program", default="ps5cemu")
    sub.add_parser("list", help="the maps made")
    n = sub.add_parser("name", help="one address's function")
    n.add_argument("build")
    n.add_argument("address")
    n.add_argument("--handler", required=True, help="the handler's address the report gives")
    n.add_argument("--own", action="store_true", help="Playtendeux's own handler, not Cemu's")
    parser.add_argument("--folder", default=DEFAULT_FOLDER)
    args = parser.parse_args(argv)

    if args.command == "make":
        if args.nm:
            with open(args.nm, encoding="utf-8", errors="replace") as file:
                text, source = file.read(), os.path.basename(args.nm)
        elif args.elf:
            tool = nm_tool()
            if not tool:
                print("symbols: llvm-nm-18, llvm-nm or nm is needed (or --nm with a saved listing)", file=sys.stderr)
                return 1
            done = subprocess.run([tool, "-C", "-n", "-S", "--defined-only", args.elf], capture_output=True, text=True)
            if done.returncode:
                print(f"symbols: {tool} could not read {args.elf}: {done.stderr.strip()[:200]}", file=sys.stderr)
                return 1
            with open(args.elf, "rb") as file:
                source = os.path.basename(args.elf) + " sha256:" + hashlib.sha256(file.read()).hexdigest()[:16]
            text = done.stdout
        else:
            parser.error("make: the ELF, or --nm")
        try:
            path, header = make(args.build, parse_nm(text), args.program, args.folder, source)
        except ValueError as error:
            print(f"symbols: {error}", file=sys.stderr)
            return 1
        missing = [k for k in ("cemu", "port") if k not in header["handlers"]]
        print(f"symbols: {header['symbols']} functions of {args.build} in {os.path.relpath(path)} "
              f"({os.path.getsize(path) / 1e6:.1f} MB)" + (f"; no {' or '.join(missing)} handler, so those crashes can't be placed" if missing else ""))
        return 0
    if args.command == "list":
        for name in sorted(os.listdir(args.folder)) if os.path.isdir(args.folder) else []:
            if name.endswith(".map.gz"):
                header = Map(os.path.join(args.folder, name)).header
                print(f"{header['build']} ({header['program']}): {header['symbols']} functions, handlers "
                      f"{', '.join(sorted(header['handlers']))}, from {header.get('source') or '?'}")
        return 0
    if args.command == "name":
        found = load(args.build, folder=args.folder)
        if not found:
            print(f"symbols: no map for {args.build} (symbols.py make)", file=sys.stderr)
            return 1
        offset = found.offset(int(args.handler, 16), "port" if args.own else "cemu")
        if offset is None:
            print("symbols: this map has no such handler", file=sys.stderr)
            return 1
        print(found.name(int(args.address, 16), offset) or "outside the eboot's code (another program's, or another build's)")
        return 0
    return 0


if __name__ == "__main__":
    sys.exit(main())
