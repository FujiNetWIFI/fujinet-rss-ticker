#!/usr/bin/env python3
"""
mkmast.py -- every feed's masthead and row colours for the 5200:
src/atari/gen/mast.s (the 5200 and the 800 both), plus previews in _cache/.

  mkmast.py [--bios FILE]

A masthead is 40 lines of ANTIC mode E: 160 pixels a line, 2 bits a pixel,
four colours (COLBK, COLPF0-2). It is drawn from the logo in assets/logos
on its brand background (tools/looks.py), with any accent rules under it as
bands of their own: a DLI at each band's top changes the colours. Band 0
takes the background and the logo's colours, each pixel the nearest.

A mode E pixel is a colour clock wide and a scanline tall: on NTSC that is
1.716 times as wide as it is tall, so the logo is drawn 1.716 times
narrower than it shows.

Each Atari colour is the nearest in atari800's NTSC palette, unless the
look overrides it. Outside GTIA modes there are only 8 luminances.

mast.s holds, per feed:
  - the masthead, packed: 0 ends it; 1-127, that many bytes as they are;
    128-255, (c - 125) bytes copied from what was unpacked already, the
    next two bytes (low first) back;
  - its bands: how many, the line each after the first starts on, then
    COLBK, COLPF0, COLPF1, COLPF2 for each;
  - the rows' colours: pal_bk (COLBK), pal_t (COLPF0, the title), pal_w
    (COLPF1, the author or time), pal_b (COLPF2, the body), pal_c (COLPF3,
    the cursor).

_cache/mastheads.png shows every masthead over a sample of its rows, as a
TV would (with --bios, the 5200 BIOS ROM, in its own font).

Needs Pillow and rsvg-convert.
"""

import argparse
import io
import math
import os
import subprocess
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from feeds import FEEDS  # noqa: E402
from looks import LOOKS  # noqa: E402

WIDTH, LINES = 160, 40
PIXEL_ASPECT = 1.716
SCALE = 8                               # drawing scale: units a scanline
MAX_W = 246                             # the logo's widest, in scanline units
BANDS_MAX = 5
OUT_S = os.path.join(ROOT, "src", "atari", "gen", "mast.s")
CACHE = os.path.join(ROOT, "_cache")


def ntsc_palette():
    """atari800's default NTSC palette (colours_ntsc.c, standard preset)."""
    gamma = 2.35
    black, white = 16 / 255.0, 235 / 255.0
    color_delay = 26.8 * math.pi / 180.0
    start = 303.0 * math.pi / 180.0
    luma = [0.6941, 0.7091, 0.7241, 0.7401, 0.7560, 0.7741, 0.7931, 0.8121,
            0.8260, 0.8470, 0.8700, 0.8930, 0.9160, 0.9420, 0.9690, 1.0000]

    def to_srgb(c):
        c = c ** gamma if c >= 0 else c / 12.92
        return c * 12.92 if c <= 0.0031308 else 1.055 * c ** (1 / 2.4) - 0.055

    pal = []
    for cr in range(16):
        angle = start + (cr - 1) * color_delay
        sat = 0.175 if cr else 0.0
        i, q = math.cos(angle) * sat, math.sin(angle) * sat
        for lm in range(16):
            y = (luma[lm] - luma[0]) / (luma[15] - luma[0])
            y = y * (white - black) + black
            r = y + 0.9563 * i + 0.6210 * q
            g = y - 0.2721 * i - 0.6474 * q
            b = y - 1.1070 * i + 1.7046 * q
            pal.append(tuple(max(0, min(255, int(to_srgb(v) * 255)))
                             for v in (r, g, b)))
    return pal


PAL = ntsc_palette()


def rgb(hexs):
    h = hexs.lstrip("#")
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def dist(a, b):
    # weighted RGB distance ("redmean"), good enough to pick a palette entry
    rm = (a[0] + b[0]) / 2
    dr, dg, db = a[0] - b[0], a[1] - b[1], a[2] - b[2]
    return (2 + rm / 256) * dr * dr + 4 * dg * dg + (2 + (255 - rm) / 256) * db * db


