#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
"""PlayTendeux for PC (docs/DESKTOP.md), by one command on Windows and Linux:

    pc.py build [--debug]   fetch what it needs and build it: build/pc
    pc.py run [ARGS...]     the same, then start it
    pc.py check             what the PC app must have an answer to (tools/pc-check.py)
    pc.py sync [BRANCH]     bring in the newest of the PS5's version (nightly, or BRANCH), check it and build

On Windows the compiler is MSYS2's UCRT64 (https://www.msys2.org, C:\\msys64 or MSYS2_ROOT), with:
    pacman -S --needed git make mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,nasm,pkgconf,python,vulkan-headers,freetype,fmt,zlib,zstd,openssl,curl,libarchive,libpng,libjpeg-turbo,shaderc,boost,pugixml,glm,libusb,hidapi}
On Debian and Ubuntu:
    apt install build-essential cmake ninja-build nasm pkg-config libvulkan-dev libfreetype-dev libfmt-dev zlib1g-dev libzstd-dev libssl-dev \\
      libcurl4-openssl-dev libarchive-dev libpng-dev libturbojpeg0-dev glslc \\
      libboost-program-options-dev libboost-nowide-dev libpugixml-dev libglm-dev libusb-1.0-0-dev libhidapi-dev \\
      libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxkbcommon-dev libwayland-dev libasound2-dev libpulse-dev libudev-dev libdbus-1-dev
"""

import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WINDOWS = os.name == "nt"
# tools/deps.json's items this app is built from: nothing of the PS5's SDK or driver
DEPS = ["cemu", "melonds", "azahar-pc", "dolphin-pc", "porpoise-pc", "eden-pc", "lichii-pc", "glslang", "rapidjson", "reshade", "dr_mp3", "sdl3",
        "imgui", "rcheevos", "libzip", "libretro-common", "libretro-mesen", "libretro-mesen-s", "libretro-mgba", "libretro-beetle-vb",
        "libretro-pokemini", "libretro-parallel-n64", "libretro-gw"] + (["filesystem"] if WINDOWS else [])


def stop(why):
    sys.exit("pc.py: " + why)


def toolchain():
    """The environment to build in: on Windows, MSYS2's UCRT64 first on the PATH."""
    env = dict(os.environ)
    if WINDOWS:
        root = os.environ.get("MSYS2_ROOT", "C:\\msys64")
        tools = os.path.join(root, "ucrt64", "bin")
        if not os.path.isfile(os.path.join(tools, "g++.exe")):
            stop(f"no compiler in {tools}: install MSYS2 (https://www.msys2.org) and the packages above, or set MSYS2_ROOT")
        env["PATH"] = tools + os.pathsep + env["PATH"]
        env["PKG_CONFIG_PATH"] = os.path.join(root, "ucrt64", "lib", "pkgconfig")
    for program in ("cmake", "ninja"):
        if not shutil.which(program, path=env["PATH"]):
            stop(f"{program} is not installed")
    return env


def run(command, env=None):
    print("==> [pc] " + " ".join(command), flush=True)
    if subprocess.run(command, cwd=ROOT, env=env).returncode != 0:
        stop(f"failed: {' '.join(command[:3])}")


def output(*command):
    return subprocess.run(command, cwd=ROOT, check=True, capture_output=True, text=True).stdout.strip()


def libraries(program, env):
    """On Windows, the libraries of MSYS2's the app, its cores and its emulators use, beside it: it starts on a PC without
    MSYS2."""
    folder, source = os.path.dirname(program), os.path.join(os.environ.get("MSYS2_ROOT", "C:\\msys64"), "ucrt64", "bin")
    files = [program]
    for own in ("cores", "eden", "lichii", "retro"):  # (Windows looks in the app's own folder for what these need)
        for at, _, names in os.walk(os.path.join(folder, own)):
            files += [os.path.join(at, name) for name in names if name.endswith(".dll")]
    seen = set()
    while files:
        listed = subprocess.run([shutil.which("objdump", path=env["PATH"]), "-p", files.pop()], check=True, capture_output=True, text=True).stdout
        for name in re.findall(r"DLL Name: (\S+)", listed):
            library = os.path.join(source, name)
            if name.lower() not in seen and os.path.isfile(library):  # Windows' own are not there
                shutil.copy2(library, os.path.join(folder, name))
                files.append(library)
            seen.add(name.lower())


def build(arguments):
    env = toolchain()
    run([sys.executable, "-B", "tools/deps.py", "fetch", *DEPS], env)
    # a build in half of the processor's threads on a computer in use, or as many as PC_JOBS says
    jobs = os.environ.get("PC_JOBS", str(max(2, (os.cpu_count() or 4) * 3 // 4)))
    cmake = shutil.which("cmake", path=env["PATH"])
    run([sys.executable, "-B", "tools/pc-emulators.py", "build"], {**env, "JOBS": jobs})
    run([cmake, "-S", "pc", "-B", "build/pc", "-G", "Ninja", "-DPLAYTENDEUX_DEBUG=" + ("ON" if "--debug" in arguments else "OFF")], env)
    run([cmake, "--build", "build/pc", "-j", jobs], env)
    run([sys.executable, "-B", "tools/pc-cores.py"], {**env, "JOBS": jobs})
    program = os.path.join(ROOT, "build", "pc", "PlayTendeux.exe" if WINDOWS else "playtendeux")
    if WINDOWS:
        libraries(program, env)
    return program


def check():
    run([sys.executable, "-B", "tools/pc-check.py"])


def sync(arguments):
    source = arguments[0] if arguments else "nightly"
    if output("git", "status", "--porcelain", "--untracked-files=no"):
        stop("there are changes not committed here: commit them first")
    before = output("git", "rev-parse", "HEAD")
    if subprocess.run(["git", "merge", "--no-edit", source], cwd=ROOT).returncode != 0:
        stop(f"{source} and the PC app changed the same lines: settle them, commit, then: pc.py check, pc.py build (or git merge --abort)")
    if output("git", "rev-parse", "HEAD") == before:
        print(f"==> [pc] {source} has nothing new")
    else:
        print(output("git", "log", "--oneline", "--no-merges", f"{before}..{source}"))
    check()
    build([])


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in ("build", "run", "check", "sync"):
        sys.exit(__doc__)
    command, arguments = sys.argv[1], sys.argv[2:]
    if command == "build":
        print("==> [pc] built: " + build(arguments))
    elif command == "run":
        program = build([])
        env = toolchain()
        sys.exit(subprocess.run([program, *arguments], env=env).returncode)
    elif command == "check":
        check()
    else:
        sync(arguments)


if __name__ == "__main__":
    main()
