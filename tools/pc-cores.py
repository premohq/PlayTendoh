#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
"""The libretro cores of the PC app (docs/DESKTOP.md): each as its own project builds it for a PC, by its own
Makefile or CMakeLists.txt with its own flags, from the commit tools/deps.json pins.

    pc-cores.py [CORE...]     every core (or those), into build/pc/cores as <core>_libretro.dll or .so

The PS5's app links its cores in one program (tools/build-libretro.py) and needs patches for that, for the
console's memory and for its SDK. A PC's app loads each as a library, for one game, and lets go of it after: of
patches/libretro only those in KEPT come along, which are something Playtendeux's own screens use.
"""

import concurrent.futures
import glob
import hashlib
import io
import os
import re
import shutil
import subprocess
import sys
import tarfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEPS = os.path.join(ROOT, ".deps", "libretro")
WORK = os.path.join(ROOT, "build", "pc-cores")
OUT = os.path.join(ROOT, "build", "pc", "cores")
WINDOWS = sys.platform == "win32"
PLATFORM = "win" if WINDOWS else "unix"
LIBRARY = "_libretro" + (".dll" if WINDOWS else ".so")

# a core's name in the registry (ps5retro::kSystems): its folder in .deps/libretro, its Makefile in it, what make is given
MAKE = {
    "mesen": ("Mesen", "Libretro", []),
    "mesens": ("Mesen-S", "Libretro", []),
    "beetlevb": ("beetle-vb-libretro", ".", []),
    "pokemini": ("PokeMini", ".", []),
    "gw": ("gw-libretro", ".", []),
    # its own recompiler; its picture from Angrylion's renderer, on as many threads as the PC has
    "paralleln64": ("parallel-n64", ".", ["WITH_DYNAREC=x86_64", "HAVE_OPENGL=0", "HAVE_PARALLEL=0", "HAVE_PARALLEL_RSP=0", "HAVE_THR_AL=1"]),
}
CMAKE = {
    "mgba": ("mgba", ["BUILD_LIBRETRO=ON", "BUILD_QT=OFF", "BUILD_SDL=OFF", "BUILD_SHARED=OFF", "BUILD_STATIC=OFF", "SKIP_LIBRARY=ON",
                      "USE_FFMPEG=OFF", "USE_DISCORD_RPC=OFF", "USE_LUA=OFF", "ENABLE_SCRIPTING=OFF"]),
}
KEPT = {
    "Mesen": ["0002-Libretro-the-controller-in-each-port-as-an-input-descriptor.patch"],
    "Mesen-S": ["0002-Sufami-Turbo-its-games-in-slot-A-backported-from-Mesen-2.patch"],
    "mgba": ["0002-Libretro-an-e-Reader-card-queued-for-the-next-scan.patch"],
}
# a call of those patches the library has to name for the app: on Windows only what says so is
NAMED = {
    "mgba": ("src/platform/libretro/libretro.c", "\nbool retro_ereader_queue_card(", "\nRETRO_API bool retro_ereader_queue_card("),
}


