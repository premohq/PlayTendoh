#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
"""The PC app's controller pictures (pc/ui), made once from their makers' files and kept in the repository:

    render-controllers.py DOWNLOADS          (needs fonttools, Pillow and numpy; the build needs none of them)

DOWNLOADS holds the files named below, whose SHA-256 each must have. Written:

    pc/ui/prompts.ttf        every button prompt of every kind of controller, one font: the glyph of kind k's input i is
                             U+F0000 + k * 32 + i and U+E900 + k * 32 + i (pc/src/controllers.cpp has both lists, in
                             this order), and the keyboard's, whose keys the player chooses: U+F0400 and U+EA00 + the
                             key's SDL scancode. From Kenney's Input Prompts (CC0)
    pc/ui/controllers/*.png  the controller in the player's hands, white lines, 1000 x 643 (1400 x 900 in the menus'
                             units), all to one scale: Zacksly's Button Icons and Controls (CC BY 3.0), cropped and scaled
    pc/ui/systems/*.png      each system's own controller, its white ground cut away: Evan-Amos's photographs
                             (public domain), scaled; the Wii U GamePad's, which has none, Tokyoship's (CC BY 3.0)

pc/ui/CREDITS.txt says whose each is.
"""
import hashlib
import io
import os
import re
import sys
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "pc", "ui")

KENNEY = ("kenney.zip", "https://kenney.nl/assets/input-prompts", "ac2fcf599080b0f3ba2d174c9474db6df1a0e96ff0662580e2da79a122ab78a1")
ZACKSLY = "https://zacksly.itch.io/%s-button-icons-and-controls"
DRAWINGS = {
    "xbox-series.zip": "41420bae33bbf08732a8e22d59d56dd3294cfb99fbb59af5630bf58cf69ddabe",
    "switch.zip": "da4b745bdd1d7c6db6f9013e81e931b8c63871f9279eeafc9836117505ff53c3",
    "switch-2.zip": "1cd585a5852341201e471402923de96172bfb2bf2aa759a61d393554f4324ed0",
    "gamecube.zip": "40b1dbe3723ffb7be80d83afb16f83bedfbee7750ea54289df055a6c1d449da7",
    "ps5.zip": "cfa433c4eeb4713b1a2bbd4477c558ef58c55b91c23e6c555f2e4a290e1f2db8",
}
# each drawing's file in its pack: the last part of its name
PADS = {
    "xbox": ("xbox-series.zip", "Outline/Outline White 4k.png"),
    "switch-pro": ("switch.zip", "Pro Controller Outline White 4k.png"),
    "joycons": ("switch.zip", "Joycon Grip Outline White 4k.png"),
    "joycon-left": ("switch.zip", "Left Joycon Outline White 4k.png"),
    "joycon-right": ("switch.zip", "Right Joycon Outline White 4k.png"),
    "switch2-pro": ("switch-2.zip", "Pro Controller 2 Outline Light.png"),
    "joycons2": ("switch-2.zip", "Joy-Con 2 Grip Outline Light.png"),
    "gamecube": ("gamecube.zip", "Controller Images/Outline/Outline White 4k.png"),
    "dualsense": ("ps5.zip", "Controller Images/Outline/Outline White 4k.png"),
}
# the 4K drawing's part shown as 1400 x 900: the DualSense as port/ui/dualsense.png has it, and the others to its scale
CROP = 0.641  # of its width

