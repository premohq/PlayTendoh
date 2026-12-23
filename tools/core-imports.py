#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""What the emulators loaded as core files (port/ps5/core_loader.h) import from the app.

The console has no dynamic loader a title may use, so the app has a table of every name a core may
import. port/ps5/core_imports.txt lists them, one a line: its kind (FUNC, OBJECT or NOTYPE), its name,
and "weak" when no core needs it. The build makes the table from it, so it links with no core built.

  tools/core-imports.py add CORE.so...       put what these cores import into the list
  tools/core-imports.py check CORE.so...     name what they import that the list has not (exits 1)
  tools/core-imports.py generate OUT.cpp     write the table (port/CMakeLists.txt runs it)

--list FILE uses another list. From Porpoise X's tools/core-imports.py (Mihawk's, from his PS5 RetroArch).
"""
import argparse
import re
import subprocess
import sys
from pathlib import Path

LIST = Path(__file__).resolve().parent.parent / "port/ps5/core_imports.txt"
KINDS = ("FUNC", "OBJECT", "NOTYPE")
HEADER = """\
# What a core file may import from the app, bound by name (tools/core-imports.py, which adds a core's:
# python3 -B tools/core-imports.py add CORE.so). Kept sorted; a "weak" name may be missing from the app.
"""

# The names bound to the app's own functions for cores rather than to what the name links to. All others
# are what the app's own calls to them reach: tools/link.sh wraps and binds the C library's for the console
# (files on network shares, the heap, what a title is refused), and that holds for this table's too.
ALIASES = {
    # port/ps5/core_threads.cpp: libkernel cannot place a thread asked for from a core's code
    "pthread_create": "ps5_core_pthread_create",
    "pthread_key_create": "ps5_core_pthread_key_create",
    "pthread_key_delete": "ps5_core_pthread_key_delete",
    "pthread_getspecific": "ps5_core_pthread_getspecific",
    "pthread_setspecific": "ps5_core_pthread_setspecific",
    # and its thread_local destructors are run while its code is there, before anything else of the thread's
    # goes (the ps5_ names: Porpoise's own, from a newer platform layer than the app's)
    "__cxa_thread_atexit_impl": "ps5_core_thread_atexit",
    "ps5___cxa_thread_atexit_impl": "ps5_core_thread_atexit",
    "pthread_exit": "ps5_core_pthread_exit",
    "ps5_pthread_exit": "ps5_core_pthread_exit",
    # port/ps5/core_loader.cpp: the console's, and dlopen(NULL), the process's own names
    "dlopen": "ps5_cores_dlopen",
    "dlsym": "ps5_cores_dlsym",
    "dlclose": "ps5_cores_dlclose",
    "dlerror": "ps5_cores_dlerror",
}


def imports_of(core):
    """Each name a core leaves undefined: (kind, whether it is weak)."""
    found = {}
    symbols = subprocess.run(["readelf", "--dyn-syms", "-W", str(core)], check=True, capture_output=True, text=True).stdout
    for line in symbols.splitlines():
        fields = line.split()
        if len(fields) < 8 or fields[6] != "UND":
            continue
        kind, bind, name = fields[3], fields[4], fields[7].split("@")[0]
        if kind not in KINDS or not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name):
            sys.exit(f"{core}: {name} ({kind}) is not an import the loader takes")
        found[name] = (kind, bind == "WEAK")
    return found


def read_list(path):
    names = {}
    if not path.exists():
        return names
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        fields = line.split("#")[0].split()
        if not fields:
            continue
        if len(fields) not in (2, 3) or fields[0] not in KINDS or (len(fields) == 3 and fields[2] != "weak"):
            sys.exit(f"{path}:{number}: not KIND NAME [weak]: {line}")
        if fields[1] in names:
            sys.exit(f"{path}:{number}: {fields[1]} twice")
        names[fields[1]] = (fields[0], len(fields) == 3)
    return names


def add(path, cores):
    names = read_list(path)
    before = len(names)
    for core in cores:
        for name, (kind, weak) in imports_of(core).items():
            known = names.get(name)
            # a linker leaves out what a symbol is when it only saw it called: a core that knows says
            if known and "NOTYPE" not in (kind, known[0]) and kind != known[0]:
                sys.exit(f"{core}: {name} is {kind} here and {known[0]} in the list")
            if known:
                kind, weak = known[0] if kind == "NOTYPE" else kind, weak and known[1]
            names[name] = (kind, weak)
    lines = [f"{kind} {name}{' weak' if weak else ''}" for name, (kind, weak) in sorted(names.items())]
    path.write_text(HEADER + "\n".join(lines) + "\n", encoding="utf-8")
    print(f"{path.name}: {len(names)} imports, {len(names) - before} new")


def check(path, cores):
    names = read_list(path)
    missing = 0
    for core in cores:
        lacks = sorted(name for name, (_, weak) in imports_of(core).items() if name not in names and not weak)
        if lacks:
            print(f"{core}: not in {path.name}: {', '.join(lacks)}", file=sys.stderr)
        missing += len(lacks)
    return 1 if missing else 0


def generate(path, out):
    names = sorted(read_list(path).items())  # by code point, as strcmp orders them
    lines = ["// Made by tools/core-imports.py from port/ps5/core_imports.txt: change that, not this.",
             '#include "ps5/core_loader.h"', "", "#include <algorithm>", "#include <cstring>", "",
             "// declared as they link, whatever their types: only their addresses are taken"]
    for index, (name, (kind, weak)) in enumerate(names):
        what = f"void core_import_{index}()" if kind == "FUNC" else f"char core_import_{index}[]"
        lines.append(f'extern "C" {what} asm("{ALIASES.get(name, name)}"){" __attribute__((weak))" if weak else ""};')
    lines += ["", "namespace", "{", "\tstruct Import", "\t{", "\t\tconst char* name;", "\t\tvoid* address;", "\t};",
              "\t// sorted by name", "\tconst Import kImports[] = {"]
    lines += [f'\t\t{{"{name}", reinterpret_cast<void*>(&core_import_{index})}},' for index, (name, _) in enumerate(names)]
    lines += ['\t\t{"\\x7f", nullptr}, // past every name, so the table is never empty', "\t};", "}", "",
              'extern "C" void* ps5_core_import(const char* name)', "{",
              "\tconst Import* const end = std::end(kImports);",
              "\tconst Import* const at = std::lower_bound(std::begin(kImports), end, name,",
              "\t\t[](const Import& import, const char* wanted) { return std::strcmp(import.name, wanted) < 0; });",
              "\treturn at != end && std::strcmp(at->name, name) == 0 ? at->address : nullptr;", "}", ""]
    text = "\n".join(lines).replace("#include <cstring>", "#include <cstring>\n#include <iterator>", 1)
    out = Path(out)
    if not out.exists() or out.read_text(encoding="utf-8") != text:
        out.write_text(text, encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--list", type=Path, default=LIST, help="the list (port/ps5/core_imports.txt)")
    parser.add_argument("command", choices=("add", "check", "generate"))
    parser.add_argument("files", nargs="+")
    options = parser.parse_args()
    if options.command == "add":
        add(options.list, options.files)
    elif options.command == "check":
        return check(options.list, options.files)
    elif len(options.files) != 1:
        parser.error("generate takes one file to write")
    else:
        generate(options.list, options.files[0])
    return 0


if __name__ == "__main__":
    sys.exit(main())
