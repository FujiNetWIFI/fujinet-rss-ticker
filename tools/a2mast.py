#!/usr/bin/env python3
"""a2mast.py -- the Apple II's mastheads and row colours, from the same logos
and looks (tools/looks.py) as the other ports (tools/mkmast.py draws them).

  python3 -I tools/a2mast.py

The screen is HGR, 280 x 192: a 280 x 40 masthead (lines 0-39) over 19 rows
of 20 text cells (tools/a2font.py). An HGR dot is about 0.91 as wide as it
is tall on a 4:3 screen.

Artifact colour: each of the look's colours becomes black, white or one of
the four hues (violet, green, blue, orange), or the look's `a2` override
({hex: "violet"}). A grey goes black or white by its lightness. Every dot of
the masthead takes the nearest look colour; a dot is then lit when its
colour is white, or a hue whose phase it is on (violet and blue light even
dots, green and orange odd ones). A byte's bit 7 (the palette: violet and
green, or blue and orange) goes with the majority of its hue dots; a byte
with no hue in it takes the palette of the byte before it on the line.

The rows: the body is white for every feed. The headline is the brand's
hue: the card's title, or its cursor (accent) when the title is black, grey
or white. The byline (author or time) is the card's `who` when that is
another hue, else the headline's complement (violet-green, blue-orange). The
cursor is the card's cursor, or the headline's hue. `a2_card`
({"title": "orange", ...}) overrides any of them.

Output:
  src/apple2/gen/mast.c       a2_mast[f]: the masthead's 40 lines x 40 bytes
                              in line order, LZ-packed (mkmast's code: 0
                              ends; 1-127 literal bytes; 128-255, c - 125
                              bytes from the next two bytes back);
                              a2_card[f][3]: headline, byline and cursor
                              hues (tools/hgr.py's numbers: 2 violet,
                              3 green, 4 blue, 5 orange)
  docs/apple2-mastheads.png   every masthead over a sample of its rows, as an
                              NTSC set shows them (tools/hgr.py's model)

Needs Pillow and rsvg-convert.
"""

import colorsys
import math
import os
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import a2font  # noqa: E402
import hgr  # noqa: E402
import mkmast  # noqa: E402
import tmsmast  # noqa: E402
from feeds import FEEDS  # noqa: E402
from looks import LOOKS  # noqa: E402

WIDTH, LINES = 280, 40
PIXEL_ASPECT = (4 / 3) * (192 / 280)
HUES = (hgr.VIOLET, hgr.GREEN, hgr.BLUE, hgr.ORANGE)
BY_NAME = {n: i for i, n in enumerate(hgr.NAMES)}
COMPLEMENT = {hgr.VIOLET: hgr.GREEN, hgr.GREEN: hgr.VIOLET,
              hgr.BLUE: hgr.ORANGE, hgr.ORANGE: hgr.BLUE}
OUT_C = os.path.join(ROOT, "src", "apple2", "gen", "mast.c")
OUT_PNG = os.path.join(ROOT, "docs", "apple2-mastheads.png")

rgb = mkmast.rgb
dist = mkmast.dist


def hue_angle(c):
    h, _, _ = colorsys.rgb_to_hsv(*[v / 255 for v in c])
    return h * 360


HUE_AT = {h: hue_angle(hgr.RGB[h]) for h in HUES}


def a2(hexs, look):
    """A look colour as an HGR colour."""
    over = {k.upper(): v for k, v in look.get("a2", {}).items()}
    if hexs.upper() in over:
        return BY_NAME[over[hexs.upper()]]
    c = rgb(hexs)
    h, s, v = colorsys.rgb_to_hsv(*[x / 255 for x in c])
    if v < 0.2:
        return hgr.BLACK
    if s < 0.25:
        luma = (0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2]) / 255
        return hgr.WHITE if luma > 0.45 else hgr.BLACK
    ang = h * 360
    return min(HUES, key=lambda k: min(abs(ang - HUE_AT[k]), 360 - abs(ang - HUE_AT[k])))


def render(fid, look):
    """The masthead as 280 x 40 RGB, anti-aliased, and its first rule line."""
    mkmast.WIDTH, mkmast.LINES = WIDTH, LINES
    mkmast.PIXEL_ASPECT = PIXEL_ASPECT
    mkmast.MAX_W = round(246 / (160 * 1.716) * WIDTH * PIXEL_ASPECT)
    img, band0 = mkmast.draw(fid, look)
    return img.resize((WIDTH, LINES), Image.BOX), band0


def luma(p):
    return 0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2]


def dots(look, small, band0):
    """Every dot as an HGR colour: the nearest look colour's, the rule lines
    their rule's. A white dot with no lit dot beside it would show as a hue
    (a speck between two black strokes): it takes the brighter of its
    neighbours with it."""
    src = [look["bg"]] + look["colors"]
    memo = {}
    lines = []
    for y in range(LINES):
        if y >= band0:
            top, col = band0, look["bg"]
            for c, n in look.get("rules", []):
                if top <= y < top + n:
                    col = c
                top += n
            lines.append([a2(col, look)] * WIDTH)
            continue
        row = []
        for x in range(WIDTH):
            p = small.getpixel((x, y))
            if p not in memo:
                memo[p] = a2(min(src, key=lambda c: dist(p, rgb(c))), look)
            row.append(memo[p])
        for d in range(WIDTH):
            if row[d] != hgr.WHITE:
                continue
            left = d > 0 and lit(row[d - 1], d - 1)
            right = d < WIDTH - 1 and lit(row[d + 1], d + 1)
            if left or right:
                continue
            nb = [n for n in (d - 1, d + 1) if 0 <= n < WIDTH and row[n] == hgr.BLACK]
            if nb:
                n = max(nb, key=lambda n: luma(small.getpixel((n, y))))
                row[n] = hgr.WHITE
        lines.append(row)
    return lines


