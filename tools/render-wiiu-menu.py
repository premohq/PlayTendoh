#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms for premohq's code: NOTICE.md (GPL-3.0 section 7)
# The pictures of the Console layout's Wii U menu (port/frontend/shell/console_menus.cpp): the dock's thick
# coloured buttons, white inside and standing on a darker edge, the large arrow to the next page and the
# shapes drifting behind. How they are built (a shape grown twice, its rim and its white face) is Cemu-PS5's
# (NOTICE.md); the tools' own shapes are Playtendeux's. Nothing is from the console. Twice the layout's size, as the screen is.
#
#   tools/render-wiiu-menu.py port/ui/wiiu
import math
import os
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

SCALE = 2  # the picture's pixels for one of the layout's
OVER = 4  # drawn this much larger, then shrunk


def rgb(value):
    return (value >> 16 & 255, value >> 8 & 255, value & 255)


class Sheet:
    """A drawing of width by height layout pixels, its origin in the middle and its unit `unit` pixels."""

    def __init__(self, width, height, unit, origin=(0, 0)):
        self.size = (width, height)
        self.k = SCALE * OVER
        self.unit = unit * self.k
        self.o = ((width / 2 + origin[0]) * self.k, (height / 2 + origin[1]) * self.k)
        self.image = Image.new("RGBA", (round(width * self.k), round(height * self.k)), (0, 0, 0, 0))

    def at(self, x, y):
        return (self.o[0] + x * self.unit, self.o[1] + y * self.unit)

    def mask(self):
        return Image.new("L", self.image.size, 0)

    def poly(self, mask, points, grow=0.0):
        """a polygon grown by `grow`, its corners round"""
        draw = ImageDraw.Draw(mask)
        where = [self.at(*p) for p in points]
        draw.polygon(where, fill=255)
        r = grow * self.unit
        if r > 0:
            for a, b in zip(where, where[1:] + where[:1]):
                length = math.hypot(b[0] - a[0], b[1] - a[1]) or 1
                n = ((a[1] - b[1]) / length * r, (b[0] - a[0]) / length * r)
                draw.polygon([(a[0] + n[0], a[1] + n[1]), (b[0] + n[0], b[1] + n[1]), (b[0] - n[0], b[1] - n[1]), (a[0] - n[0], a[1] - n[1])], fill=255)
                draw.ellipse([a[0] - r, a[1] - r, a[0] + r, a[1] + r], fill=255)

    def box(self, mask, x0, y0, x1, y1, grow=0.0):
        self.poly(mask, [(x0, y0), (x1, y0), (x1, y1), (x0, y1)], grow)

    def round(self, mask, x0, y0, x1, y1, radius):
        a, b = self.at(x0, y0), self.at(x1, y1)
        ImageDraw.Draw(mask).rounded_rectangle([*a, *b], radius * self.unit, fill=255)

    def disc(self, mask, x, y, r):
        a = self.at(x, y)
        r *= self.unit
        ImageDraw.Draw(mask).ellipse([a[0] - r, a[1] - r, a[0] + r, a[1] + r], fill=255)

    def bar(self, mask, x, y, angle, r0, r1, width, grow=0.0):
        c, s, w = math.cos(angle), math.sin(angle), width / 2
        self.poly(mask, [(x + c * r0 + s * w, y + s * r0 - c * w), (x + c * r1 + s * w, y + s * r1 - c * w),
                         (x + c * r1 - s * w, y + s * r1 + c * w), (x + c * r0 - s * w, y + s * r0 + c * w)], grow)

    def paint(self, mask, top, bottom=None, y0=0.0, y1=1.0, opacity=1.0):
        """the mask filled with a colour, or with `top` at y0 to `bottom` at y1"""
        if opacity < 1:
            mask = mask.point(lambda v: round(v * opacity))
        if bottom is None:
            fill = Image.new("RGBA", mask.size, (*top, 255))
        else:
            column = Image.new("RGB", (1, mask.size[1]))
            a, b = self.at(0, y0)[1], self.at(0, y1)[1]
            for y in range(mask.size[1]):
                t = min(1.0, max(0.0, (y - a) / (b - a)))
                column.putpixel((0, y), tuple(round(top[i] + (bottom[i] - top[i]) * t) for i in range(3)))
            fill = column.resize(mask.size).convert("RGBA")
        fill.putalpha(mask)
        self.image.alpha_composite(fill)

    def moved(self, mask, dy):
        return ImageChops.offset(mask, 0, round(dy * self.unit))

    def shadow(self, mask, dy, blur, colour, opacity):
        soft = self.moved(mask, dy).resize((mask.size[0] // OVER, mask.size[1] // OVER), Image.BOX)
        soft = soft.filter(ImageFilter.GaussianBlur(blur * self.unit / OVER)).resize(mask.size, Image.BILINEAR)
        self.paint(soft, colour, opacity=opacity)

    def save(self, path):
        size = (round(self.size[0] * SCALE), round(self.size[1] * SCALE))
        # shrunk with its alpha multiplied in, so the clear parts' black never shows at an edge
        small = self.image.convert("RGBa").resize(size, Image.BOX).convert("RGBA")
        small.save(path, optimize=True)


# -- the dock: a shape grown by 0.3 is the coloured rim, by 0.1 the white face; units are half a button's height
DEEP = 0.13
COLOURS = {  # the rim's top and bottom, and the edge it stands on
    "search": (0x39B8FF, 0x0A8EF0, 0x0765B4),
    "sort": (0xFF9A2E, 0xFA7B05, 0xC95A00),
    "surprise": (0xFF5FA2, 0xEC2B7C, 0xB01458),
    "collections": (0xFF4A5C, 0xF01B33, 0xB40D22),
    "updates": (0xFFC21C, 0xF5A300, 0xC57C00),
    "timeline": (0x3FCB1C, 0x1FA80A, 0x127A02),
    "settings": (0x27CDD0, 0x08A9B2, 0x067C86),
}


def star(radius, inner, turn=-math.pi / 2):
    return [(math.cos(turn + math.pi * i / 5) * (inner if i % 2 else radius), 0.05 + math.sin(turn + math.pi * i / 5) * (inner if i % 2 else radius))
            for i in range(10)]


def body(s, name, face):
    """the shape's rim, or its white face"""
    m = s.mask()
    g = 0.1 if face else 0.3
    if name == "search":  # a magnifying glass
        s.disc(m, -0.14, -0.16, 0.44 + g)
        s.bar(m, -0.14, -0.16, math.pi / 4, 0.5, 1.0, 0.12 if face else 0.16, 0.07 if face else 0.22)
    elif name == "surprise":
        s.poly(m, star(0.66, 0.34), 0.05 if face else 0.25)
    elif name == "collections":  # a folder
        s.box(m, -0.62, -0.5, -0.12, -0.1, g)
        s.box(m, -0.62, -0.28, 0.62, 0.5, g)
    elif name == "updates":  # an arrow into a tray
        if not face:
            s.box(m, -0.56, 0.12, 0.56, 0.62, 0.26)
        s.box(m, -0.09, -0.66, 0.09, -0.2, 0.07 if face else 0.26)
        s.poly(m, [(-0.32, -0.2), (0.32, -0.2), (0, 0.16)], 0.07 if face else 0.26)
    elif name == "timeline":  # a clock
        s.disc(m, 0, 0, 0.56 + g)
    elif name == "settings":  # a gear
        if not face:
            for i in range(8):
                s.bar(m, 0, 0, math.pi / 4 * i, 0.4, 0.8, 0.2, 0.1)
        s.disc(m, 0, 0, 0.5 if face else 0.7)
    else:
        s.box(m, -0.6, -0.6, 0.6, 0.58, g)
    return m


def details(s, name, ink):
    m = s.mask()
    if name == "search":
        s.disc(m, -0.14, -0.16, 0.36)
        lens = s.mask()
        s.disc(lens, -0.14, -0.16, 0.24)
        m = ImageChops.subtract(m, lens)
    elif name == "sort":  # three lines, each shorter
        for y, x1 in ((-0.34, 0.42), (0.0, 0.14), (0.34, -0.14)):
            s.box(m, -0.42, y, x1, y + 0.001, 0.085)
    elif name == "surprise":
        s.poly(m, star(0.34, 0.17), 0.03)
    elif name == "collections":
        s.box(m, -0.58, -0.14, 0.58, -0.13, 0.04)
    elif name == "updates":
        s.box(m, -0.5, 0.5, 0.5, 0.6, 0.06)
        s.paint(m, rgb(0xF6F8F8))
        return
    elif name == "timeline":  # ten past eight, as a game's hands
        s.bar(m, 0, 0, -math.pi / 2, 0, 0.36, 0.001, 0.075)
        s.bar(m, 0, 0, math.pi / 6, 0, 0.26, 0.001, 0.075)
    elif name == "settings":
        s.disc(m, 0, 0, 0.22)
    s.paint(m, ink)


def dock_button(name):
    s = Sheet(136, 136, 56, (0, -4))
    top, bottom, edge = (rgb(c) for c in COLOURS[name])
    rim, face = body(s, name, False), body(s, name, True)
    s.shadow(rim, DEEP + 0.07, 0.07, rgb(0x3C5058), 0.45)
    steps = round(DEEP * s.unit)
    under = rim
    for i in range(0, steps + 1, 2):
        under = ImageChops.lighter(under, ImageChops.offset(rim, 0, i))
    s.paint(under, edge)
    s.paint(rim, top, bottom, -1, 1)
    s.paint(face, rgb(0xFFFFFF), rgb(0xE6EAEB), -1, 1)
    details(s, name, tuple(round(top[i] + (bottom[i] - top[i]) * 0.6) for i in range(3)))
    return s


# -- the arrow to a page: a wedge, its back hollow; white to tint, and its shadow apart -----------------------
ARROW = (220, 360)


def wedge(s):
    # its point at the right, its back an arc that bulges toward it
    points = [(-66, -140)]
    for i in range(1, 24):
        t = i / 24
        points.append((-66 + 34 * 4 * t * (1 - t), -140 + 280 * t))
    points += [(-66, 140), (70, 0)]
    m = s.mask()
    s.poly(m, points, 9)
    return m


def arrow():
    s = Sheet(*ARROW, 1)
    s.paint(wedge(s), (255, 255, 255), (222, 229, 226), -146, 146)  # lit from above
    return s


def arrow_shadow():
    s = Sheet(*ARROW, 1)
    m = wedge(s)
    s.shadow(m, 6, 9, (0, 0, 0), 0.9)
    return s


# -- what drifts behind: white to tint ------------------------------------------------------------------------
def drift(kind):
    sizes = {"square": 120, "cross": 130, "ring": 90, "pad": 300}
    n = sizes[kind]
    s = Sheet(n, n, 1)
    m = s.mask()
    turn = {"square": 40, "cross": 28, "ring": 0, "pad": -18}[kind]
    if kind == "square":
        s.round(m, -30, -30, 30, 30, 10)
    elif kind == "cross":
        s.round(m, -48, -15, 48, 15, 7)
        s.round(m, -15, -48, 15, 48, 7)
    elif kind == "ring":
        s.disc(m, 0, 0, 28)
        hole = s.mask()
        s.disc(hole, 0, 0, 15)
        m = ImageChops.subtract(m, hole)
    else:  # a GamePad, its screen clear
        s.round(m, -118, -62, 118, 62, 32)
        hole = s.mask()
        s.round(hole, -64, -40, 64, 36, 6)
        m = ImageChops.subtract(m, hole)
    s.paint(m.rotate(turn, Image.BICUBIC), (255, 255, 255))
    return s


def main():
    if len(sys.argv) != 2:
        raise SystemExit("render-wiiu-menu.py OUTPUT_DIR")
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    made = {f"dock-{name}": lambda name=name: dock_button(name) for name in COLOURS}
    made |= {"arrow": arrow, "arrow-shadow": arrow_shadow}
    made |= {f"drift-{kind}": lambda kind=kind: drift(kind) for kind in ("square", "cross", "ring", "pad")}
    for name, draw in made.items():
        draw().save(os.path.join(out, name + ".png"))
    print(f"{out}: {len(made)} pictures")


if __name__ == "__main__":
    main()
