#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
"""PlayTendeux for PC (docs/DESKTOP.md), by one command on Windows and Linux:

    pc.py build [--debug]   fetch what it needs and build it: build/pc
    pc.py run [ARGS...]     the same, then start it
    pc.py check             what the PC app must have an answer to (tools/pc-check.py)
    pc.py sync [BRANCH]     bring in the newest of the PS5's version (nightly, or BRANCH), check it and build

On Windows the compiler is MSYS2's UCRT64 (https://www.msys2.org, C:\\msys64 or MSYS2_ROOT), with:
    pacman -S --needed git mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,pkgconf,python,vulkan-headers,freetype,fmt,zlib,zstd,openssl,curl,libjpeg-turbo,shaderc}
On Debian and Ubuntu:
    apt install build-essential cmake ninja-build pkg-config libvulkan-dev libfreetype-dev libfmt-dev zlib1g-dev libturbojpeg0-dev glslc \\
      libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxkbcommon-dev libwayland-dev libasound2-dev libpulse-dev libudev-dev libdbus-1-dev
"""

import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WINDOWS = os.name == "nt"
# tools/deps.json's items this app is built from: nothing of the PS5's SDK or driver
DEPS = ["rapidjson", "reshade", "dr_mp3", "sdl3", "imgui", "rcheevos", "libzip", "libretro-common"] + (["filesystem"] if WINDOWS else [])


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


def build(arguments):
    env = toolchain()
    run([sys.executable, "-B", "tools/deps.py", "fetch", *DEPS], env)
    # a build in half of the processor's threads on a computer in use, or as many as PC_JOBS says
    jobs = os.environ.get("PC_JOBS", str(max(2, (os.cpu_count() or 4) * 3 // 4)))
    cmake = shutil.which("cmake", path=env["PATH"])
    run([cmake, "-S", "pc", "-B", "build/pc", "-G", "Ninja", "-DPLAYTENDEUX_DEBUG=" + ("ON" if "--debug" in arguments else "OFF")], env)
    run([cmake, "--build", "build/pc", "-j", jobs], env)
    return os.path.join(ROOT, "build", "pc", "PlayTendeux.exe" if WINDOWS else "playtendeux")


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
