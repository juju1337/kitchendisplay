#!/usr/bin/env python3
"""Draws the bin symbols of the garbage collection widget as 1-bit bitmaps.

Based on the script by juju1337 (https://github.com/juju1337/kitchendisplay).
Own drawings (no third-party icons), made like the symbols of icongen.py:
simple shapes drawn with Pillow at 16 times the size, scaled down and
turned into black and white. The result is
lib/widgets/src/widgets/garbage/icons.cpp (declared in icons.h).

Usage (from the repository root, Pillow needed):

    python tools/icongen/garbage_icons.py            write icons.cpp
    python tools/icongen/garbage_icons.py --preview sheet.png

The output is deterministic; commit icons.cpp with any change to this script.
"""

import math
import pathlib
import sys

from PIL import Image, ImageDraw

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = ROOT / "lib" / "widgets" / "src" / "widgets" / "garbage" / "icons.cpp"

N = 20  # size in pixels
S = 16  # supersampling


def canvas():
    im = Image.new("L", (N * S, N * S), 255)
    return im, ImageDraw.Draw(im)


def P(pts):
    return [(x * S, y * S) for x, y in pts]


def R(x0, y0, x1, y1):
    return [x0 * S, y0 * S, x1 * S - 1, y1 * S - 1]


def finish(im):
    small = im.resize((N, N), Image.LANCZOS)
    return small.point(lambda v: 0 if v < 140 else 255).convert("1")


def finish_box(im, threshold):
    """Averages each pixel's area (instead of Lanczos), then cuts at the threshold."""
    small = im.resize((N, N), Image.BOX)
    return small.point(lambda v: 0 if v < threshold else 255).convert("1")


def line(d, p0, p1, w):
    d.line(P([p0, p1]), fill=0, width=int(w * S))
    for x, y in (p0, p1):
        d.ellipse([(x - w / 2) * S, (y - w / 2) * S, (x + w / 2) * S, (y + w / 2) * S], fill=0)


def bin_icon():
    """Rest: a bin with ribs."""
    im, d = canvas()
    d.rectangle(R(8, 1, 12, 3.2), fill=0)  # handle
    d.rectangle(R(2, 3, 18, 5.5), fill=0)  # lid
    d.polygon(P([(3.2, 6.5), (16.8, 6.5), (15.4, 19), (4.6, 19)]), fill=0)  # body
    for x in (7.2, 9.5, 11.8):
        d.rectangle(R(x, 8.5, x + 0.9, 17.2), fill=255)
    return finish(im)


def banana():
    """Bio: a banana, curved, with a blunt stem at the top and a pointed tip."""
    im, d = canvas()
    cx, cy, r = 1.0, 1.5, 15.0  # centre and radius of its middle line
    n = 100
    left, right = [], []
    for i in range(n + 1):
        t = i / n
        th = math.radians(-5 + 90 * t)
        ux, uy = math.cos(th), math.sin(th)
        if t < 0.10:
            h = 1.2  # the stem
        else:
            u = (t - 0.10) / 0.90
            h = max(0.35, (1.2 + 2.2 * math.sin(math.pi * u) ** 0.6) * (1 - 0.55 * u ** 4))
        x, y = cx + r * ux, cy + r * uy
        left.append((x + ux * h, y + uy * h))
        right.append((x - ux * h, y - uy * h))
    d.polygon(P(left + right[::-1]), fill=0)
    return finish_box(im, 140)


def paper():
    """Papier: a newspaper: headline and two columns of lines."""
    im, d = canvas()
    d.rectangle(R(2, 2, 18, 18), fill=0)
    d.rectangle(R(3.2, 3.2, 16.8, 16.8), fill=255)
    d.rectangle(R(4.5, 4.5, 15.5, 6.6), fill=0)  # headline
    for y in (8.2, 10.2, 12.2, 14.2):
        d.rectangle(R(4.5, y, 9.2, y + 0.9), fill=0)
        d.rectangle(R(10.8, y, 15.5, y + 0.9), fill=0)
    return finish(im)


def recycling():
    """Gelb: the recycling symbol, three arrows chasing each other round a triangle."""
    im, d = canvas()
    ox = oy = 0.5  # the drawing sits half a pixel off the grid, which gives the cleanest edges
    w, head, r = 2.9, 6.6, 10.2
    cx, cy = 10.0, 11.8
    verts = [(cx + r * math.sin(math.radians(a)), cy - r * math.cos(math.radians(a)))
             for a in (0, 120, 240)]
    for i in range(3):
        p, q = verts[i], verts[(i + 1) % 3]
        dx, dy = q[0] - p[0], q[1] - p[1]
        length = math.hypot(dx, dy)
        ux, uy = dx / length, dy / length
        nx, ny = -uy, ux

        def at(t, o=0.0):
            return (p[0] + ux * length * t + nx * o + ox, p[1] + uy * length * t + ny * o + oy)

        d.polygon(P([at(0.13, -w / 2), at(0.55, -w / 2), at(0.55, w / 2), at(0.13, w / 2)]), fill=0)
        d.polygon(P([at(0.53, -head / 2), at(0.53, head / 2), at(0.90)]), fill=0)
    return finish_box(im, 150)


