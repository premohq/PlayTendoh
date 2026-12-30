#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
"""The emulators of the PC app (docs/DESKTOP.md) that are not libretro cores (tools/pc-cores.py), as libraries the
app links, in build/pc-emulators:

    pc-emulators.py build [NAME...]   their sources made ready (below), then built with the app's files that use them
    pc-emulators.py export NAME       patches/NAME-pc written from what was changed in build/pc-emulators/NAME's folder

An emulator's sources are its own project's at the commit tools/deps.json pins, with those of the PS5's patches
(patches/NAME) that make it the app's or fix a game, and patches/NAME-pc on top: what a PC needs instead. The PS5's
patches that are its hardware's alone are left out here (without) or lie under its own #ifdef. So a change to the
PS5's patches is in the next build here. Only the files that differ are written, and built again.
"""

import json
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEPS = os.path.join(ROOT, ".deps")
WORK = os.path.join(ROOT, "build", "pc-emulators")
WINDOWS = os.name == "nt"


def slashes(path):
    return path.replace("\\", "/")


HEADERS = slashes(os.path.join(WORK, "include"))  # on Windows, the app's std::filesystem (pc/windows/filesystem.cmake)
WORDS = slashes(os.path.join(ROOT, "pc", "compat", "windows"))
VULKAN = slashes(os.path.join(DEPS, "Cemu", "dependencies", "Vulkan-Headers", "include"))

# checkout: its folder in .deps; patches: the PS5's folder of them in patches/, or files of another checkout; sources: where
# a file of the PC's own in it is; source: its CMakeLists.txt, where that is the app's
# PC_DEBUG=1: with the frame grabs (port/devloop/grab.h), as the app's own PLAYTENDEUX_DEBUG
DEBUG = "PLAYTENDEUX_DEBUG=" + ("ON" if os.environ.get("PC_DEBUG") == "1" else "OFF")

# Eden and Lichii, which is Eden's code further on, with the app's one front end for both
SWITCH = ["ENABLE_WERROR=OFF", "ENABLE_OPENGL=OFF", "ENABLE_CUBEB=ON", "ENABLE_LIBUSB=OFF", "ENABLE_WEB_SERVICE=OFF", "ENABLE_UPDATE_CHECKER=OFF",
          "ENABLE_WIFI_SCAN=OFF", "ENABLE_LTO=OFF", "USE_CCACHE=OFF", "VulkanHeaders_FORCE_BUNDLED=ON", "VulkanUtilityLibraries_FORCE_BUNDLED=ON",
          "EDEN_EXTERNAL_FRONTEND=" + slashes(os.path.join(ROOT, "pc", "eden")), "IMGUI=" + slashes(os.path.join(WORK, "Cemu", "dependencies", "imgui")),
          "FILESYSTEM_INCLUDE=" + HEADERS, DEBUG] + ([] if WINDOWS else ["CMAKE_POSITION_INDEPENDENT_CODE=ON"])