def lit(c, d):
    return c == hgr.WHITE or (c in (hgr.VIOLET, hgr.BLUE) and d % 2 == 0) or \
        (c in (hgr.GREEN, hgr.ORANGE) and d % 2 == 1)


def encode_line(row):
    """280 HGR colours -> 40 screen bytes."""
    out, pal = [], []
    for b in range(40):
        v, votes = 0, [0, 0]
        for k in range(7):
            d = b * 7 + k
            c = row[d]
            if lit(c, d):
                v |= 1 << k
            if c in hgr.HIGH:
                votes[1] += 1
            elif c in hgr.LOW:
                votes[0] += 1
        out.append(v)
        pal.append(None if votes == [0, 0] else int(votes[1] > votes[0]))
    # a byte with no hue takes the palette before it (or the first one after)
    first = next((p for p in pal if p is not None), 0)
    last = first
    for b in range(40):
        if pal[b] is None:
            pal[b] = last
        last = pal[b]
        out[b] |= 0x80 * pal[b]
    return out


def card(look):
    c = look["card"]
    over = {k: BY_NAME[v] for k, v in look.get("a2_card", {}).items()}

    def hue(field):
        h = a2(c[field], look)
        return h if h in HUES else None

    title = over.get("title") or hue("title") or hue("cursor") or hue("who") or hgr.ORANGE
    who = over.get("who")
    if who is None:
        who = hue("who")
        if who is None or who == title:
            who = COMPLEMENT[title]
    cursor = over.get("cursor") or hue("cursor") or title
    return [title, who, cursor]


SAMPLE = [("title", "New masthead today,"),
          ("title", "colours from the"),
          ("who", "Jane Example"),
          ("body", "The ticker types it"),
          ("body", "at 300 baud, a row"),
          ("body", "at a time..."),
          ("cursor", "")]


def tile(r, font):
    s = hgr.Screen(lines=LINES + len(SAMPLE) * 8)
    for y in range(LINES):
        s.b[y] = list(r["bytes"][y * 40:(y + 1) * 40])
    hues = {"title": r["card"][0], "who": r["card"][1], "body": hgr.WHITE,
            "cursor": r["card"][2]}
    for i, (kind, text) in enumerate(SAMPLE):
        y = LINES + i * 8
        for n, ch in enumerate("\x7f" if kind == "cursor" else text):
            a2font.put(s, y, n, ch, hues[kind], font)
    return s.render(None)


def preview(results, font):
    tiles = [("%s  (headline %s, byline %s, cursor %s)" %
              ((fid,) + tuple(hgr.NAMES[h] for h in r["card"])), tile(r, font))
             for fid, r in results]
    tw, th = tiles[0][1].size
    ncol = 3
    sheet = Image.new("RGB", (ncol * (tw + 12) + 12,
                              math.ceil(len(tiles) / ncol) * (th + 30) + 40), (40, 40, 40))
    d = ImageDraw.Draw(sheet)
    d.text((12, 12), "Apple II HGR: each feed's masthead over its rows (headline, byline, "
           "body, cursor), on tools/hgr.py's NTSC model", fill=(255, 255, 255))
    for i, (name, im) in enumerate(tiles):
        x, y = 12 + (i % ncol) * (tw + 12), 40 + (i // ncol) * (th + 30)
        d.text((x, y), name, fill=(220, 220, 220))
        sheet.paste(im, (x, y + 16))
    sheet.save(OUT_PNG)


def write_c(results):
    out = ["/* GENERATED by tools/a2mast.py from tools/looks.py and assets/logos; do not edit.",
           "   See tools/a2mast.py for the layout. */", "",
           "#include <stdint.h>", "", '#include "../../gen/feeds.h"', ""]
    total = 0
    for fid, r in results:
        out.append("/* %s: %d bytes */" % (fid, len(r["packed"])))
        out.append("static const uint8_t m_%s[%d] = {" % (fid, len(r["packed"])))
        p = r["packed"]
        out += ["    " + ", ".join("0x%02X" % b for b in p[i:i + 16]) + ","
                for i in range(0, len(p), 16)]
        out += ["};", ""]
        total += len(p)
    out.append("const uint8_t *const a2_mast[FEED_COUNT] = {")
    out.append("    " + ", ".join("m_" + fid for fid, _ in results) + ",")
    out.append("};")
    out += ["", "/* headline, byline, cursor: 2 violet, 3 green, 4 blue, 5 orange */",
            "const uint8_t a2_card[FEED_COUNT][3] = {"]
    for fid, r in results:
        out.append("    { %d, %d, %d },   /* %s: %s */" %
                   (tuple(r["card"]) + (fid, ", ".join(hgr.NAMES[h] for h in r["card"]))))
    out.append("};")
    os.makedirs(os.path.dirname(OUT_C), exist_ok=True)
    with open(OUT_C, "w") as fh:
        fh.write("\n".join(out) + "\n")
    return total


def main():
    font = a2font.font()
    results = []
    for f in FEEDS:
        fid = f["id"]
        look = LOOKS[fid]
        small, band0 = render(fid, look)
        data = []
        for row in dots(look, small, band0):
            data += encode_line(row)
        packed = tmsmast.lz(data, window=0xFFFF)
        assert mkmast.unlz(packed) == data
        results.append((fid, dict(bytes=data, packed=packed, card=card(look))))
    total = write_c(results)
    preview(results, font)
    print("packed: %d bytes (%d mastheads)" % (total, len(results)))


if __name__ == "__main__":
    main()
