#!/usr/bin/env python3
"""dosmast.py -- the MS-DOS builds' mastheads, row colours and font, from
the same logos and looks (tools/looks.py) as the other ports
(tools/mkmast.py draws them).

  python3 -I tools/dosmast.py

All three screens are 320 x 200: a 320 x 40 masthead over 20 rows of 40
columns. A pixel there is 5/6 as wide as it is tall on a 4:3 screen.

  cga   TICKER.EXE, mode 4: four colours on the screen at once. Each feed
        picks its own: the background (any of the 16) and one of the four
        palettes (0 or 1, low or high intensity), the set that draws its
        logo and its rows best, or the look's `cga` override
        (dict(bg=, pal=, hi=)). The whole screen takes them when the feed's
        masthead comes in. The masthead is an LZ stream of its 40 lines in
        order (src/msdos/unlz.c's unlz_lines puts them in the screen's two
        banks: the even lines at B800:0000, the odd at B800:2000), 80 bytes
        a line, 4 pixels a byte, the leftmost in the top bits.
  jr    TICKERJR.EXE (PCjr, Tandy 1000), mode 9: the 16 RGBI colours. Each
        look colour is the nearest (a grey by its lightness), or the look's
        `rgbi` override; every pixel the nearest look colour. An LZ stream
        of the 40 lines in order (unlz_lines: line y in bank y & 3, at
        B800:(y & 3) * 2000h), 160 bytes a line, 2 pixels a byte, the left
        one in the top nibble. (In the banks' order it packed 43% bigger.)
  vga   TICKVGA.EXE, mode 13h: 256 colours. A masthead keeps its anti-
        aliasing in up to 32 colours (the look's colours and blends of each
        pair), which go in a DAC bank of their own; the rows' colours are
        fixed DAC entries from 1 up. Each masthead is its 32 colours (6-bit
        R, G, B) and then one LZ stream of 12800 bytes (0-31: the decoder
        adds the bank's base to each byte it copies as it is).

The rows' colours are each look's `card` (bg, title, who, body, cursor) in
the screen's colours; a text colour that would be the row's background
takes the next nearest instead (or the look's `cga_card` / `rgbi_card`).

LZ is mkmast's code (tmsmast.lz finds the matches).

Output:
  src/msdos/gen/font.c        dos_font[97 * 8]: ' '-DEL in the Namco font
                              with drawn lower case (tools/adamfont.py), then
                              the cursor, 8 bytes each, MSB left
  src/msdos/{cga,jr,vga}/gen/mast.c
                              dos_mast[f] (far), dos_card[f][5]; and
                              cga_look[f] = bg | hi << 4, pal (CGA) or
                              vga_cdac[] (VGA: the rows' DAC entries)
  docs/msdos-{cga,jr,vga}-mastheads.png
                              every masthead over a sample of its rows

Needs Pillow and rsvg-convert.
"""

import collections
import math
import os
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import adamfont  # noqa: E402
import mkmast  # noqa: E402
import tmsmast  # noqa: E402
from feeds import FEEDS  # noqa: E402
from looks import LOOKS  # noqa: E402

WIDTH, LINES = 320, 40
PIXEL_ASPECT = 5 / 6
VGA_COLOURS = 32
CURSOR = [0xFE] * 7 + [0x00]
CARD = ("bg", "title", "who", "body", "cursor")

# The 16 RGBI colours, as a CGA (or a PCjr) shows them
RGBI = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170),
        (170, 85, 0), (170, 170, 170), (85, 85, 85), (85, 85, 255), (85, 255, 85),
        (85, 255, 255), (255, 85, 85), (255, 85, 255), (255, 255, 85), (255, 255, 255)]
# mode 4's foreground sets: (palette, intensity) -> colours 1-3
CGA_SETS = [((0, 0), (2, 4, 6)), ((0, 1), (10, 12, 14)),
            ((1, 0), (3, 5, 7)), ((1, 1), (11, 13, 15))]
# how much each row colour counts against the masthead's pixels, choosing a
# CGA palette (the rows fill four times the masthead's area)
CARD_WEIGHT = dict(bg=3.0, title=2.0, who=1.0, body=1.5, cursor=0.3)

rgb = mkmast.rgb
dist = mkmast.dist


def render(fid, look):
    """The masthead as 320 x 40 RGB, anti-aliased, and its first rule line."""
    mkmast.WIDTH, mkmast.LINES = WIDTH, LINES
    mkmast.PIXEL_ASPECT = PIXEL_ASPECT
    mkmast.MAX_W = round(246 / (160 * 1.716) * WIDTH * PIXEL_ASPECT)
    img, band0 = mkmast.draw(fid, look)
    return img.resize((WIDTH, LINES), Image.BOX), band0