EMULATORS = {
    "cemu": {
        "checkout": "Cemu",
        "patches": "cemu", "without": [], "target": "PlaytendeuxCemu", "needs": ["glslang"],
        "options": ["CEMU_PLAYTENDEUX=ON", "CEMU_PS5_PORT_DIR=" + slashes(os.path.join(ROOT, "port")), "ENABLE_VCPKG=OFF", "ENABLE_WXWIDGETS=OFF",
                    "ENABLE_OPENGL=OFF", "ENABLE_CUBEB=OFF", "ENABLE_SDL=OFF", "ENABLE_DISCORD_RPC=OFF", "ALLOW_PORTABLE=OFF",
                    "CMAKE_PREFIX_PATH=" + slashes(os.path.join(WORK, "glslang")), "RapidJSON_DIR=" + slashes(os.path.join(WORK, "cmake"))],
        # its posix.h reads the app's std::filesystem before anything else
        "flags": [f"-isystem {WORDS}", f"-isystem {HEADERS}"] if WINDOWS else [],
    },
    "melonds": {
        "checkout": "melonDS",
        # its own memory for the recompiler's code, and its own fast memory
        "patches": "melonds", "without": ["0002-"], "target": "PlaytendeuxMelonDS", "needs": [],
        "options": ["BUILD_QT_SDL=OFF", "ENABLE_OGLRENDERER=OFF", "ENABLE_GDBSTUB=OFF", "ENABLE_LTO_RELEASE=OFF",
                    "MELONDS_EXTERNAL_FRONTEND=" + slashes(os.path.join(ROOT, "pc", "melonds")), "VULKAN_INCLUDE=" + VULKAN,
                    "FILESYSTEM_INCLUDE=" + HEADERS],
        "flags": [],
    },
    "azahar": {
        "checkout": "azahar",
        # its upstream's own dynarmic; what is left of the PS5's is under its own #ifdef, or for every system
        "patches": "azahar", "without": [], "target": "PlaytendeuxAzahar", "needs": ["glslang"],
        "options": ["ENABLE_QT=OFF", "ENABLE_SDL2=OFF", "ENABLE_LIBRETRO=OFF", "ENABLE_TESTS=OFF", "ENABLE_ROOM=OFF", "ENABLE_ROOM_STANDALONE=OFF",
                    "ENABLE_WEB_SERVICE=OFF", "ENABLE_SCRIPTING=OFF", "ENABLE_GDBSTUB=OFF", "ENABLE_CUBEB=OFF", "ENABLE_OPENAL=OFF", "ENABLE_LIBUSB=OFF",
                    "ENABLE_DISCORD_RPC=OFF", "ENABLE_OPENGL=OFF", "ENABLE_VULKAN=ON", "ENABLE_SOFTWARE_RENDERER=OFF", "ENABLE_BUILTIN_KEYBLOB=ON",
                    "ENABLE_LTO=OFF", "CITRA_USE_PRECOMPILED_HEADERS=OFF", "CITRA_WARNINGS_AS_ERRORS=OFF", "USE_SYSTEM_FMT=ON",
                    "USE_SYSTEM_GLSLANG=ON", "USE_SYSTEM_ZSTD=ON", "USE_SYSTEM_OPENSSL=ON", "CMAKE_PREFIX_PATH=" + slashes(os.path.join(WORK, "glslang")),
                    "AZAHAR_EXTERNAL_FRONTEND=" + slashes(os.path.join(ROOT, "pc", "azahar")), "FILESYSTEM_INCLUDE=" + HEADERS, DEBUG],
        "flags": [],
    },
    # Switch: a library the app loads (pc/eden), its own code nowhere but in it
    "eden": {
        "checkout": "eden-nx2", "folder": "eden", "patches": [], "target": "eden_core", "needs": [],
        "options": ["ENABLE_QT=OFF", "YUZU_CMD=OFF", "YUZU_ROOM=OFF", "YUZU_ROOM_STANDALONE=OFF", "YUZU_TESTS=OFF", "YUZU_CRASH_DUMPS=OFF",
                    "YUZU_USE_BUNDLED_FFMPEG=ON", *SWITCH],
        "flags": [],
    },
    # Switch 2: Lichii, Eden's code further on, with the same files of the app's. Without what is NVIDIA's own (its
    # compiler is Microsoft's alone) and its online services
    "lichii": {
        "checkout": "lichii", "patches": [], "target": "eden_core", "needs": [],
        "options": ["ENABLE_NVIDIA_DLSS=OFF", "ENABLE_FLYHIGH=OFF", "ENABLE_RENHDRUM=OFF", "ENABLE_QT=OFF", "LICHII_CMD=OFF", "LICHII_ROOM=OFF", "LICHII_ROOM_STANDALONE=OFF",
                    "LICHII_TESTS=OFF", "LICHII_CRASH_DUMPS=OFF", "LICHII_USE_BUNDLED_FFMPEG=ON", "EDEN_LIBRARY=lichii_core", *SWITCH],
        "flags": [],
    },
    # GameCube and Wii: Dolphin as its libretro core, a library Porpoise X loads, with Porpoise X's own patches to it
    "dolphin": {
        "checkout": "dolphin", "sources": "Source",
        "patches": [("Porpoise-X", "patches/dolphin/ps5-port.patch"), ("Porpoise-X", "patches/dolphin/gba-link.patch")],
        "target": "dolphin_libretro", "needs": [],
        "options": ["LIBRETRO=ON", "ENABLE_X11=OFF", "ENABLE_EGL=OFF", "USE_SYSTEM_LIBS=OFF", "USE_MGBA=OFF", "ENABLE_LLVM=OFF", "ENCODE_FRAMEDUMPS=OFF",
                    "USE_UPNP=OFF", "ENABLE_SDL=OFF", "ENABLE_CLI_TOOL=OFF", "ENABLE_TESTS=OFF", "ENABLE_QT=OFF", "ENABLE_AUTOUPDATE=OFF",
                    "ENABLE_ANALYTICS=OFF", "USE_DISCORD_PRESENCE=OFF", "USE_RETRO_ACHIEVEMENTS=ON"],
        "flags": [],
    },
    # and Porpoise X, which plays them, a library the app loads (pc/porpoise)
    "porpoise": {
        "checkout": "Porpoise-X", "patches": [], "target": "porpoise_core", "needs": [],
        "source": os.path.join(ROOT, "pc", "porpoise"),
        "options": ["PORPOISE=" + slashes(os.path.join(WORK, "Porpoise-X")), "VULKAN_INCLUDE=" + VULKAN, DEBUG],
        "flags": [],
    },
}


