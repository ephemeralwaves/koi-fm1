#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Writes app/chengyu.h: the four characters of the opening, brushed stroke by stroke here (no font is used).
A stroke is points x, y (0 .. 100) and the brush's half width there; '~' bends it through them, '-' keeps its corners."""
import math, sys
from pathlib import Path
from PIL import Image, ImageDraw

SIZE = 32
GLYPHS = {
    "you": ["~ 9,13,2 15,17,4 20,23,3", "~ 3,37,2 9,40,4 14,45,3", "~ 5,88,4 11,82,3 22,60,.8",
            "~ 40,6,2 44,10,4 46,16,3", "- 27,28,3 57,24,3.4", "- 37,45,2.6 54,42,3.6 52,72,3.2 48,88,3.4 40,81,.8", "~ 40,28,3.4 37,58,3 24,91,.8",
            "~ 71,6,3.8 67,19,3 60,32,.8", "- 67,22,2.8 94,18,3.4", "~ 64,41,2.6 75,40,3 86,38,3.8 81,47,2.6 75,54,1.6", "~ 75,53,2.6 79,70,3.4 77,88,3.6 74,92,3 66,85,.8", "- 58,67,3 97,62,3.6"],
    "yu": ["~ 41,5,4 32,20,3 17,36,.8", "~ 36,19,2.6 50,18,3 63,16,3.8 57,26,2.8 49,35,1.4", "- 23,38,3.4 28,75,3", "- 24,39,2.8 78,35,3.8 72,75,3.2", "- 29,56,2.4 72,54,2.6", "- 50,38,2.8 50,73,2.6", "- 28,73,2.6 72,72,2.8", "~ 5,93,3.6 50,90,3 95,90,4.2"],
    "chu": ["- 23,19,3.6 25,45,3 76,42,3", "- 77,17,3.8 76,47,2.8", "- 50,5,4 50,87,3.2", "- 13,56,3.8 15,89,3.2 86,86,3.2", "- 87,54,3.8 86,94,3"],
    "ting": ["- 7,31,3.4 11,67,2.8", "- 8,32,2.6 33,29,3.6 30,63,2.8", "- 11,60,2.4 31,58,2.6", "~ 86,8,3.8 72,16,3 53,22,1.2", "~ 54,21,3.4 52,58,3.2 36,93,.8", "- 53,47,2.8 97,42,3.8", "~ 75,45,3.4 75,70,3.2 75,97,1.8"],
}

def bend(p):
    q = [p[0]] + p + [p[-1]]
    o = []
    for i in range(1, len(q) - 2):
        for k in range(24):
            t = k / 24
            o.append([0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3) for a, b, c, d in zip(*q[i - 1:i + 3])])
    return o + [p[-1]]

def glyph(strokes, size, up=16):
    n = size * up
    im = Image.new("L", (n, n))
    d = ImageDraw.Draw(im)
    s = n / 104
    for st in strokes:
        kind, *ps = st.split()
        p = [[float(v) for v in q.split(",")] for q in ps]
        p = bend(p) if kind == "~" else p
        for a, b in zip(p, p[1:]):
            m = max(2, int(math.dist(a[:2], b[:2]) * 3))
            for k in range(m + 1):
                x, y, w = (u + (v - u) * k / m for u, v in zip(a, b))
                w = max(w, .8) * 1.12
                d.ellipse([(x + 2 - w) * s, (y + 2 - w) * s, (x + 2 + w) * s, (y + 2 + w) * s], fill=255)
    return im.resize((size, size), Image.BOX)

if __name__ == "__main__":
    out = ["/* SPDX-License-Identifier: GPL-3.0-only */", "/* Made by tools/brush.py: you yu chu ting, the swimming fish come out to listen. Two pixels a byte, the left one high. */",
           f"#define CY_N {SIZE}", f"static const uint8_t CHENGYU[4][{SIZE * SIZE // 2}] = {{"]
    for name, st in GLYPHS.items():
        px = [min(15, (v + 8) // 17) for v in glyph(st, SIZE).tobytes()]
        by = [px[i] << 4 | px[i + 1] for i in range(0, len(px), 2)]
        out.append(f"    {{   /* {name} */")
        out += ["        " + ", ".join(map(str, by[i:i + 32])) + "," for i in range(0, len(by), 32)]
        out.append("    },")
    Path(__file__).resolve().parent.parent.joinpath("app/chengyu.h").write_text("\n".join(out + ["};", ""]), newline="\n")
    if len(sys.argv) > 1:
        sheet = Image.new("L", (4 * 260, 330))
        for i, st in enumerate(GLYPHS.values()):
            sheet.paste(glyph(st, 250, 4), (i * 260, 0))
            sheet.paste(glyph(st, SIZE), (i * 36 + 20, 280))
        sheet.save(sys.argv[1])