def run(command, folder, env):
    command = [shutil.which(command[0], path=env["PATH"]) or command[0]] + command[1:]
    done = subprocess.run(command, cwd=folder, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
    if done.returncode:
        raise RuntimeError(f"{' '.join(command[:3])}... in {folder}:\n" + "\n".join(done.stdout.splitlines()[-40:]))
    return done.stdout


def tools():
    """The environment a core builds in: on Windows MSYS2's (its UCRT64 compiler, its make and sh)"""
    env = dict(os.environ)
    if WINDOWS:
        msys = os.environ.get("MSYS2_ROOT", "C:/msys64")
        env["PATH"] = os.pathsep.join([msys + "/ucrt64/bin", msys + "/usr/bin", env["PATH"]])
        env["MSYSTEM"] = "UCRT64"
    for name in ("make", "cmake", "ninja"):
        if not shutil.which(name, path=env["PATH"]):
            raise RuntimeError(f"{name} is needed to build the cores" + (" (MSYS2: pacman -S make)" if WINDOWS else ""))
    return env


def build(name, jobs, env):
    folder = (MAKE.get(name) or CMAKE[name])[0]
    checkout = os.path.join(DEPS, folder)
    if not os.path.isdir(os.path.join(checkout, ".git")):
        raise RuntimeError(f".deps/libretro/{folder} is missing: python tools/deps.py fetches it")
    commit = subprocess.run(["git", "-C", checkout, "rev-parse", "HEAD"], check=True, capture_output=True, text=True).stdout.strip()
    patches = [os.path.join(ROOT, "patches", "libretro", folder, patch) for patch in KEPT.get(folder, [])]
    recipe = repr((commit, MAKE.get(name), CMAKE.get(name), NAMED.get(folder)))
    made = hashlib.sha256(recipe.encode() + b"".join(open(p, "rb").read() for p in patches)).hexdigest()
    library, stamp = os.path.join(OUT, name + LIBRARY), os.path.join(WORK, name + ".stamp")
    if os.path.isfile(library) and os.path.isfile(stamp) and open(stamp).read() == made:
        return f"{name}: up to date"

    # its sources in a folder of their own: the PS5's build has other patches on the checkout
    source = os.path.join(WORK, folder)
    shutil.rmtree(source, ignore_errors=True)
    os.makedirs(source)
    os.makedirs(OUT, exist_ok=True)
    archive = subprocess.run(["git", "-C", checkout, "-c", "core.autocrlf=false", "archive", "HEAD"], check=True, capture_output=True).stdout
    with tarfile.open(fileobj=io.BytesIO(archive)) as tar:
        tar.extractall(source, filter="data")
    if patches:
        run(["git", "init", "-q"], source, env)  # git apply leaves out, without a word, what is in another repository's folder
    for patch in patches:
        run(["git", "apply", patch], source, env)
    if folder in NAMED:
        file, was, now = NAMED[folder]
        with open(os.path.join(source, file), encoding="utf-8", newline="") as text:
            old = text.read()
        if old.count(was) != 1:
            raise RuntimeError(f"{file} has no{was.replace(chr(10), ' ')}...) to name")
        with open(os.path.join(source, file), "w", encoding="utf-8", newline="") as text:
            text.write(old.replace(was, now))

    if name in MAKE:
        _, at, options = MAKE[name]
        run(["make", f"-j{jobs}", f"platform={PLATFORM}", f'GIT_VERSION=" {commit[:7]}"'] + options, os.path.join(source, at), env)
        found = glob.glob(os.path.join(source, at, "*" + LIBRARY))
    else:
        out = os.path.join(source, "build-pc")
        run(["cmake", "-S", source, "-B", out, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release"] + ["-D" + o for o in CMAKE[name][1]], source, env)
        run(["cmake", "--build", out, "-j", str(jobs)], source, env)
        found = glob.glob(os.path.join(out, "**", "*" + LIBRARY), recursive=True)
    found = [file for file in found if os.path.basename(file) == name + LIBRARY] or found  # Mesen-S makes a second, named as here
    if len(found) != 1:
        raise RuntimeError(f"{name}: its build made {found or 'no library'}")
    shutil.copyfile(found[0], library)
    # its licence beside it, for the packages
    for licence in sorted(os.listdir(source)):
        if re.match(r"(licen[cs]e|copying)", licence, re.I):
            shutil.copyfile(os.path.join(source, licence), os.path.join(OUT, f"{name}-{licence}"))
    with open(stamp, "w") as file:
        file.write(made)
    return f"{name}: {os.path.getsize(library) // 1024} KB"


def main():
    names = sys.argv[1:] or [*MAKE, *CMAKE]
    unknown = [name for name in names if name not in MAKE and name not in CMAKE]
    if unknown:
        sys.exit(f"pc-cores: no such core: {', '.join(unknown)} ({', '.join([*MAKE, *CMAKE])})")
    env, failed = tools(), 0
    jobs = int(os.environ.get("JOBS") or os.cpu_count() or 4)
    with concurrent.futures.ThreadPoolExecutor(2) as two:  # the small ones beside a large one
        for name, one in [(name, two.submit(build, name, max(1, jobs // min(2, len(names))), env)) for name in names]:
            try:
                print("==> [core]", one.result(), flush=True)
            except (RuntimeError, OSError, subprocess.CalledProcessError) as error:
                print(f"==> [core] {name} FAILED: {error}", file=sys.stderr, flush=True)
                failed += 1
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
