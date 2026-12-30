#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The desktop app's assets (docs/DESKTOP.md), as tools/package.sh lays out the console's:

    pc-assets.py APP_FOLDER [WORDS_FOLDER]

WORDS_FOLDER: the PC's own words (pc/lang), into lang/platform, and what lies beside them. It writes APP_FOLDER/assets: ui/ (the launcher's font, its marks and wordmark, its sounds, the sides' tiles),
lang/ (the menus' translations), gametdb/ (the games' details), borders/ (the 3DS side's), and
compatibility.json (how games run, the list's), and, for a PC, retro/porpoise (the GameCube's and the Wii's emulator). The desktop build runs it after linking, and its install
puts the folder in share/playtendeux; the Switch 2's build (switch2/CMakeLists.txt) puts it in its RomFS.
"""

import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def copy(sources, folder):
    os.makedirs(folder, exist_ok=True)
    for source in sources:
        shutil.copy2(source, os.path.join(folder, os.path.basename(source)))


def files(folder, pattern):
    return sorted(os.path.join(folder, name) for name in os.listdir(folder) if re.fullmatch(pattern, name))


def newer(source, target, *_):
    """source copied to target where that is not it already (a build after another copies little)."""
    known, kept = os.stat(source), os.stat(target) if os.path.exists(target) else None
    if not kept or kept.st_size != known.st_size or kept.st_mtime_ns // 10**9 != known.st_mtime_ns // 10**9:
        os.makedirs(os.path.dirname(target), exist_ok=True)
        shutil.copy2(source, target)


def porpoise(folder):
    """Porpoise X and its Dolphin (tools/pc-emulators.py) in folder, laid out as Porpoise's own build does: its libraries,
    its assets without what is its own program's looks (tools/build-porpoise.sh there) and Dolphin's Sys."""
    built = os.path.join(ROOT, "build", "pc-emulators")
    ending = ".dll" if os.name == "nt" else ".so"
    newer(os.path.join(built, "porpoise-build", "porpoise_core" + ending), os.path.join(folder, "porpoise_core" + ending))
    newer(os.path.join(built, "dolphin-build", "Binaries", "dolphin_libretro" + ending), os.path.join(folder, "cores", "dolphin_libretro" + ending))
    own = os.path.join(built, "Porpoise-X")
    newer(os.path.join(own, "config", "LEGAL.txt"), os.path.join(folder, "LEGAL.txt"))
    newer(os.path.join(own, "config", "options.ini"), os.path.join(folder, "porpoise", "options.ini"))

    def tree(source, target, left_out):
        for at, _, names in os.walk(source):
            for name in names:
                path = os.path.join(at, name)
                inside = os.path.relpath(path, source).replace(os.sep, "/")
                if not re.fullmatch(left_out, inside):
                    newer(path, os.path.join(target, inside))
    tree(os.path.join(own, "assets"), os.path.join(folder, "assets"),
         r"(forwarder|sounds|brand)/.*|fonts/(Doto|Exo2|JetBrainsMono|Lora|Manrope|MPLUS1|PorpoiseSerif|VT323)-.*|"
         r"borders/(porpoise|glass|revolution|star-cube)\.png|ui/(report-qr|controller-lines)\.png")
    # (the debugger's functions, and the games' names in other languages, which the library has itself)
    tree(os.path.join(built, "dolphin", "Data", "Sys"), os.path.join(folder, "system", "dolphin-emu", "Sys"), r"totaldb\.dsy|wiitdb-(?!en\.).*\.txt")


def switch(app):
    """The Switch's emulator and the Switch 2's (tools/pc-emulators.py), a library each in a folder of its name in app."""
    ending = "_core.dll" if os.name == "nt" else "_core.so"
    for name in ("eden", "lichii"):
        newer(os.path.join(ROOT, "build", "pc-emulators", name + "-build", "bin", name + ending), os.path.join(app, name, name + ending))


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    assets = os.path.join(sys.argv[1], "assets")
    ui = os.path.join(assets, "ui")
    port_ui = os.path.join(ROOT, "port", "ui")
    copy([os.path.join(port_ui, name) for name in ("wordmark.png", "wordmark-colour.png", "CC-BY-3.0-Zacksly.txt", "CC-BY-4.0-RetroArch.txt")], ui)
    copy(files(os.path.join(port_ui, "consoles"), r".*\.png"), os.path.join(ui, "consoles"))
    copy([os.path.join(port_ui, "fonts", "lexend.sdf")] + files(os.path.join(port_ui, "fonts"), r"Lexend-.*\.ttf") +
         [os.path.join(ROOT, "tools", "fonts", "OFL.txt")], os.path.join(ui, "fonts"))
    copy(files(os.path.join(ROOT, "port", "frontend", "ui", "sounds"), r".*\.wav"), os.path.join(ui, "sounds"))
    # the in-game menus' DualSense, and the sides' tiles: drawn with the standard library alone
    subprocess.run([sys.executable, "-B", os.path.join(ROOT, "tools", "render-pad-art.py"), os.path.join(port_ui, "dualsense.png"),
                    os.path.join(ui, "dualsense.tga")], check=True)
    icons = os.path.join(sys.argv[1], ".icons")
    subprocess.run([sys.executable, "-B", os.path.join(ROOT, "tools", "render-icons.py"), icons], check=True, stdout=subprocess.DEVNULL)
    copy([os.path.join(icons, "ui", "icons", name) for name in ("ps5cemu-72.tga", "azahar-72.tga", "melonds-72.tga", "eden-72.tga")],
         os.path.join(ui, "icons"))
    shutil.rmtree(icons, ignore_errors=True)
    # the translations without their comments, as the console's (app/lang.cpp reads the strings and "#," flags)
    lang = os.path.join(assets, "lang")
    os.makedirs(lang, exist_ok=True)
    for po in files(os.path.join(ROOT, "port", "lang"), r".*\.po"):
        if os.path.basename(po) == "qps.po":
            continue
        with open(po, encoding="utf-8") as source, open(os.path.join(lang, os.path.basename(po)), "w", encoding="utf-8") as out:
            out.writelines(line for line in source if not (re.match(r"#[^,]", line) or line in ("#\n", "\n")))
    # the PC's own words over them (pc/lang), and the controllers' prompts and pictures beside them (pc/ui)
    if len(sys.argv) == 3:
        pc = os.path.dirname(os.path.abspath(sys.argv[2]))
        copy([os.path.join(pc, "ui", "prompts.ttf")], os.path.join(ui, "fonts"))
        copy([os.path.join(pc, "ui", "CREDITS.txt")], os.path.join(ui, "controllers"))
        copy([os.path.join(pc, "gamecontrollerdb.txt"), os.path.join(pc, "gamecontrollerdb-LICENSE.txt")], assets)
        for kind in ("controllers", "systems"):
            copy(files(os.path.join(pc, "ui", kind), r".*\.png"), os.path.join(ui, kind))
        own = os.path.join(lang, "platform")
        os.makedirs(own, exist_ok=True)
        for po in files(sys.argv[2], r".*\.po"):
            with open(po, encoding="utf-8") as source, open(os.path.join(own, os.path.basename(po)), "w", encoding="utf-8") as out:
                out.writelines(line for line in source if not (re.match(r"#[^,]", line) or line in ("#\n", "\n")))
        # Cemu's: how it runs games that need it, and stand-ins for the Wii U's own fonts, as tools/package.sh
        cemu = os.path.join(ROOT, ".deps", "Cemu", "bin")
        shutil.copytree(os.path.join(cemu, "gameProfiles"), os.path.join(assets, "cemu", "gameProfiles"), dirs_exist_ok=True)
        shutil.copytree(os.path.join(cemu, "resources", "sharedFonts"), os.path.join(assets, "cemu", "resources", "sharedFonts"), dirs_exist_ok=True)
        porpoise(os.path.join(sys.argv[1], "retro", "porpoise"))
        switch(sys.argv[1])
    copy(files(os.path.join(ROOT, "port", "app", "gametdb"), r".*\.tsv\.gz"), os.path.join(assets, "gametdb"))
    copy(files(os.path.join(ROOT, "port", "azahar", "borders"), r".*\.png"), os.path.join(assets, "borders"))
    subprocess.run([sys.executable, "-B", os.path.join(ROOT, "tools", "compat_feed.py"), "--out", os.path.join(assets, "compatibility.json")],
                   check=True, stdout=subprocess.DEVNULL)


if __name__ == "__main__":
    main()
