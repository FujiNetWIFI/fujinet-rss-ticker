#!/usr/bin/env python3
"""tmsmast.py -- the Coleco Adam's mastheads and row colours, from the same
logos and looks (tools/looks.py) as the Atari's (tools/mkmast.py).

  python3 -I tools/tmsmast.py [--font FONT]

Each masthead is drawn by mkmast's draw() at the TMS9918's geometry: 256
pixels wide (each 8/7 as wide as tall on a TV), 40 lines, rules included.
Every pixel takes the nearest of the look's colours, and those map to the
nearest TMS9918 colours (or the look's `tms` overrides). Graphics II allows
two colours to each 8-pixel run of a line, so a run with more keeps the
pair that draws it best.

Output:
  src/adam/gen/mast.c     adam_card[f] = bg, title, who, body, cursor;
                          adam_mast[f] = the masthead, LZ-packed (mkmast's
                          code): the 160 characters' patterns, then their
                          colours, 8 bytes each, row by row
  docs/adam-mastheads.png every masthead and a sample of its rows, drawn in
                          the Adam's font made bold, as src/adam/scr.c
                          does (FONT: z88dk's font_8x8_coleco_adam_system.bin)
"""

import argparse
import itertools
import math
import os
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import mkmast  # noqa: E402
from feeds import FEEDS  # noqa: E402
from looks import LOOKS  # noqa: E402

WIDTH, LINES = 256, 40
PIXEL_ASPECT = 8 / 7            # 5.37 MHz pixels on a 6.14 MHz-square TV
COLS, MROWS = WIDTH // 8, LINES // 8
OUT_C = os.path.join(ROOT, "src", "adam", "gen", "mast.c")
OUT_PNG = os.path.join(ROOT, "docs", "adam-mastheads.png")
FONT = os.path.expanduser("~/Workspace/z88dk/libsrc/font/font_8x8/"
                          "font_8x8_coleco_adam_system.bin")

# The TMS9918A's colours (1-15; 0 is transparent), as usually measured
TMS = [None, (0, 0, 0), (33, 200, 66), (94, 220, 120), (84, 85, 237), (125, 118, 252),
       (212, 82, 77), (66, 235, 245), (252, 85, 84), (255, 121, 120), (212, 193, 84),
       (230, 206, 128), (33, 176, 59), (201, 91, 186), (204, 204, 204), (255, 255, 255)]
BLACK = 1


def tms(hexs, look):
    """A look's colour as a TMS colour: its `tms` override; a grey goes to
    black, grey or white by how light it is (the nearest colour would make
    #555555 green and #4A525A green); others the nearest."""
    over = {k.upper(): v for k, v in look.get("tms", {}).items()}
    if hexs.upper() in over:
        return over[hexs.upper()]
    c = mkmast.rgb(hexs)
    if max(c) - min(c) < 30:
        y = sum(c) / 3
        return BLACK if y < 112 else 14 if y < 230 else 15
    return min(range(1, 16), key=lambda n: mkmast.dist(TMS[n], c))


def draw(fid, look):
    """(lines of TMS colours, 256 each; the look's bg as a TMS colour)"""
    mkmast.WIDTH, mkmast.LINES = WIDTH, LINES
    mkmast.PIXEL_ASPECT = PIXEL_ASPECT
    mkmast.MAX_W = round(246 / (160 * 1.716) * WIDTH * PIXEL_ASPECT)
    img, band0 = mkmast.draw(fid, look)
    small = img.resize((WIDTH, LINES), Image.BOX)
    src = [look["bg"]] + look["colors"]
    lines = []
    for y in range(LINES):
        if y >= band0:
            top, col = band0, None
            for c, n in look.get("rules", []):
                if top <= y < top + n:
                    col = c
                top += n
            lines.append([(tms(col, look), mkmast.rgb(col))] * WIDTH)
            continue
        row = []
        for x in range(WIDTH):
            p = small.getpixel((x, y))
            h = min(src, key=lambda c: mkmast.dist(p, mkmast.rgb(c)))
            row.append((tms(h, look), p))
        lines.append(row)
    return lines, tms(look["bg"], look)


def squeeze(run, bg):
    """An 8-pixel run of (TMS colour, RGB) to (pattern, fg, bg)."""
    cols = sorted(set(c for c, _ in run))
    if len(cols) > 2:
        def err(pair):
            return sum(min(mkmast.dist(p, TMS[pair[0]]), mkmast.dist(p, TMS[pair[1]]))
                       for _, p in run)
        cols = list(min(itertools.combinations(cols, 2), key=err))
    if len(cols) == 1:
        return 0, cols[0], cols[0]
    a, b = cols
    # the look's background stays the background (it packs better)
    if b == bg or (a != bg and sum(c == b for c, _ in run) > sum(c == a for c, _ in run)):
        a, b = b, a
    back, ink = a, b
    pat = 0
    for i, (c, p) in enumerate(run):
        if c == ink or (c != back and mkmast.dist(p, TMS[ink]) < mkmast.dist(p, TMS[back])):
            pat |= 0x80 >> i
    return pat, ink, back


def encode(lines, bg):
    pats, cols = [], []
    for r in range(MROWS):
        for x in range(COLS):
            for k in range(8):
                pat, ink, back = squeeze(lines[r * 8 + k][x * 8:x * 8 + 8], bg)
                pats.append(pat)
                cols.append(ink << 4 | back)
    return pats + cols