def look_lines(look, small, band0):
    """Every pixel as the nearest of the look's colours (its hex), the rule
    lines as their rule's."""
    src = [look["bg"]] + look["colors"]
    memo = {}
    lines = []
    for y in range(LINES):
        if y >= band0:
            top, col = band0, None
            for c, n in look.get("rules", []):
                if top <= y < top + n:
                    col = c
                top += n
            lines.append([col] * WIDTH)
            continue
        row = []
        for x in range(WIDTH):
            p = small.getpixel((x, y))
            if p not in memo:
                memo[p] = min(src, key=lambda c: dist(p, rgb(c)))
            row.append(memo[p])
        lines.append(row)
    return lines


def nearest(c, cols, avoid=None):
    """The index of the colour in cols nearest c, not `avoid`."""
    return min((i for i in range(len(cols)) if i != avoid), key=lambda i: dist(cols[i], c))


def lz_check(data):
    packed = tmsmast.lz(data, window=0xFFFF)
    assert mkmast.unlz(packed) == data
    return packed


def c_bytes(name, data, far=True):
    out = ["static const uint8_t %s%s[] = {" % ("__far " if far else "", name)]
    for i in range(0, len(data), 16):
        out.append("    " + ", ".join("0x%02X" % b for b in data[i:i + 16]) + ",")
    out.append("};")
    return out


# ---- CGA ------------------------------------------------------------------

def cga_map(look, pens):
    """(each look colour -> pen index, the card's pen indices) under pens
    (four RGBI colours), and what it costs."""
    cols = [RGBI[p] for p in pens]
    m = {}
    mb = nearest(rgb(look["bg"]), cols)
    m[look["bg"].upper()] = mb
    for h in look["colors"]:
        m.setdefault(h.upper(), nearest(rgb(h), cols, avoid=mb))
    for h, _ in look.get("rules", []):
        m.setdefault(h.upper(), nearest(rgb(h), cols))
    card = {"bg": nearest(rgb(look["card"]["bg"]), cols)}
    for k in CARD[1:]:
        card[k] = nearest(rgb(look["card"][k]), cols, avoid=card["bg"])
    card.update(look.get("cga_card", {}))
    return m, card


def cga_choose(fid, look, lines):
    counts = collections.Counter(h.upper() for row in lines for h in row)
    if "cga" in look:
        o = look["cga"]
        cols = dict(CGA_SETS)[(o["pal"], o["hi"])]
        return o["bg"], o["pal"], o["hi"], [o["bg"]] + list(cols)
    best = None
    for bg in range(16):
        for (pal, hi), cols in CGA_SETS:
            pens = [bg] + list(cols)
            if bg in cols:
                continue
            m, card = cga_map(look, pens)
            cost = sum(n * dist(RGBI[pens[m[h]]], rgb(h)) for h, n in counts.items())
            for k in CARD:
                cost += CARD_WEIGHT[k] * WIDTH * LINES * \
                    dist(RGBI[pens[card[k]]], rgb(look["card"][k]))
            if best is None or cost < best[0]:
                best = (cost, bg, pal, hi, pens)
    return best[1:]


def cga_build(fid, look, small, band0):
    lines = look_lines(look, small, band0)
    bg, pal, hi, pens = cga_choose(fid, look, lines)
    m, card = cga_map(look, pens)
    px = [[m[h.upper()] for h in row] for row in lines]
    data = []
    for row in px:
        for x in range(0, WIDTH, 4):
            data.append(row[x] << 6 | row[x + 1] << 4 | row[x + 2] << 2 | row[x + 3])
    packed = lz_check(data)
    show = [[RGBI[pens[i]] for i in row] for row in px]
    cardrgb = {k: RGBI[pens[card[k]]] for k in CARD}
    return dict(packed=packed, card=[card[k] for k in CARD], show=show, cardrgb=cardrgb,
                look=(bg | hi << 4, pal),
                note="bg %d pal %d%s" % (bg, pal, " hi" if hi else ""))


# ---- PCjr / Tandy ------------------------------------------------------------

def rgbi(hexs, look):
    over = {k.upper(): v for k, v in look.get("rgbi", {}).items()}
    if hexs.upper() in over:
        return over[hexs.upper()]
    c = rgb(hexs)
    if max(c) - min(c) < 30:
        y = sum(c) / 3
        return 0 if y < 43 else 8 if y < 128 else 7 if y < 213 else 15
    return nearest(c, RGBI)


