#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
"""The PC app's icon, from the PS5's home screen tile (sce_sys/icon0.png), its corners rounded:

    pc-icon.py            writes pc/icons/playtendeux.ico (Windows) and playtendeux.png (512x512, Linux)

The whole tile where its name can be read; smaller, its mark alone, and smallest the controller in the
mark's middle. Needs Pillow. Its output is committed, so the build does not.
"""

import os

from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# the tile's mark (tools/render-presentation.py's tile()): 318 wide, its middle at 256, 193
WHOLE, MARK, MIDDLE = (0, 0, 512, 512), (86, 23, 426, 363), (180, 117, 332, 269)
SIZES = {256: WHOLE, 128: WHOLE, 96: WHOLE, 64: WHOLE, 48: MARK, 40: MARK, 32: MARK, 24: MIDDLE, 20: MIDDLE, 16: MIDDLE}
CORNER = 0.22 # of the icon's side


def rounded(image):
    """The corners cut at four times the size, so their edge is smooth."""
    side = image.width
    mask = Image.new("L", (side * 4, side * 4), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, side * 4 - 1, side * 4 - 1), radius=round(side * 4 * CORNER), fill=255)
    image = image.convert("RGBA")
    image.putalpha(mask.resize((side, side), Image.LANCZOS))
    return image


def main():
    tile = Image.open(os.path.join(ROOT, "sce_sys", "icon0.png")).convert("RGB")
    out = os.path.join(ROOT, "pc", "icons")
    os.makedirs(out, exist_ok=True)
    rounded(tile).save(os.path.join(out, "playtendeux.png"), optimize=True)
    icons = [rounded(tile.crop(box).resize((size, size), Image.LANCZOS)) for size, box in SIZES.items()]
    icons[0].save(os.path.join(out, "playtendeux.ico"), sizes=[(size, size) for size in SIZES], append_images=icons[1:])


if __name__ == "__main__":
    main()