COMMONS = "https://commons.wikimedia.org/wiki/File:"
# a system's photograph at 960 pixels across, named as port/ui/consoles names the system
PHOTOS = {
    "nes": ("NES-Controller-Flat.jpg", "88d251f9ea517656a9fe80728d0e7575c7a6ca1476dc130be2b6be0e3c6a61c2"),
    "fds": ("Nintendo-Famicom-Controller-I-FL.jpg", "6186ab171bf8cfddb6caa2e9820a3017a364bec3998a976979e00afb80c4e8f6"),
    "snes": ("SNES-Controller-Flat.jpg", "d66dde0feb10d857fb824f8f2942be81af287c46e480c082f060a5a9c81158fd"),
    "n64": ("Nintendo-64-Controller-Gray-Flat.jpg", "71d7ded0bcae1cfae64784fd6188167dfedf182c7777fd1ab18032748fbfcc28"),
    "gb": ("Game-Boy-Original.jpg", "1ae191733ddcbf49fbb35cde4bec514bd521dff073145ec8f58fc95415151a3f"),
    "gbc": ("Game-Boy-Color-Purple.jpg", "ed3e8bd062cc2d7252a897f2420563d013f47e6f930e520a60fa8981ea1cdf17"),
    "gba": ("Nintendo-Game-Boy-Advance-Milky-Blue-FL.png", "4839c64f8f1881f73580a3b34ac45d15bc93155be95d3ced08ace503a4b33e91"),
    "vb": ("Virtual-Boy-Controller.jpg", "65a36e80ccb2b594a4c9c46a64942d4722ebc54719119183f257b6e79a1c6b58"),
    "gw": ("Game_watch-donkey-kong-2.jpg", "542d238b25522ef78b4cdde92219c1c9c905d639a620f51a901d64be4c242075"),
    "ds": ("Nintendo-DS-Lite-w-stylus.png", "aa97288b4676aff1d2a6f1e6bafcf5410d2970ccb3cff503556e17e091735221"),
    "3ds": ("Nintendo-3DS-AquaOpen.png", "73abe2b218fc1c40a5c58a1c2ae993d1f6bdd7471ec976b7d510839b55f24f63"),
    "gamecube": ("Gamecube-controller.jpg", "666a825c662a26f3d80f7cce76ba1052392fde255ebdf25715a956e72426fb5f"),
    "wii": ("Nintendo-Wii-Remote-wNunchuk.jpg", "e1984790b43523a72b7ed5cea5ed91ee59e8f2f058e8a30fc932f7131968c3e2"),
    "wiiu-pro": ("Nintendo-Wii-U-Pro-Controller-Black.jpg", "e3dced3a6a1ac00adcc2ede5d796dfc3323bf9e6b31b9049efb339e8946b7209"),
    "switch": ("Nintendo-Switch-wJoyCons-BlRd-Standing-FL.png", "48b9ad4e3dcf2fc08d2d41f4ede85aa51c42b132c000aa5b240e515f90ce7709"),
    "wiiu": ("Wii-U-controller-illustration.png", "dc5f1560ced3c9227db51ac974ec56dab93235fb67068fdfd4ebae9430fb6068"),
}

INPUTS = ["Cross", "Circle", "Square", "Triangle", "Options", "Create", "Touchpad", "L1", "R1", "L2", "R2", "L3", "R3",
          "Up", "Down", "Left", "Right", "LeftStick", "RightStick", "Guide", "DPad"]
XBOX = ["xbox_button_a", "xbox_button_b", "xbox_button_x", "xbox_button_y", "xbox_button_menu", "xbox_button_view", "xbox_button_view",
        "xbox_lb", "xbox_rb", "xbox_lt", "xbox_rt", "xbox_stick_l_press", "xbox_stick_r_press", "xbox_dpad_up_outline", "xbox_dpad_down_outline",
        "xbox_dpad_left_outline", "xbox_dpad_right_outline", "xbox_stick_l", "xbox_stick_r", "xbox_guide", "xbox_dpad"]
# in pc/src/controllers.h's order of kinds; None: the app's own shape is drawn
KINDS = [
    ("playstation_series", ["playstation_button_cross", "playstation_button_circle", "playstation_button_square", "playstation_button_triangle",
                            "playstation5_button_options", "playstation5_button_create", "playstation5_touchpad_press", "playstation_trigger_l1_alternative",
                            "playstation_trigger_r1_alternative", "playstation_trigger_l2_alternative", "playstation_trigger_r2_alternative",
                            "playstation_stick_l_press", "playstation_stick_r_press", "playstation_dpad_up_outline", "playstation_dpad_down_outline",
                            "playstation_dpad_left_outline", "playstation_dpad_right_outline", "playstation_stick_l", "playstation_stick_r", None, "playstation_dpad"]),
    ("xbox_series", XBOX),
    ("nintendo_switch", ["switch_button_b", "switch_button_a", "switch_button_y", "switch_button_x", "switch_button_plus", "switch_button_minus",
                         "switch_button_minus", "switch_button_l", "switch_button_r", "switch_button_zl", "switch_button_zr", "switch_stick_l_press",
                         "switch_stick_r_press", "switch_dpad_up_outline", "switch_dpad_down_outline", "switch_dpad_left_outline",
                         "switch_dpad_right_outline", "switch_stick_l", "switch_stick_r", "switch_button_home", "switch_dpad"]),
    ("keyboard_&_mouse", ["keyboard_return", "keyboard_escape", "keyboard_c", "keyboard_v", "keyboard_tab", "keyboard_f2", "keyboard_f3", "keyboard_q",
                          "keyboard_e", "keyboard_1", "keyboard_3", "keyboard_r", "keyboard_f", "keyboard_arrow_up", "keyboard_arrow_down",
                          "keyboard_arrow_left", "keyboard_arrow_right", "keyboard_arrows", "mouse_move", "keyboard_f1", "keyboard_arrows"]),
    ("steam_deck", ["steamdeck_button_a", "steamdeck_button_b", "steamdeck_button_x", "steamdeck_button_y", "steamdeck_button_options",
                    "steamdeck_button_view", "steamdeck_button_view", "steamdeck_button_l1", "steamdeck_button_r1", "steamdeck_button_l2",
                    "steamdeck_button_r2", "steamdeck_stick_l_press", "steamdeck_stick_r_press", "steamdeck_dpad_up_outline", "steamdeck_dpad_down_outline",
                    "steamdeck_dpad_left_outline", "steamdeck_dpad_right_outline", "steamdeck_stick_l", "steamdeck_stick_r", "steamdeck_button_guide",
                    "steamdeck_dpad"]),
    ("nintendo_gamecube", ["gamecube_button_a", "gamecube_button_x", "gamecube_button_b", "gamecube_button_y", "gamecube_button_start", None, None,
                           None, "gamecube_button_z", "gamecube_trigger_l", "gamecube_trigger_r", None, None, "gamecube_dpad_up_outline",
                           "gamecube_dpad_down_outline", "gamecube_dpad_left_outline", "gamecube_dpad_right_outline", "gamecube_stick",
                           "gamecube_stick_c", None, "gamecube_dpad"]),
    ("xbox_series", [{"xbox_button_menu": "xbox_button_start_icon", "xbox_button_view": "xbox_button_back_icon"}.get(name, name) for name in XBOX]),
]