class Sources:
    """An emulator's sources in build/pc-emulators, a repository of their own beside .deps' checkout."""

    def __init__(self, name):
        self.name = name
        self.emulator = EMULATORS[name]
        self.checkout = os.path.join(DEPS, self.emulator["checkout"])
        self.folder = os.path.join(WORK, self.emulator.get("folder") or os.path.basename(self.emulator["checkout"]))
        self.patch = os.path.join(ROOT, "patches", name + "-pc", "0001-PC-the-libraries-of-PlayTendeux-for-PC.patch")
        with open(os.path.join(ROOT, "tools", "deps.json"), encoding="utf-8") as file:
            item = next(item for item in json.load(file)["items"] if item.get("path") == ".deps/" + self.emulator["checkout"])
        # an archive's has no commit: it is made one in the repository here
        self.pin, submodules = item.get("commit") or "refs/tags/" + item["sha256"][:12], item.get("submodules", [])
        # one inside another comes with it
        self.submodules = [name for name in submodules if not any(name.startswith(other + "/") for other in submodules)]

    def git(self, *arguments, env=None, given=None):
        done = subprocess.run(["git", "-c", "core.autocrlf=false", "-c", "core.filemode=false", "-C", self.folder, *arguments], env=env, input=given,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        if done.returncode:
            sys.exit(f"pc-emulators: {self.name}: git {' '.join(arguments[:3])}: {done.stderr.decode(errors='replace').strip()}")
        return done.stdout

    def tree(self, own=False):
        """The pinned commit with the PS5's patches a PC has too, and the PC's own or not, as a tree."""
        patches = self.emulator["patches"]
        if isinstance(patches, str):
            folder = os.path.join(ROOT, "patches", patches)
            patches = [os.path.join(folder, name) for name in sorted(os.listdir(folder))
                       if name.endswith(".patch") and not name.startswith(tuple(self.emulator["without"]) or ("-",))]
        else:
            # as they were committed: a checkout of Windows' may have them with its own line ends
            patches = [subprocess.run(["git", "-C", os.path.join(DEPS, checkout), "show", "HEAD:" + name], stdout=subprocess.PIPE, check=True).stdout
                       for checkout, name in patches]
        if own and os.path.isfile(self.patch):
            patches.append(self.patch)
        index = os.path.join(WORK, self.name + ".index")
        env = {**os.environ, "GIT_INDEX_FILE": index}
        if os.path.exists(index):
            os.remove(index)
        self.git("read-tree", self.pin, env=env)
        for patch in patches:
            given = patch if isinstance(patch, bytes) else None
            self.git("apply", "--cached", "--whitespace=nowarn", "-" if given else patch, env=env, given=given)
        made = self.git("write-tree", env=env).decode().strip()
        os.remove(index)
        return made

    def archive(self):
        """An archive's files, as a commit of the repository here."""
        if subprocess.run(["git", "-C", self.folder, "rev-parse", "-q", "--verify", self.pin], capture_output=True).returncode == 0:
            return
        index = os.path.join(WORK, self.name + ".index")
        env = {**os.environ, "GIT_INDEX_FILE": index, "GIT_WORK_TREE": self.checkout, "GIT_DIR": os.path.join(self.folder, ".git")}
        self.git("add", "-A", "-f", ".", env=env)
        made = self.git("write-tree", env=env).decode().strip()
        os.remove(index)
        commit = self.git("-c", "user.name=playtendeux", "-c", "user.email=playtendeux@localhost", "commit-tree", made, "-m", f"{self.name}'s archive").decode().strip()
        self.git("update-ref", self.pin, commit)

    def ready(self):
        archive = self.pin.startswith("refs/tags/")
        if not os.path.isdir(os.path.join(self.folder, ".git")):
            shutil.rmtree(self.folder, ignore_errors=True)
            os.makedirs(WORK, exist_ok=True)
            if archive:
                subprocess.run(["git", "init", "-q", self.folder], check=True)
            else:
                subprocess.run(["git", "clone", "-q", "--no-checkout", self.checkout, self.folder], check=True)
        if archive:
            self.archive()
        elif subprocess.run(["git", "-C", self.folder, "cat-file", "-e", self.pin + "^{commit}"], capture_output=True).returncode:
            self.git("fetch", "-q", slashes(self.checkout), self.pin)
        wanted = self.tree(own=True)
        has = subprocess.run(["git", "-C", self.folder, "rev-parse", "-q", "--verify", "refs/heads/playtendeux^{tree}"], capture_output=True, text=True).stdout.strip()
        if has and self.git("status", "--porcelain", "--untracked-files=no", "--ignore-submodules=all").strip():
            # someone is at work in it: theirs is what is built, unless the patches moved under it
            if has != wanted:
                sys.exit(f"pc-emulators: {self.folder} has changes of its own, and the patches are not what it was made from:\n"
                         f"pc-emulators.py export {self.name} keeps them, git checkout there lets go of them")
            print(f"==> [{self.name}] built with the changes in {os.path.relpath(self.folder, ROOT)}, not exported yet", flush=True)
        elif has != wanted:
            commit = self.git("-c", "user.name=playtendeux", "-c", "user.email=playtendeux@localhost", "commit-tree", wanted, "-p", self.pin,
                              "-m", f"{self.name} as PlayTendeux for PC builds it").decode().strip()
            self.git("checkout", "-q", "-B", "playtendeux", commit)
        for name in self.submodules:
            if not os.path.isdir(os.path.join(self.folder, name)) or not os.listdir(os.path.join(self.folder, name)):
                whole = "\\\\?\\" if WINDOWS else ""  # paths longer than Windows' 260 characters
                shutil.copytree(whole + os.path.normpath(os.path.join(self.checkout, name)), whole + os.path.normpath(os.path.join(self.folder, name)),
                                dirs_exist_ok=True, ignore=shutil.ignore_patterns(".git"))

    def export(self):
        """What was changed there, as the PC's patch; the branch then has it."""
        self.git("add", "-u")
        self.git("add", "-A", "--", self.emulator.get("sources", "src"))
        made = self.git("diff", "--cached", "--no-color", "--full-index", "--binary", "--ignore-submodules=all", self.tree())
        os.makedirs(os.path.dirname(self.patch), exist_ok=True)
        with open(self.patch, "wb") as file:
            file.write(f"PlayTendeux for PC: what its build of {self.name} needs beside the PS5's patches, and of its own.\n"
                       f"Written by tools/pc-emulators.py export {self.name}; under the licence of the files it changes.\n\n".encode() + made)
        self.git("-c", "user.name=playtendeux", "-c", "user.email=playtendeux@localhost", "commit", "-q", "--allow-empty", "-m", "exported")
        self.git("checkout", "-q", "-B", "playtendeux")
        print(f"==> [{self.name}] {os.path.relpath(self.patch, ROOT)}: {len(made) // 1024} KB")


def run(name, command):
    print(f"==> [{name}] " + " ".join(command[:6]) + " ...", flush=True)
    if subprocess.run(command, cwd=ROOT).returncode:
        sys.exit(f"pc-emulators: {name} failed: {' '.join(command[:3])}")


def written(path, text):
    """A file as it should be, left alone where it is: what is built from it stays."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if not os.path.isfile(path) or open(path, encoding="utf-8").read() != text:
        with open(path, "w", encoding="utf-8", newline="\n") as file:
            file.write(text)


def shared(cmake, jobs):
    """What more than one of them is built on."""
    glslang = os.path.join(WORK, "glslang")
    if not os.path.isfile(os.path.join(glslang, "lib", "libglslang.a")):
        run("glslang", [cmake, "-S", os.path.join(DEPS, "glslang-15.1.0"), "-B", glslang + "-build", "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
                        "-DCMAKE_INSTALL_PREFIX=" + slashes(glslang), "-DCMAKE_INSTALL_LIBDIR=lib", "-DENABLE_OPT=OFF", "-DENABLE_HLSL=OFF",
                        "-DENABLE_GLSLANG_BINARIES=OFF", "-DGLSLANG_TESTS=OFF"])
        run("glslang", [cmake, "--build", glslang + "-build", "-j", jobs])
        run("glslang", [cmake, "--install", glslang + "-build"])
    headers = slashes(os.path.join(DEPS, "rapidjson", "include"))
    written(os.path.join(WORK, "cmake", "RapidJSONConfig.cmake"),
            f'set(RapidJSON_INCLUDE_DIRS "{headers}")\nset(RAPIDJSON_INCLUDE_DIRS "{headers}")\nif(NOT TARGET rapidjson)\n'
            f'\tadd_library(rapidjson INTERFACE IMPORTED)\n\tset_target_properties(rapidjson PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "{headers}")\nendif()\n')
    if WINDOWS:
        run("filesystem", [cmake, "-DFILESYSTEM=" + slashes(os.path.join(DEPS, "filesystem", "filesystem.hpp")),
                           f"-DOUT={HEADERS}/ghc/filesystem.hpp", "-P", os.path.join(ROOT, "pc", "windows", "filesystem.cmake")])


def build(names):
    cmake = shutil.which("cmake") or sys.exit("pc-emulators: cmake is not installed")
    jobs = os.environ.get("JOBS") or str(os.cpu_count() or 4)
    shared(cmake, jobs)
    for name in names:
        sources, emulator = Sources(name), EMULATORS[name]
        sources.ready()
        folder = os.path.join(WORK, name + "-build")
        run(name, [cmake, "-S", emulator.get("source", sources.folder), "-B", folder, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", *("-D" + option for option in emulator["options"]),
                   *(["-DCMAKE_CXX_FLAGS=" + " ".join(emulator["flags"])] if emulator["flags"] else [])])
        run(name, [cmake, "--build", folder, "-j", jobs, "--target", emulator["target"]])


def main():
    command, names = sys.argv[1] if len(sys.argv) > 1 else "", sys.argv[2:]
    if command not in ("build", "export") or any(name not in EMULATORS for name in names) or (command == "export" and len(names) != 1):
        sys.exit(__doc__ + "\nNAME: " + ", ".join(EMULATORS))
    if command == "export":
        Sources(names[0]).export()
    else:
        build(names or list(EMULATORS))


if __name__ == "__main__":
    main()
