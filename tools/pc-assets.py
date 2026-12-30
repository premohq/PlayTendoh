#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The desktop app's assets (docs/DESKTOP.md), as tools/package.sh lays out the console's:

    pc-assets.py APP_FOLDER [WORDS_FOLDER]

WORDS_FOLDER: the PC's own words (pc/lang), into lang/platform, and what lies beside them. It writes APP_FOLDER/assets: ui/ (the launcher's font, its marks and wordmark, its sounds, the sides' tiles),
lang/ (the menus' translations), gametdb/ (the games' details), borders/ (the 3DS side's), and
compatibility.json (how games run, the list's). The desktop build runs it after linking, and its install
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
    copy(files(os.path.join(ROOT, "port", "app", "gametdb"), r".*\.tsv\.gz"), os.path.join(assets, "gametdb"))
    copy(files(os.path.join(ROOT, "port", "azahar", "borders"), r".*\.png"), os.path.join(assets, "borders"))
    subprocess.run([sys.executable, "-B", os.path.join(ROOT, "tools", "compat_feed.py"), "--out", os.path.join(assets, "compatibility.json")],
                   check=True, stdout=subprocess.DEVNULL)


if __name__ == "__main__":
    main()