def lz(data, window=4096):
    """mkmast.lz's code, with the matches found through a table of 3-byte
    prefixes (mkmast's search is too slow for 2560 bytes)."""
    out, lit, i = [], [], 0
    where = {}

    def flush():
        nonlocal lit
        while lit:
            out.extend([len(lit[:127])] + lit[:127])
            lit = lit[127:]

    def note(j):
        if j + 3 <= len(data):
            where.setdefault(bytes(data[j:j + 3]), []).append(j)

    while i < len(data):
        best_len, best_off = 0, 0
        for j in reversed(where.get(bytes(data[i:i + 3]), [])):
            if i - j > window:
                break
            n = 0
            while i + n < len(data) and n < 130 and data[i + n] == data[j + n]:
                n += 1
            if n > best_len:
                best_len, best_off = n, i - j
                if n == 130:
                    break
        if best_len >= 4:
            flush()
            out += [best_len + 125, best_off & 0xFF, best_off >> 8]
            for j in range(i, i + best_len):
                note(j)
            i += best_len
        else:
            lit.append(data[i])
            note(i)
            i += 1
    flush()
    return out + [0]


def card_of(fid, look):
    card = {k: tms(v, look) for k, v in look["card"].items()}
    card.update(look.get("tms_card", {}))
    for k in ("title", "who", "body", "cursor"):
        if card[k] == card["bg"]:
            sys.exit("tmsmast.py: %s: %s is the background's colour: add a `tms` override"
                     % (fid, k))
    return card


def preview(results, font):
    sample = [("title", "New masthead today, colours"), ("title", "from the brand's own site"),
              ("who", "Jane Example"), ("body", "The ticker types it at 300"),
              ("body", "baud..."), ("cursor", "")]
    tiles = []
    for fid, data, card in results:
        h = LINES + len(sample) * 8
        im = Image.new("RGB", (WIDTH, h), TMS[card["bg"]])
        px = im.load()
        pats, cols = data[:COLS * MROWS * 8], data[COLS * MROWS * 8:]
        for i in range(COLS * MROWS):
            r, x = divmod(i, COLS)
            for k in range(8):
                pat, col = pats[i * 8 + k], cols[i * 8 + k]
                for b in range(8):
                    c = col >> 4 if pat & (0x80 >> b) else col & 15
                    px[x * 8 + b, r * 8 + k] = TMS[c] if c else TMS[BLACK]
        for r, (kind, s) in enumerate(sample):
            fg = TMS[card[kind]]
            if kind == "cursor":
                for yy in range(7):
                    for xx in range(6):
                        px[xx, LINES + r * 8 + yy] = fg
                continue
            for i, ch in enumerate(s):
                for yy in range(8):
                    bits = font[(ord(ch) - 32) * 8 + yy] if font else 0
                    bits |= bits >> 1           # bold, as src/adam/scr.c draws it
                    for xx in range(8):
                        if bits & (0x80 >> xx):
                            px[i * 8 + xx, LINES + r * 8 + yy] = fg
        im = im.resize((round(WIDTH * PIXEL_ASPECT * 2), h * 2), Image.NEAREST)
        tiles.append((fid, im))
    tw, th = tiles[0][1].size
    ncol = 3
    sheet = Image.new("RGB", (ncol * (tw + 12) + 12, math.ceil(len(tiles) / ncol) * (th + 30) + 12),
                      (40, 40, 40))
    d = ImageDraw.Draw(sheet)
    for i, (fid, im) in enumerate(tiles):
        x, y = 12 + (i % ncol) * (tw + 12), 12 + (i // ncol) * (th + 30)
        d.text((x, y), fid, fill=(220, 220, 220))
        sheet.paste(im, (x, y + 16))
    sheet.save(OUT_PNG)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--font", default=FONT, help="the Adam's font (768 bytes, ' '-DEL)")
    args = ap.parse_args()
    font = open(args.font, "rb").read() if os.path.exists(args.font) else None
    if font is None:
        print("warning: no font at %s: the preview has no text" % args.font)

    os.makedirs(os.path.dirname(OUT_C), exist_ok=True)
    results, total = [], 0
    out = ["/* GENERATED by tools/tmsmast.py from tools/looks.py and assets/logos; do not edit.",
           "   See tools/tmsmast.py for the layout. */", "",
           "#include <stdint.h>", "", '#include "../../gen/feeds.h"', ""]
    cards = []
    for fid in [f["id"] for f in FEEDS]:
        look = LOOKS[fid]
        lines, bg = draw(fid, look)
        data = encode(lines, bg)
        packed = lz(data)
        assert mkmast.unlz(packed) == data, fid
        total += len(packed)
        card = card_of(fid, look)
        cards.append(card)
        results.append((fid, data, card))
        out.append("/* %s: %d bytes packed */" % (fid, len(packed)))
        out.append("static const uint8_t m_%s[] = {" % fid)
        for i in range(0, len(packed), 16):
            out.append("    " + ", ".join("0x%02X" % b for b in packed[i:i + 16]) + ",")
        out.append("};")
        out.append("")
    out.append("const uint8_t *const adam_mast[FEED_COUNT] = {")
    out.append("    " + ", ".join("m_" + f["id"] for f in FEEDS) + ",")
    out.append("};")
    out.append("")
    out.append("/* bg, title, who, body, cursor */")
    out.append("const uint8_t adam_card[FEED_COUNT][5] = {")
    for f, c in zip(FEEDS, cards):
        out.append("    { %2d, %2d, %2d, %2d, %2d },   /* %s */" %
                   (c["bg"], c["title"], c["who"], c["body"], c["cursor"], f["id"]))
    out.append("};")
    with open(OUT_C, "w") as fh:
        fh.write("\n".join(out) + "\n")
    preview(results, font)
    print("%d mastheads, %d bytes packed (%d unpacked)" %
          (len(results), total, len(results) * 2 * COLS * LINES))


if __name__ == "__main__":
    main()