def glass():
    """Glas: a bottle and a jar, on whole pixels so that both sides are equal."""
    im, d = canvas()
    d.rectangle(R(4, 0, 7, 2), fill=0)  # cork
    d.rectangle(R(4, 3, 7, 7), fill=0)  # neck
    d.rectangle(R(3, 7, 8, 8), fill=0)  # shoulders
    d.rectangle(R(2, 8, 9, 18), fill=0)  # body
    d.rectangle(R(3, 18, 8, 19), fill=0)
    d.rectangle(R(3, 11, 8, 15), fill=255)  # label
    d.rectangle(R(12, 8, 18, 10), fill=0)  # lid of the jar
    d.rectangle(R(11, 11, 19, 18), fill=0)
    d.rectangle(R(12, 18, 18, 19), fill=0)
    d.rectangle(R(13, 13, 14, 16), fill=255)  # shine
    return finish_box(im, 140)


def leaf():
    """Grünschnitt: a leaf with its vein."""
    im, d = canvas()
    left, right = [], []
    n = 60
    for i in range(n + 1):
        t = i / n
        x, y = 4.5 + 14 * t, 15.5 - 14 * t  # from the stem to the tip
        h = 5.6 * math.sin(math.pi * t) ** 0.75 * (1 - 0.25 * t)
        left.append((x - h * 0.7071, y - h * 0.7071))
        right.append((x + h * 0.7071, y + h * 0.7071))
    d.polygon(P(left + right[::-1]), fill=0)
    line(d, (1.5, 18.5), (6, 14), 1.6)  # stem
    d.line(P([(6, 14), (14.5, 5.5)]), fill=255, width=int(1.2 * S))
    return finish_box(im, 140)


def wheelie():
    """Sonstiges, and every name that is not known: a bin on wheels."""
    im, d = canvas()
    d.polygon(P([(3, 3), (5, 1), (14, 1), (15, 3), (18, 3), (18, 5), (3, 5)]), fill=0)  # lid, grip
    d.polygon(P([(4, 6), (16, 6), (15, 18), (5, 18)]), fill=0)  # body
    d.rectangle(R(5, 18, 8, 19), fill=0)
    d.rectangle(R(7, 8, 13, 9), fill=255)
    d.ellipse(R(11, 13, 18, 20), fill=255)  # wheel
    d.ellipse(R(12, 14, 17, 19), fill=0)
    d.rectangle(R(14, 16, 15, 17), fill=255)
    return finish_box(im, 140)


def title():
    """Beside the title of the column, 16 x 16 px: a bin on wheels. The body
    goes down to the ground and leaves 1 px free all around the wheel."""
    im, d = canvas()
    d.polygon(P([(1, 2), (3, 0), (11, 0), (12, 2), (15, 2), (15, 4), (1, 4)]), fill=0)  # lid
    d.polygon(P([(2, 5), (13, 5), (12, 16), (3, 16)]), fill=0)  # body
    icon = finish_box(im, 140).crop((0, 0, 16, 16))
    im, d = canvas()
    d.ellipse(R(9, 11, 14, 16), fill=0)
    d.rectangle(R(11, 13, 12, 14), fill=255)
    wheel = finish_box(im, 140).crop((0, 0, 16, 16))
    solid = wheel.copy()
    solid.putpixel((11, 13), 0)
    dots = [(x, y) for x in range(16) for y in range(16) if solid.getpixel((x, y)) == 0]
    for x, y in dots:
        icon.paste(255, (x - 1, y - 1, min(x + 2, 16), min(y + 2, 16)))
    for x, y in dots:
        icon.putpixel((x, y), wheel.getpixel((x, y)))
    return icon


ICONS = [("kBinIcon", "Restmülltonne", bin_icon),
         ("kBananaIcon", "Biotonne", banana),
         ("kPaperIcon", "Papiertonne", paper),
         ("kRecyclingIcon", "Gelbe Tonne (recycling)", recycling),
         ("kGlassIcon", "Glas", glass),
         ("kLeafIcon", "Grünschnitt", leaf),
         ("kOtherIcon", "Sonstiges, and every name that is not known", wheelie),
         ("kTitleIcon", "Beside the title", title)]


def rows(im):
    stride = (im.width + 7) // 8
    out = []
    for y in range(im.height):
        value = 0
        for x in range(im.width):
            if im.getpixel((x, y)) == 0:
                value |= 1 << (stride * 8 - 1 - x)
        out.append(value.to_bytes(stride, "big"))
    return b"".join(out)


def write():
    lines = ["// Generated by tools/icongen/garbage_icons.py - do not edit.\n",
             "// clang-format off\n",
             '#include "widgets/garbage/icons.h"\n\n',
             "namespace widgets::garbage {\n\nnamespace {\n\n"]
    for name, comment, fn in ICONS:
        data = rows(fn())
        lines.append("// %s\nconst uint8_t %sBits[] = {\n" % (comment, name))
        for i in range(0, len(data), 12):
            lines.append("    " + ", ".join("0x%02X" % b for b in data[i:i + 12]) + ",\n")
        lines.append("};\n\n")
    lines.append("}  // namespace\n\n")
    for name, _, fn in ICONS:
        lines.append("const ui::Icon %s = {%d, %d, %sBits};\n" % ((name,) + fn().size + (name,)))
    lines.append("\n}  // namespace widgets::garbage\n")
    OUT.write_text("".join(lines), encoding="utf-8", newline="\n")
    print("wrote", OUT)


def preview(path):
    sheet = Image.new("RGB", (len(ICONS) * 190 + 20, 170), "white")
    for i, (_, _, fn) in enumerate(ICONS):
        ic = fn()
        sheet.paste(ic.resize((N * 6, N * 6), Image.NEAREST).convert("RGB"), (20 + i * 190, 16))
        sheet.paste(ic.convert("RGB"), (20 + i * 190 + N * 6 + 14, 16))
    sheet.save(path)


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--preview":
        preview(sys.argv[2])
    else:
        write()