# the keys as Kenney names them, by SDL's scancodes (SDL_scancode.h: a USB keyboard's own numbers)
KEYS = {4 + i: chr(ord("a") + i) for i in range(26)} | {30 + i: str((i + 1) % 10) for i in range(10)} | {58 + i: f"f{i + 1}" for i in range(12)} | {
    40: "return", 41: "escape", 42: "backspace_icon", 43: "tab_icon", 44: "space_icon", 45: "minus", 46: "equals", 47: "bracket_open", 48: "bracket_close",
    49: "slash_back", 51: "semicolon", 52: "apostrophe", 53: "tilde", 54: "comma", 55: "period", 56: "slash_forward", 57: "capslock_icon",
    70: "printscreen", 71: "scroll_lock", 72: "pause", 73: "insert", 74: "home", 75: "page_up", 76: "delete", 77: "end", 78: "page_down",
    79: "arrow_right", 80: "arrow_left", 81: "arrow_down", 82: "arrow_up", 83: "numlock", 87: "numpad_plus", 88: "numpad_enter",
    224: "ctrl", 225: "shift_icon", 226: "alt", 227: "win", 228: "ctrl", 229: "shift_icon", 230: "alt", 231: "win"}


def pinned(folder, name, sha):
    data = open(os.path.join(folder, name), "rb").read()
    if hashlib.sha256(data).hexdigest() != sha:
        sys.exit(f"{name}: not the file this was made from")
    return zipfile.ZipFile(io.BytesIO(data))


def prompts(pack):
    from fontTools.fontBuilder import FontBuilder
    from fontTools.pens.boundsPen import BoundsPen
    from fontTools.pens.transformPen import TransformPen
    from fontTools.pens.ttGlyphPen import TTGlyphPen
    from fontTools.ttLib import TTFont

    glyphs, metrics, cmap = {".notdef": TTGlyphPen(None).glyph()}, {".notdef": (2048, 0)}, {}
    sets = [(name, [(f"k{kind}i{i}", kind * 32 + i, prompt) for i, prompt in enumerate(wanted) if prompt])
            for kind, (name, wanted) in enumerate(KINDS)]
    sets.append(("keyboard_&_mouse", [(f"key{code}", 0x400 + code, "keyboard_" + key) for code, key in sorted(KEYS.items())]))
    for name, wanted in sets:
        path = next(n for n in pack.namelist() if n.endswith(f"kenney_input_{name}.ttf"))
        font = TTFont(io.BytesIO(pack.read(path)))
        listed = dict(re.findall(r"(\S+): U\+([0-9A-F]+)", pack.read(path.replace(".ttf", "_map.txt")).decode("utf-8")))
        source, characters = font.getGlyphSet(), font.getBestCmap()
        for glyph, place, prompt in wanted:
            drawn = source[characters[int(listed[prompt], 16)]]
            bounds = BoundsPen(source)
            drawn.draw(bounds)
            x0, y0, x1, y1 = bounds.bounds
            # twice as large as the pack has them, so that a round button is the size asked for, on one middle line,
            # and as wide as it is drawn, so that a row of them is spaced as words are
            pen = TTGlyphPen(None)
            drawn.draw(TransformPen(pen, (2, 0, 0, 2, -2 * x0, 717 - (y0 + y1))))
            glyphs[glyph], metrics[glyph] = pen.glyph(), (round(2 * (x1 - x0)), 0)
            cmap[0xF0000 + place] = cmap[(0xEA00 - 0x400 if place >= 0x400 else 0xE900) + place] = glyph
    build = FontBuilder(2048, isTTF=True)
    build.setupGlyphOrder(list(glyphs))
    build.setupCharacterMap(cmap)
    build.setupGlyf(glyphs)
    build.setupHorizontalMetrics({name: (width, build.font["glyf"][name].xMin if hasattr(build.font["glyf"][name], "xMin") else 0)
                                  for name, (width, _) in metrics.items()})
    build.setupHorizontalHeader(ascent=1700, descent=-348)
    build.setupNameTable({"familyName": "PlayTendeux Prompts", "styleName": "Regular", "copyright": "Kenney (kenney.nl), CC0"})
    build.setupOS2(sTypoAscender=1700, sTypoDescender=-348, usWinAscent=1700, usWinDescent=348)
    build.setupPost()
    build.font["head"].created = build.font["head"].modified = 0  # the same file from the same downloads
    build.font.recalcTimestamp = False
    build.save(os.path.join(OUT, "prompts.ttf"))
    print(f"prompts.ttf: {len(cmap) // 2} prompts, {os.path.getsize(os.path.join(OUT, 'prompts.ttf'))} bytes")