def jr_build(fid, look, small, band0):
    lines = look_lines(look, small, band0)
    px = [[rgbi(h, look) for h in row] for row in lines]
    card = {"bg": rgbi(look["card"]["bg"], look)}
    for k in CARD[1:]:
        c = rgbi(look["card"][k], look)
        if c == card["bg"]:
            c = nearest(rgb(look["card"][k]), RGBI, avoid=card["bg"])
        card[k] = c
    card.update(look.get("rgbi_card", {}))
    data = []
    for row in px:
        for x in range(0, WIDTH, 2):
            data.append(row[x] << 4 | row[x + 1])
    packed = lz_check(data)
    show = [[RGBI[i] for i in row] for row in px]
    return dict(packed=packed, card=[card[k] for k in CARD], show=show,
                cardrgb={k: RGBI[card[k]] for k in CARD}, note="")


# ---- VGA ------------------------------------------------------------------------

def dac6(c):
    return tuple(v >> 2 for v in c)


def dac_rgb(d):
    return tuple(v << 2 | v >> 4 for v in d)


def vga_palette(look):
    """The look's colours, then blends of each pair, VGA_COLOURS at most."""
    base = []
    for h in [look["bg"]] + look["colors"] + [c for c, _ in look.get("rules", [])] + \
            ([look["border"]] if look.get("border") else []):
        c = rgb(h)
        if c not in base:
            base.append(c)
    pairs = [(a, b) for i, a in enumerate(base) for b in base[i + 1:]]
    for steps in (6, 4, 3, 2, 1):
        pal = list(base)
        for a, b in pairs:
            for s in range(1, steps + 1):
                t = s / (steps + 1)
                c = tuple(round(a[k] + (b[k] - a[k]) * t) for k in range(3))
                if c not in pal:
                    pal.append(c)
        if len(pal) <= VGA_COLOURS:
            break
    assert len(pal) <= VGA_COLOURS, look["logo"]
    return pal


def vga_build(fid, look, small, band0, cdac):
    pal = vga_palette(look)
    d6 = [dac6(c) for c in pal]
    shown = [dac_rgb(d) for d in d6]
    memo = {}
    px = []
    for y in range(LINES):
        row = []
        for x in range(WIDTH):
            p = small.getpixel((x, y))
            if p not in memo:
                memo[p] = nearest(p, pal)
            row.append(memo[p])
        px.append(row)
    dacbytes = []
    for d in d6 + [(0, 0, 0)] * (VGA_COLOURS - len(d6)):
        dacbytes += list(d)
    packed = dacbytes + lz_check([i for row in px for i in row])
    card = []
    for k in CARD:
        d = dac6(rgb(look["card"][k]))
        if d not in cdac:
            cdac.append(d)
        card.append(cdac.index(d))
    show = [[shown[i] for i in row] for row in px]
    return dict(packed=packed, card=card, show=show,
                cardrgb={k: dac_rgb(cdac[card[i]]) for i, k in enumerate(CARD)},
                note="%d colours" % len(pal))


# ---- output -----------------------------------------------------------------------

SAMPLE = [("title", "New masthead today, colours from the"),
          ("title", "brand's own site"),
          ("who", "Jane Example"),
          ("body", "The ticker types it at 300 baud, a row"),
          ("body", "at a time..."),
          ("cursor", "")]


