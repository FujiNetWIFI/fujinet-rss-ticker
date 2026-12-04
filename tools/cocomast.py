#!/usr/bin/env python3
"""
cocomast.py -- the CoCo's mastheads, built from SG4 semigraphics:
src/coco/gen/mast.c, plus a preview in _cache/coco-mastheads.png.

The masthead is the top 4 rows of the VDG's 32 x 16 text screen, each byte
an SG4 block: 2 x 2 pixels in one colour (bits 6-4) on black, so the picture
is 64 x 8 pixels, and every 2 x 2 cell holds one colour at most. The eight:

    G green  Y yellow  B blue  R red  W buff  C cyan  M magenta  O orange

Each feed's masthead is composed here, by hand, from pixel fonts (a bold
5 x 5 and a narrow 3 x 5), coloured blocks with letters cut out of them in
black (white-on-colour brand marks become black-on-colour), small icons and
an accent rule. The composition is checked: one colour a cell.

Each feed also has its accent: the SG4 colour of its posts' divider line and
its cursor (src/coco/scr.c). Never green: the text rows are green, and a
green divider or cursor vanishes on them (TechCrunch and Lifehacker get buff
and cyan).

The preview needs Pillow and an XRoar source tree, for the VDG's
characters (tools/vdg.py); without them it is skipped.
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from feeds import FEEDS  # noqa: E402

W, H = 64, 8
COLOURS = "GYBRWCMO"            # SG4 colour 0-7
OUT_C = os.path.join(ROOT, "src", "coco", "gen", "mast.c")
CACHE = os.path.join(ROOT, "_cache")

def glyphs(text):
    """'A' -> rows, from a block of 'X:' headed glyphs."""
    out, cur = {}, None
    for line in text.strip().splitlines():
        line = line.strip()
        if len(line) == 2 and line[1] == ":":
            cur = line[0]
            out[cur] = []
        elif line:
            out[cur].append(line)
    return out


# A bold 5 x 5 (I is 3 wide).
BIG = glyphs("""
A:
.###.
#...#
#####
#...#
#...#
B:
####.
#...#
####.
#...#
####.
C:
.####
#....
#....
#....
.####
D:
####.
#...#
#...#
#...#
####.
E:
#####
#....
####.
#....
#####
F:
#####
#....
####.
#....
#....
G:
.####
#....
#..##
#...#
.###.
H:
#...#
#...#
#####
#...#
#...#
I:
###
.#.
.#.
.#.
###
J:
..###
...#.
...#.
#..#.
.##..
K:
#...#
#..#.
###..
#..#.
#...#
L:
#....
#....
#....
#....
#####
M:
#...#
##.##
#.#.#
#...#
#...#
N:
#...#
##..#
#.#.#
#..##
#...#
O:
.###.
#...#
#...#
#...#
.###.
P:
####.
#...#
####.
#....
#....
R:
####.
#...#
####.
#..#.
#...#
S:
.####
#....
.###.
....#
####.
T:
#####
..#..
..#..
..#..
..#..
U:
#...#
#...#
#...#
#...#
.###.
V:
#...#
#...#
#...#
.#.#.
..#..
W:
#...#
#...#
#.#.#
##.##
#...#
X:
#...#
.#.#.
..#..
.#.#.
#...#
Y:
#...#
.#.#.
..#..
..#..
..#..
Z:
#####
...#.
..#..
.#...
#####
""")

# A narrow 3 x 5 (M and W are 5 wide, N 4: narrower, they read as H).
SMALL = glyphs("""
A:
.#.
#.#
###
#.#
#.#
B:
##.
#.#
##.
#.#
##.
C:
.##
#..
#..
#..
.##
D:
##.
#.#
#.#
#.#
##.
E:
###
#..
##.
#..
###
F:
###
#..
##.
#..
#..
G:
.##
#..
#.#
#.#
.##
H:
#.#
#.#
###
#.#
#.#
I:
###
.#.
.#.
.#.
###
J:
..#
..#
..#
#.#
.#.
K:
#.#
#.#
##.
#.#
#.#
L:
#..
#..
#..
#..
###
M:
#...#
##.##
#.#.#
#...#
#...#
N:
#..#
##.#
#.##
#..#
#..#
O:
.#.
#.#
#.#
#.#
.#.
P:
##.
#.#
##.
#..
#..
R:
##.
#.#
##.
#.#
#.#
S:
.##
#..
.#.
..#
##.
T:
###
.#.
.#.
.#.
.#.
U:
#.#
#.#
#.#
#.#
###
V:
#.#
#.#
#.#
#.#
.#.
W:
#...#
#...#
#.#.#
##.##
#...#
X:
#.#
#.#
.#.
#.#
#.#
Y:
#.#
#.#
.#.
.#.
.#.
Z:
###
..#
.#.
#..
###
.:
.
.
.
.
#
-:
...
...
###
...
...
""")


class Canvas:
    def __init__(self):
        self.px = [["."] * W for _ in range(H)]

    def put(self, x, y, c):
        if 0 <= x < W and 0 <= y < H:
            self.px[y][x] = c

    def rect(self, x, y, w, h, c):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                self.put(xx, yy, c)

    def text(self, x, y, s, font, c, gap=1, space=2):
        """Draws s at x, y in colour c ('.' cuts black out of a block);
        returns the x after it."""
        for i, ch in enumerate(s):
            if ch == " ":
                x += space
                continue
            g = font[ch]
            for yy, row in enumerate(g):
                for xx, bit in enumerate(row):
                    if bit == "#":
                        self.put(x + xx, y + yy, c)
            x += len(g[0]) + (gap if i < len(s) - 1 else 0)
        return x

    def art(self, x, y, rows):
        for yy, row in enumerate(rows):
            for xx, c in enumerate(row):
                if c != " ":
                    self.put(x + xx, y + yy, c)

    def check(self, fid):
        for cy in range(0, H, 2):
            for cx in range(0, W, 2):
                cols = {self.px[cy + dy][cx + dx] for dy in (0, 1) for dx in (0, 1)} - {"."}
                assert len(cols) <= 1, "%s: cell %d,%d has %s" % (fid, cx // 2, cy // 2, cols)

    def sg4(self):
        out = []
        for cy in range(0, H, 2):
            for cx in range(0, W, 2):
                p = [self.px[cy][cx], self.px[cy][cx + 1], self.px[cy + 1][cx], self.px[cy + 1][cx + 1]]
                lit = [c for c in p if c != "."]
                colour = COLOURS.index(lit[0]) if lit else 0
                bits = sum(8 >> i for i, c in enumerate(p) if c != ".")
                out.append(0x80 | colour << 4 | bits)
        return out


def width(s, font, gap=1, space=2):
    n = 0
    for i, ch in enumerate(s):
        n += space if ch == " " else len(font[ch][0]) + (gap if i < len(s) - 1 else 0)
    return n


def centre(w):
    """The left edge for something w wide, on a cell boundary."""
    return ((W - w) // 2) & ~1


def boxed(cv, x, y, w, h, colour, letter, font):
    """A block of colour with a letter cut out of it, centred."""
    cv.rect(x, y, w, h, colour)
    lw, lh = len(font[letter][0]), len(font[letter])
    cv.text(x + (w - lw + 1) // 2, y + (h - lh + 1) // 2, letter, font, ".")


# ---- the mastheads ----------------------------------------------------------

def bbc(cv):
    # three buff blocks with B B C cut out, and NEWS cut out of a red bar
    for i, ch in enumerate("BBC"):
        boxed(cv, 2 + i * 10, 0, 8, 8, "W", ch, BIG)
    cv.rect(32, 0, 32, 8, "R")
    cv.text(32 + (32 - width("NEWS", BIG)) // 2, 1, "NEWS", BIG, ".")
    return "R"


def techcrunch(cv):
    # the TC mark in green, the name in buff
    tw = width("TECHCRUNCH", SMALL)
    x = centre(12 + 2 + tw)
    cv.rect(x, 1, 6, 2, "G")          # T: a bar ...
    cv.rect(x + 2, 3, 2, 4, "G")      # ... and a stem
    cv.rect(x + 6, 1, 6, 2, "G")      # C: top, side, bottom
    cv.rect(x + 6, 3, 2, 2, "G")
    cv.rect(x + 6, 5, 6, 2, "G")
    cv.text(x + 14, 2, "TECHCRUNCH", SMALL, "W")
    return "W"


def reuters(cv):
    ring = ["  O  O  ",
            " O    O ",
            "O      O",
            "        ",
            "        ",
            "O      O",
            " O    O ",
            "  O  O  "]
    tw = width("REUTERS", BIG)
    x = centre(8 + 2 + tw)
    cv.art(x, 0, ring)
    cv.text(x + 10, 1, "REUTERS", BIG, "W")
    return "O"


def kottke(cv):
    tw = width("KOTTKE.ORG", SMALL)
    x = centre(8 + 2 + tw)
    boxed(cv, x, 0, 8, 8, "M", "K", BIG)
    cv.text(x + 10, 2, "KOTTKE.ORG", SMALL, "Y")
    return "M"


def nyt(cv):
    s = "NEW YORK TIMES"
    cv.text(centre(width(s, SMALL)), 1, s, SMALL, "W")
    cv.rect(0, 7, W, 1, "W")
    return "W"


def wired(cv):
    # WIRED in alternating blocks: W, R and D cut out of buff, I and E plain
    x = centre(5 * 8 + 4 * 2)
    for i, ch in enumerate("WIRED"):
        if i % 2 == 0:
            boxed(cv, x, 0, 8, 8, "W", ch, BIG)
        else:
            cv.text(x + (8 - len(BIG[ch][0]) + 1) // 2, 2, ch, BIG, "W")
        x += 10
    return "R"


def ft(cv):
    # the salmon bar (buff) with the name cut out, a claret rule under it
    cv.rect(0, 0, W, 6, "W")
    s = "FINANCIAL TIMES"
    cv.text(centre(width(s, SMALL)) + 1, 0, s, SMALL, ".")
    cv.rect(0, 6, W, 2, "M")
    return "M"


def xkcd(cv):
    man = [" W ",
           "W W",
           " W ",
           "WWW",
           " W ",
           " W ",
           "W W",
           "W W"]
    tw = width("XKCD", BIG)
    x = centre(tw + 2 + 4)
    cv.text(x, 2, "XKCD", BIG, "B")
    cv.art(x + tw + 3, 0, man)
    return "B"


def guardian(cv):
    cv.rect(0, 0, W, 6, "B")
    s = "THE GUARDIAN"
    cv.text(centre(width(s, SMALL)) + 1, 0, s, SMALL, ".")
    cv.rect(0, 6, W, 2, "Y")
    return "B"


def verge(cv):
    s = "THE VERGE"
    cv.text(centre(width(s, BIG)), 1, s, BIG, "W")
    cv.rect(0, 7, 32, 1, "C")
    cv.rect(32, 7, 32, 1, "M")
    return "C"


def bloomberg(cv):
    s = "BLOOMBERG"
    cv.text(centre(width(s, BIG)), 1, s, BIG, "W")
    cv.rect(0, 7, W, 1, "B")
    return "B"


def df(cv):
    s = "DARING FIREBALL"
    cv.text(centre(width(s, SMALL)), 1, s, SMALL, "W")
    cv.rect(0, 7, W, 1, "C")
    return "C"


def aljazeera(cv):
    mark = ["OOOOOOOO",
            "OOO  OOO",
            "OO OO OO",
            "OOOO OOO",
            "OOO OOOO",
            "OO OO OO",
            "OOO  OOO",
            "OOOOOOOO"]
    tw = width("ALJAZEERA", SMALL)
    x = centre(8 + 2 + tw)
    cv.art(x, 0, mark)
    cv.text(x + 10, 2, "ALJAZEERA", SMALL, "O")
    return "O"


def ars(cv):
    disc = ["  OOOO  ",
            " OOOOOO ",
            "OOOOOOOO",
            "OOOOOOOO",
            "OOOOOOOO",
            "OOOOOOOO",
            " OOOOOO ",
            "  OOOO  "]
    s = "ARS TECHNICA"
    tw = width(s, SMALL)
    x = centre(8 + 2 + tw)
    cv.art(x, 0, disc)
    cv.text(x + 3, 2, "A", SMALL, ".")
    cv.text(x + 10, 2, s, SMALL, "W")
    return "O"


def wsj(cv):
    tw = width("WSJ", BIG)
    x = (W - tw) // 2
    cv.text(x, 1, "WSJ", BIG, "W")
    cv.rect(2, 3, x - 6, 1, "W")              # the flourishes
    cv.rect(x + tw + 4, 3, W - (x + tw + 4) - 2, 1, "W")
    return "W"


def stratechery(cv):
    disc = ["  OOOO  ",
            " OOOOOO ",
            "OOO OOOO",
            "OOO  OOO",
            "OOOO OOO",
            "OOOO  OO",
            " OOOOOO ",
            "  OOOO  "]
    s = "STRATECHERY"
    tw = width(s, SMALL)
    x = centre(8 + 2 + tw)
    cv.art(x, 0, disc)
    cv.text(x + 10, 2, s, SMALL, "W")
    return "O"


def npr(cv):
    x = centre(28)
    boxed(cv, x, 0, 8, 8, "R", "N", BIG)
    cv.text(x + 11, 2, "P", BIG, "W")
    boxed(cv, x + 20, 0, 8, 8, "B", "R", BIG)
    return "R"


def hn(cv):
    # the Y box (buff here: orange on orange would vanish), then the bar
    boxed(cv, 2, 0, 8, 8, "W", "Y", BIG)
    cv.rect(12, 0, W - 12, 8, "O")
    s = "HACKER NEWS"
    cv.text(12 + (W - 12 - width(s, SMALL)) // 2, 2, s, SMALL, ".")
    return "O"


def lifehacker(cv):
    w1, w2 = width("LIFE", BIG), width("HACKER", BIG)
    x = centre(w1 + 2 + w2)
    end = cv.text(x, 1, "LIFE", BIG, "G")
    cv.text((end + 2) & ~1, 1, "HACKER", BIG, "W")
    return "C"


def mittr(cv):
    cv.rect(0, 0, W, 8, "M")
    s = "MIT TECH REVIEW"
    cv.text(centre(width(s, SMALL)) + 1, 2, s, SMALL, ".")
    return "M"


def csstricks(cv):
    star = ["   O   ",
            "O  O  O",
            " O O O ",
            "  OOO  ",
            " O O O ",
            "O  O  O",
            "   O   "]
    s = "CSS-TRICKS"
    tw = width(s, SMALL)
    x = centre(8 + 2 + tw)
    cv.art(x, 0, star)
    cv.text(x + 10, 2, s, SMALL, "W")
    return "O"


DESIGNS = {f.__name__: f for f in (bbc, techcrunch, reuters, kottke, nyt, wired, ft, xkcd,
                                   guardian, verge, bloomberg, df, aljazeera, ars, wsj,
                                   stratechery, npr, hn, lifehacker, mittr, csstricks)}


# The preview's sample post, as src/coco/scr.c lays it out at 32 columns.
SAMPLE = [("NEW MASTHEAD TODAY, COLOURS FROM", False), ("THE BRAND'S OWN SITE", False),
          ("JANE EXAMPLE", True), ("THE TICKER TYPES IT AT 300", False), ("BAUD...", False)]


def preview(results):
    """Every masthead over the sample post, in the VDG's characters and
    colours (tools/vdg.py), as the CoCo shows it."""
    from PIL import Image, ImageDraw
    import vdg
    tiles = []
    for fid, sg4, accent in results:
        data = bytearray(sg4)
        for text, inverse in SAMPLE:
            row = [vdg.code(" ", inverse)] * 32
            for i, ch in enumerate(text):
                row[i] = vdg.code(ch, inverse)
            data += bytes(row)
        a = 0x80 | COLOURS.index(accent) << 4
        data += bytes([a | 0x0F] + [a | 0x0C] * 31)     # the divider and the cursor
        tiles.append((fid, vdg.draw(bytes(data))))
    cols = 3
    tw, th = tiles[0][1].size
    sheet = Image.new("RGB", (cols * (tw + 12) + 12, ((len(tiles) + cols - 1) // cols) * (th + 28) + 12),
                      (40, 40, 40))
    d = ImageDraw.Draw(sheet)
    for i, (fid, im) in enumerate(tiles):
        x, y = 12 + (i % cols) * (tw + 12), 12 + (i // cols) * (th + 28)
        d.text((x, y), fid, fill=(220, 220, 220))
        sheet.paste(im, (x, y + 14))
    os.makedirs(CACHE, exist_ok=True)
    sheet.save(os.path.join(CACHE, "coco-mastheads.png"))


def main():
    results, rows, accents = [], [], []
    for fd in FEEDS:
        cv = Canvas()
        accent = DESIGNS[fd["id"]](cv)
        cv.check(fd["id"])
        # the text rows are green: a green divider or cursor vanishes there
        assert accent != "G", "%s: a green accent can't be seen on the text" % fd["id"]
        rows.append((fd["id"], cv.sg4()))
        accents.append(COLOURS.index(accent))
        results.append((fd["id"], rows[-1][1], accent))
    os.makedirs(os.path.dirname(OUT_C), exist_ok=True)
    with open(OUT_C, "w") as f:
        f.write("/* GENERATED by tools/cocomast.py; do not edit. The CoCo's mastheads:\n"
                "   4 rows of 32 SG4 blocks each (src/coco/scr.c). */\n\n"
                "#include <stdint.h>\n\n#include \"../../gen/feeds.h\"\n\n"
                "const uint8_t coco_mast[FEED_COUNT][128] = {\n")
        for fid, b in rows:
            f.write("    /* %s */ {\n" % fid)
            for i in range(0, 128, 16):
                f.write("        " + ", ".join("0x%02X" % v for v in b[i:i + 16]) + ",\n")
            f.write("    },\n")
        f.write("};\n\n/* the posts' divider and cursor: SG4 colour 0-7 (G Y B R W C M O) */\n"
                "const uint8_t coco_accent[FEED_COUNT] = { %s };\n"
                % ", ".join(str(a) for a in accents))
    if "--no-preview" not in sys.argv:
        try:
            preview(results)
        except (ImportError, FileNotFoundError) as e:
            print("cocomast.py: no preview: %s" % e)
    print("%d mastheads" % len(rows))


if __name__ == "__main__":
    main()