def drawings(folder):
    from PIL import Image
    Image.MAX_IMAGE_PIXELS = None
    packs = {name: pinned(folder, name, sha) for name, sha in DRAWINGS.items()}
    os.makedirs(os.path.join(OUT, "controllers"), exist_ok=True)
    for pad, (pack, last) in PADS.items():
        path = next(n for n in packs[pack].namelist() if n.endswith(last) and "/Controller Images/" in n)
        image = Image.open(io.BytesIO(packs[pack].read(path))).convert("RGBA")
        width = round(image.width * CROP)
        height = round(width * 900 / 1400)
        x, box = (image.width - width) // 2, image.getchannel("A").getbbox()
        y = round((box[1] + box[3]) / 2 - height / 2)  # in the middle, whatever the drawing's own margins
        # the lines are white: the shape alone is scaled, so that no dark edge comes in from what is clear
        shape = image.getchannel("A").crop((x, y, x + width, y + height)).resize((1000, 643), Image.LANCZOS)
        out = Image.new("RGBA", (1000, 643), (255, 255, 255, 0))
        out.putalpha(shape)
        out.save(os.path.join(OUT, "controllers", pad + ".png"), optimize=True)
        print(f"controllers/{pad}.png")


def cut(image):
    """The photograph without its ground: what the edges reach through near-white, softened at the outline."""
    import numpy as np
    from PIL import Image, ImageDraw, ImageFilter
    rgb = image.convert("RGB")
    framed = Image.new("RGB", (rgb.width + 2, rgb.height + 2), "white")
    framed.paste(rgb, (1, 1))
    ImageDraw.floodfill(framed, (0, 0), (255, 0, 255), thresh=14)
    ground = np.all(np.asarray(framed)[1:-1, 1:-1] == (255, 0, 255), axis=2)
    # what the ground's outline encloses alone (specks of the paper) stays; the shape loses a pixel of its light edge
    shape = Image.fromarray(np.where(ground, 0, 255).astype("uint8")).filter(ImageFilter.MinFilter(3)).filter(ImageFilter.GaussianBlur(0.8))
    out = rgb.convert("RGBA")
    out.putalpha(shape)
    return out


def photographs(folder):
    from PIL import Image
    os.makedirs(os.path.join(OUT, "systems"), exist_ok=True)
    for system, (name, sha) in PHOTOS.items():
        path = os.path.join(folder, name)
        if not os.path.exists(path) or hashlib.sha256(open(path, "rb").read()).hexdigest() != sha:
            sys.exit(f"{name}: not in the downloads, or not the file this was made from ({COMMONS}{name})")
        image = Image.open(path)
        clear = image.convert("RGBA")
        image = clear if clear.getextrema()[3][0] < 128 else cut(image)
        image = image.crop(image.getchannel("A").point(lambda a: 255 if a > 24 else 0).getbbox())
        image.thumbnail((640, 480), Image.LANCZOS)
        image.save(os.path.join(OUT, "systems", system + ".png"), optimize=True)
        print(f"systems/{system}.png {image.size}")


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    os.makedirs(OUT, exist_ok=True)
    prompts(pinned(sys.argv[1], KENNEY[0], KENNEY[2]))
    drawings(sys.argv[1])
    photographs(sys.argv[1])


if __name__ == "__main__":
    main()