def atari(hexs, look):
    over = {k.upper(): v for k, v in look.get("atari", {}).items()}
    if hexs.upper() in over:
        return over[hexs.upper()]
    c = rgb(hexs)
    return min((n for n in range(256) if not n & 1), key=lambda n: dist(PAL[n], c))


def load_logo(name, height_px):
    path = os.path.join(ROOT, "assets", "logos", name)
    if name.endswith(".svg"):
        png = subprocess.run(["rsvg-convert", "-h", str(height_px), path],
                             check=True, capture_output=True).stdout
        return Image.open(io.BytesIO(png)).convert("RGBA")
    im = Image.open(path).convert("RGBA")
    w = round(im.size[0] * height_px / im.size[1])
    return im.resize((w, height_px), Image.LANCZOS)


def draw(fid, look):
    """The masthead in display space: (image, the lines band 0 covers)."""
    unit_w = round(WIDTH * PIXEL_ASPECT * SCALE)
    rules = look.get("rules", [])
    band0 = LINES - sum(n for _, n in rules)
    canvas = Image.new("RGBA", (unit_w, LINES * SCALE), rgb(look["bg"]) + (255,))

    # the logo (and any words after it), as tall as allowed and as fits
    h = look["height"]
    for _ in range(40):
        logo = load_logo(look["logo"], h * SCALE)
        if "crop" in look:
            x0, x1 = look["crop"]
            logo = logo.crop((round(x0 * logo.size[0]), 0, round(x1 * logo.size[0]),
                              logo.size[1]))
        parts = [logo]
        if "text" in look:
            s, font, col = look["text"]
            f = ImageFont.truetype(font, round(h * SCALE * 0.62))
            box = f.getbbox(s)
            words = Image.new("RGBA", (box[2] + SCALE * 2, h * SCALE), (0, 0, 0, 0))
            ImageDraw.Draw(words).text((SCALE * 2, (h * SCALE - (box[3] + box[1])) // 2),
                                       s, font=f, fill=rgb(col))
            parts.append(words)
        total = sum(p.size[0] for p in parts) + (len(parts) - 1) * SCALE * 2
        if total <= MAX_W * SCALE or h <= 8:
            break
        h -= 1
    x = (unit_w - total) // 2 if look.get("align", "center") == "center" else 8 * SCALE
    y = (band0 * SCALE - h * SCALE) // 2
    for p in parts:
        if look.get("border") and p is logo:
            ImageDraw.Draw(canvas).rectangle(
                (x - SCALE, y - SCALE, x + p.size[0] + SCALE - 1, y + p.size[1] + SCALE - 1),
                fill=rgb(look["border"]))
        canvas.alpha_composite(p, (x, y))
        x += p.size[0] + SCALE * 2

    top = band0
    for col, n in rules:
        ImageDraw.Draw(canvas).rectangle((0, top * SCALE, unit_w, (top + n) * SCALE - 1),
                                         fill=rgb(col))
        top += n
    return canvas.convert("RGB"), band0


def quantise(fid, look):
    """(rows of 2-bit codes, bands as (start line, [4 hex colours]))."""
    img, band0 = draw(fid, look)
    small = img.resize((WIDTH, LINES), Image.BOX)
    cols0 = [look["bg"]] + look["colors"]
    cols0 += [cols0[-1]] * (4 - len(cols0))
    bands = [(0, cols0)]
    top = band0
    for col, n in look.get("rules", []):
        bands.append((top, [col] * 4))
        top += n
    assert len(bands) <= BANDS_MAX, fid
    # the DLIs go on the line above each band and on the last line: no two
    # may be on lines in a row (mode E lines are a scanline each), or the
    # second interrupts the first, which then overwrites its colours
    dli = [st - 1 for st, _ in bands[1:]] + [LINES - 1]
    assert all(b - a >= 2 for a, b in zip(dli, dli[1:])) and dli[0] >= 0, \
        "%s: DLIs on lines %s: bands of 2 lines at least" % (fid, dli)
    rows = []
    for y in range(LINES):
        cols = [rgb(c) for c in max(b for b in bands if b[0] <= y)[1]]
        if y >= band0:
            rows.append([0] * WIDTH)
            continue
        rows.append([min(range(4), key=lambda k: dist(small.getpixel((x, y)), cols[k]))
                     for x in range(WIDTH)])
    return rows, bands


def pack_bits(rows):
    out = []
    for row in rows:
        for x in range(0, WIDTH, 4):
            out.append(row[x] << 6 | row[x + 1] << 4 | row[x + 2] << 2 | row[x + 3])
    return out


def lz(data):
    """Greedy LZ77 over the masthead's bytes: a logo's lines repeat the
    lines above them, which a run-length code can't use."""
    out, lit, i = [], [], 0

    def flush():
        nonlocal lit
        while lit:
            out.extend([len(lit[:127])] + lit[:127])
            lit = lit[127:]

    while i < len(data):
        best_len, best_off = 0, 0
        for off in range(1, i + 1):
            n = 0
            while i + n < len(data) and n < 130 and data[i + n] == data[i + n - off]:
                n += 1
            if n > best_len:
                best_len, best_off = n, off
        if best_len >= 4:
            flush()
            out += [best_len + 125, best_off & 0xFF, best_off >> 8]
            i += best_len
        else:
            lit.append(data[i])
            i += 1
    flush()
    return out + [0]


def unlz(packed):
    out, i = [], 0
    while packed[i]:
        c = packed[i]
        if c < 128:
            out += packed[i + 1:i + 1 + c]
            i += 1 + c
        else:
            off = packed[i + 1] | packed[i + 2] << 8
            for _ in range(c - 125):
                out.append(out[-off])
            i += 3
    return out


def lum(n):
    return (n & 0x0F) >> 1


def preview(results, font):
    """Every masthead with a sample of its rows, as a TV shows it."""
    tiles = []
    sample = [("t", "NEW MASTHEAD TODAY,"), ("t", "COLOURS FROM THE"), ("t", "BRAND'S OWN SITE"),
              ("w", "JANE EXAMPLE"), ("b", "THE TICKER TYPES IT"), ("b", "AT 300 BAUD..."),
              ("b", "")]
    for fid, rows, bands, card in results:
        h = LINES + 1 + len(sample) * 8
        im = Image.new("RGB", (WIDTH + 16, h))
        px = im.load()
        for y in range(LINES):
            cols = max(b for b in bands if b[0] <= y)[2]
            for x in range(WIDTH + 16):
                px[x, y] = PAL[cols[0]]
            for x in range(WIDTH):
                px[x + 8, y] = PAL[cols[rows[y][x]]]
        bk = PAL[card["bg"]]
        for y in range(LINES, h):
            for x in range(WIDTH + 16):
                px[x, y] = bk
        for r, (kind, s) in enumerate(sample):
            fg = PAL[card[{"t": "title", "w": "who", "b": "body"}[kind]]]
            if r == len(sample) - 1:
                s, fg = "\\", PAL[card["cursor"]]
            for i, ch in enumerate(s):
                g = ord(ch) - 32
                for yy in range(8):
                    bits = font[g * 8 + yy] if font else 0
                    for xx in range(8):
                        if font is None:
                            on = ch != " " and 1 <= yy <= 6 and 1 <= xx <= 6
                        else:
                            on = bits & (0x80 >> xx)
                        if ch == "\\":
                            on = True
                        if on:
                            px[8 + i * 8 + xx, LINES + 1 + r * 8 + yy] = fg
        im = im.resize((round((WIDTH + 16) * PIXEL_ASPECT * 2), h * 2), Image.NEAREST)
        tiles.append((fid, im))
    tw, th = tiles[0][1].size
    cols = 3
    sheet = Image.new("RGB", (cols * (tw + 12) + 12, math.ceil(len(tiles) / cols) * (th + 30) + 12),
                      (40, 40, 40))
    d = ImageDraw.Draw(sheet)
    for i, (fid, im) in enumerate(tiles):
        x, y = 12 + (i % cols) * (tw + 12), 12 + (i // cols) * (th + 30)
        d.text((x, y), fid, fill=(220, 220, 220))
        sheet.paste(im, (x, y + 16))
    sheet.save(os.path.join(CACHE, "mastheads.png"))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bios", help="the 5200 BIOS ROM (its font, for the preview)")
    args = ap.parse_args()
    font = None
    if args.bios:
        font = open(args.bios, "rb").read()[:512]

    os.makedirs(os.path.dirname(OUT_S), exist_ok=True)
    os.makedirs(CACHE, exist_ok=True)
    results, total = [], 0
    lines = ["; GENERATED by tools/mkmast.py from tools/looks.py and assets/logos; do not edit.",
             ";", "; See tools/mkmast.py for the layout.", "",
             "        .export mast_rle_lo, mast_rle_hi, mast_band_lo, mast_band_hi",
             "        .export pal_bk, pal_t, pal_w, pal_b, pal_c", "", "        .rodata", ""]
    ids = [f["id"] for f in FEEDS]
    lines.append("mast_rle_lo:  .lobytes " + ", ".join("rle_" + i for i in ids))
    lines.append("mast_rle_hi:  .hibytes " + ", ".join("rle_" + i for i in ids))
    lines.append("mast_band_lo: .lobytes " + ", ".join("band_" + i for i in ids))
    lines.append("mast_band_hi: .hibytes " + ", ".join("band_" + i for i in ids))
    cards = []
    for fid in ids:
        look = LOOKS[fid]
        rows, bands = quantise(fid, look)
        abands = [(st, [atari(c, look) for c in cols]) for st, cols in bands]
        card = {k: atari(v, look) for k, v in look["card"].items()}
        for k in ("title", "who", "body", "cursor"):
            if abs(lum(card[k]) - lum(card["bg"])) < 3:
                print("warning: %s: %s $%02X on $%02X is hard to read" %
                      (fid, k, card[k], card["bg"]))
        packed = lz(pack_bits(rows))
        assert unlz(packed) == pack_bits(rows), fid
        total += len(packed)
        cards.append(card)
        results.append((fid, rows, [(st, st, cols) for st, cols in abands], card))
        lines.append("")
        lines.append("; %s: %d bytes packed" % (fid, len(packed)))
        bl = [len(abands)] + [st for st, _ in abands[1:]]
        for _, cols in abands:
            bl += cols
        lines.append("band_%s: .byte %s" % (fid, ", ".join("$%02X" % b for b in bl)))
        lines.append("rle_%s:" % fid)
        for i in range(0, len(packed), 20):
            lines.append("        .byte   " + ",".join("$%02X" % b for b in packed[i:i + 20]))
    lines.append("")
    for key, name in (("bg", "pal_bk"), ("title", "pal_t"), ("who", "pal_w"),
                      ("body", "pal_b"), ("cursor", "pal_c")):
        lines.append("%-7s .byte %s" % (name + ":", ", ".join("$%02X" % c[key] for c in cards)))
    with open(OUT_S, "w") as f:
        f.write("\n".join(lines) + "\n")

    # the preview wants (fid, rows, bands as (start, start, cols), card)
    preview([(fid, rows, [(b[0], None, b[2]) for b in bands], card)
             for fid, rows, bands, card in results], font)
    print("%d mastheads, %d bytes packed (%d unpacked)" %
          (len(results), total, len(results) * WIDTH * LINES // 4))


if __name__ == "__main__":
    main()