def preview(path, results, font, title):
    tiles = []
    for fid, r in results:
        h = LINES + len(SAMPLE) * 8
        im = Image.new("RGB", (WIDTH, h), r["cardrgb"]["bg"])
        p = im.load()
        for y in range(LINES):
            for x in range(WIDTH):
                p[x, y] = r["show"][y][x]
        for i, (kind, s) in enumerate(SAMPLE):
            fg = r["cardrgb"][kind]
            g = [(CURSOR, 0)] if kind == "cursor" else \
                [(font[(ord(ch) - 32) * 8:(ord(ch) - 31) * 8], n) for n, ch in enumerate(s)]
            for bits, n in g:
                for yy in range(8):
                    for xx in range(8):
                        if bits[yy] & (0x80 >> xx):
                            p[n * 8 + xx, LINES + i * 8 + yy] = fg
        im = im.resize((round(WIDTH * PIXEL_ASPECT * 2), h * 2), Image.NEAREST)
        tiles.append(("%s  (%s)" % (fid, r["note"]) if r["note"] else fid, im))
    tw, th = tiles[0][1].size
    ncol = 3
    sheet = Image.new("RGB", (ncol * (tw + 12) + 12,
                              math.ceil(len(tiles) / ncol) * (th + 30) + 40), (40, 40, 40))
    d = ImageDraw.Draw(sheet)
    d.text((12, 12), title, fill=(255, 255, 255))
    for i, (name, im) in enumerate(tiles):
        x, y = 12 + (i % ncol) * (tw + 12), 40 + (i // ncol) * (th + 30)
        d.text((x, y), name, fill=(220, 220, 220))
        sheet.paste(im, (x, y + 16))
    sheet.save(path)


def write_mast(build, results, extra):
    out = ["/* GENERATED by tools/dosmast.py from tools/looks.py and assets/logos; do not edit.",
           "   See tools/dosmast.py for the layout. */", "",
           "#include <stdint.h>", "", '#include "../../../gen/feeds.h"', ""]
    total = 0
    for fid, r in results:
        out.append("/* %s: %d bytes */" % (fid, len(r["packed"])))
        out += c_bytes("m_" + fid, r["packed"])
        out.append("")
        total += len(r["packed"])
    out.append("const uint8_t __far *const dos_mast[FEED_COUNT] = {")
    out.append("    " + ", ".join("m_" + fid for fid, _ in results) + ",")
    out.append("};")
    out.append("")
    out.append("/* bg, title, who, body, cursor */")
    out.append("const uint8_t dos_card[FEED_COUNT][5] = {")
    for fid, r in results:
        out.append("    { %s },   /* %s */" % (", ".join("%3d" % c for c in r["card"]), fid))
    out.append("};")
    out += extra
    path = os.path.join(ROOT, "src", "msdos", build, "gen", "mast.c")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as fh:
        fh.write("\n".join(out) + "\n")
    return total


def write_font(font):
    data = list(font) + CURSOR
    out = ["/* GENERATED by tools/dosmast.py from tools/adamfont.py; do not edit.",
           "   ' '-DEL, then the cursor: 8 bytes each, MSB left. */", "",
           "#include <stdint.h>", "", "const uint8_t dos_font[97 * 8] = {"]
    for i in range(0, len(data), 8):
        out.append("    " + ", ".join("0x%02X" % b for b in data[i:i + 8]) + ",")
    out.append("};")
    path = os.path.join(ROOT, "src", "msdos", "gen", "font.c")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as fh:
        fh.write("\n".join(out) + "\n")


def main():
    font = adamfont.font()
    write_font(font)
    cga, jr, vga = [], [], []
    cdac = [(0, 0, 0)]
    for f in FEEDS:
        fid = f["id"]
        look = LOOKS[fid]
        small, band0 = render(fid, look)
        cga.append((fid, cga_build(fid, look, small, band0)))
        jr.append((fid, jr_build(fid, look, small, band0)))
        vga.append((fid, vga_build(fid, look, small, band0, cdac)))

    extra = ["", "/* the BIOS's colour select (bg | intensity << 4), then the palette */",
             "const uint8_t cga_look[FEED_COUNT][2] = {"]
    for fid, r in cga:
        extra.append("    { 0x%02X, %d },   /* %s */" % (r["look"][0], r["look"][1], fid))
    extra.append("};")
    n_cga = write_mast("cga", cga, extra)
    n_jr = write_mast("jr", jr, [])
    assert len(cdac) <= 192 - 1
    extra = ["", "/* the rows' DAC entries from 0 (6-bit R, G, B) */",
             "const uint8_t vga_ncard = %d;" % len(cdac),
             "const uint8_t vga_cdac[%d * 3] = {" % len(cdac)]
    for d in cdac:
        extra.append("    %2d, %2d, %2d," % d)
    extra.append("};")
    n_vga = write_mast("vga", vga, extra)

    docs = os.path.join(ROOT, "docs")
    preview(os.path.join(docs, "msdos-cga-mastheads.png"), cga, font,
            "CGA (TICKER.EXE): each feed's palette, as the screen shows it while that feed's "
            "masthead is up")
    preview(os.path.join(docs, "msdos-jr-mastheads.png"), jr, font,
            "PCjr / Tandy 1000 (TICKERJR.EXE): 16 colours")
    preview(os.path.join(docs, "msdos-vga-mastheads.png"), vga, font,
            "VGA / MCGA (TICKVGA.EXE): 256 colours")
    print("packed: CGA %d, PCjr %d, VGA %d bytes; %d row colours on the VGA" %
          (n_cga, n_jr, n_vga, len(cdac)))


if __name__ == "__main__":
    main()
