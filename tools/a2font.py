#!/usr/bin/env python3
"""a2font.py -- the Apple II's font: 5 x 7 letters on a grid of "fat
pixels", each two HGR dots wide, so the one font reads in white and in the
artifact colours.

  python3 -I tools/a2font.py

A text cell is 14 dots (2 bytes, 20 across) by 8 lines: 7 fat pixels, the
letter in the middle 5 (fat pixels 1-5), a gap of 2 between letters. Cells
start on even dots, so every fat pixel holds an even dot and an odd one:
  white   both dots lit: strokes 2 dots wide, gaps 2 dots, which a colour
          monitor shows white and black (a lone dot would show a colour)
  colour  only the hue's dots: even dots for violet (blue with bit 7 set),
          odd for green (orange): the white bytes ANDed with $55/$2A for
          the cell's left/right byte, or $2A/$55. Each fat pixel is then one
          colour pixel: a 5 x 7 letter at the colour resolution.

Capitals, digits and punctuation sit on rows 0-6 (row 7 blank). Lower case
has its x-height on rows 2-6 and ascenders from row 0; g j p q y have
4-row bodies (rows 2-5) and descenders on rows 6-7. DEL is the cursor, a
block over the letter's box.

Output:
  src/apple2/gen/font.c   a2_font[96 * 8]: ' '-DEL, 8 rows each, 5 bits a
                          row (bit 4 the leftmost column);
                          a2_fpl[32], a2_fpr[32]: a row's 5 bits as the
                          cell's left and right screen bytes, in white
  docs/apple2-font.png    every glyph in white and in the four hues, as an
                          NTSC set shows them (tools/hgr.py's model)
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import hgr  # noqa: E402

OUT_C = os.path.join(ROOT, "src", "apple2", "gen", "font.c")
OUT_PNG = os.path.join(ROOT, "docs", "apple2-font.png")

# 8 rows of 5 bits (bit 4 left) for each character from ' '
GLYPHS = {
    " ": "00 00 00 00 00 00 00 00",
    "!": "04 04 04 04 04 00 04 00",
    '"': "0A 0A 0A 00 00 00 00 00",
    "#": "0A 0A 1F 0A 1F 0A 0A 00",
    "$": "04 0F 14 0E 05 1E 04 00",
    "%": "18 19 02 04 08 13 03 00",
    "&": "0C 12 14 08 15 12 0D 00",
    "'": "0C 04 08 00 00 00 00 00",
    "(": "02 04 08 08 08 04 02 00",
    ")": "08 04 02 02 02 04 08 00",
    "*": "00 04 15 0E 15 04 00 00",
    "+": "00 04 04 1F 04 04 00 00",
    ",": "00 00 00 00 0C 04 08 00",
    "-": "00 00 00 1F 00 00 00 00",
    ".": "00 00 00 00 00 0C 0C 00",
    "/": "00 01 02 04 08 10 00 00",
    "0": "0E 11 13 15 19 11 0E 00",
    "1": "04 0C 04 04 04 04 0E 00",
    "2": "0E 11 01 02 04 08 1F 00",
    "3": "1F 02 04 02 01 11 0E 00",
    "4": "02 06 0A 12 1F 02 02 00",
    "5": "1F 10 1E 01 01 11 0E 00",
    "6": "06 08 10 1E 11 11 0E 00",
    "7": "1F 01 02 04 08 08 08 00",
    "8": "0E 11 11 0E 11 11 0E 00",
    "9": "0E 11 11 0F 01 02 0C 00",
    ":": "00 0C 0C 00 0C 0C 00 00",
    ";": "00 0C 0C 00 0C 04 08 00",
    "<": "02 04 08 10 08 04 02 00",
    "=": "00 00 1F 00 1F 00 00 00",
    ">": "08 04 02 01 02 04 08 00",
    "?": "0E 11 01 02 04 00 04 00",
    "@": "0E 11 01 0D 15 15 0E 00",
    "A": "0E 11 11 11 1F 11 11 00",
    "B": "1E 11 11 1E 11 11 1E 00",
    "C": "0E 11 10 10 10 11 0E 00",
    "D": "1C 12 11 11 11 12 1C 00",
    "E": "1F 10 10 1E 10 10 1F 00",
    "F": "1F 10 10 1E 10 10 10 00",
    "G": "0E 11 10 17 11 11 0F 00",
    "H": "11 11 11 1F 11 11 11 00",
    "I": "0E 04 04 04 04 04 0E 00",
    "J": "07 02 02 02 02 12 0C 00",
    "K": "11 12 14 18 14 12 11 00",
    "L": "10 10 10 10 10 10 1F 00",
    "M": "11 1B 15 15 11 11 11 00",
    "N": "11 11 19 15 13 11 11 00",
    "O": "0E 11 11 11 11 11 0E 00",
    "P": "1E 11 11 1E 10 10 10 00",
    "Q": "0E 11 11 11 15 12 0D 00",
    "R": "1E 11 11 1E 14 12 11 00",
    "S": "0F 10 10 0E 01 01 1E 00",
    "T": "1F 04 04 04 04 04 04 00",
    "U": "11 11 11 11 11 11 0E 00",
    "V": "11 11 11 11 11 0A 04 00",
    "W": "11 11 11 15 15 15 0A 00",
    "X": "11 11 0A 04 0A 11 11 00",
    "Y": "11 11 11 0A 04 04 04 00",
    "Z": "1F 01 02 04 08 10 1F 00",
    "[": "0E 08 08 08 08 08 0E 00",
    "\\": "00 10 08 04 02 01 00 00",
    "]": "0E 02 02 02 02 02 0E 00",
    "^": "04 0A 11 00 00 00 00 00",
    "_": "00 00 00 00 00 00 00 1F",
    "`": "08 04 02 00 00 00 00 00",
    "a": "00 00 0E 01 0F 11 0F 00",
    "b": "10 10 16 19 11 11 1E 00",
    "c": "00 00 0E 10 10 11 0E 00",
    "d": "01 01 0D 13 11 11 0F 00",
    "e": "00 00 0E 11 1F 10 0E 00",
    "f": "06 09 08 1C 08 08 08 00",
    "g": "00 00 0F 11 11 0F 01 0E",
    "h": "10 10 16 19 11 11 11 00",
    "i": "04 00 0C 04 04 04 0E 00",
    "j": "02 00 06 02 02 02 12 0C",
    "k": "10 10 12 14 18 14 12 00",
    "l": "0C 04 04 04 04 04 0E 00",
    "m": "00 00 1A 15 15 11 11 00",
    "n": "00 00 16 19 11 11 11 00",
    "o": "00 00 0E 11 11 11 0E 00",
    "p": "00 00 1E 11 11 1E 10 10",
    "q": "00 00 0F 11 11 0F 01 01",
    "r": "00 00 16 19 10 10 10 00",
    "s": "00 00 0F 10 0E 01 1E 00",
    "t": "08 08 1C 08 08 09 06 00",
    "u": "00 00 11 11 11 13 0D 00",
    "v": "00 00 11 11 11 0A 04 00",
    "w": "00 00 11 11 15 15 0A 00",
    "x": "00 00 11 0A 04 0A 11 00",
    "y": "00 00 11 11 11 0F 01 0E",
    "z": "00 00 1F 02 04 08 1F 00",
    "{": "02 04 04 08 04 04 02 00",
    "|": "04 04 04 04 04 04 04 00",
    "}": "08 04 04 02 04 04 08 00",
    "~": "00 00 08 15 02 00 00 00",
    "\x7f": "1F 1F 1F 1F 1F 1F 1F 00",   # the cursor
}

# the cell's two bytes' phase masks for a hue; bit 7 for its palette
MASK = {hgr.WHITE: (0x7F, 0x7F, 0x00), hgr.VIOLET: (0x55, 0x2A, 0x00),
        hgr.GREEN: (0x2A, 0x55, 0x00), hgr.BLUE: (0x55, 0x2A, 0x80),
        hgr.ORANGE: (0x2A, 0x55, 0x80)}


def font():
    """96 x 8 rows of 5 bits, ' '-DEL."""
    assert len(GLYPHS) == 96
    out = []
    for c in range(32, 128):
        rows = [int(h, 16) for h in GLYPHS[chr(c)].split()]
        assert len(rows) == 8 and all(r < 32 for r in rows), repr(chr(c))
        out += rows
    return out


def fat(bits5):
    """A row's 5 bits (bit 4 left) as the cell's 14 dots: fat pixels 1-5."""
    dots = [0] * 14
    for k in range(5):
        if bits5 & (0x10 >> k):
            fp = 1 + k
            dots[2 * fp] = dots[2 * fp + 1] = 1
    return dots


def cell_bytes(bits5):
    """(left, right) white screen bytes for a row (bit 0 the leftmost dot)."""
    dots = fat(bits5)
    left = sum(d << i for i, d in enumerate(dots[:7]))
    right = sum(d << i for i, d in enumerate(dots[7:]))
    return left, right


def put(screen, y, col, ch, hue, rows=None):
    """Character ch at text column col (0-19), line y, in hue, as the
    ticker's blitter draws it."""
    rows = rows or font()
    ml, mr, hi = MASK[hue]
    g = (ord(ch) - 32) * 8
    for r in range(8):
        left, right = cell_bytes(rows[g + r])
        screen.b[y + r][2 * col] = (left & ml) | (hi if left & ml else 0)
        screen.b[y + r][2 * col + 1] = (right & mr) | (hi if right & mr else 0)


def write_c(rows):
    lefts = [cell_bytes(v)[0] for v in range(32)]
    rights = [cell_bytes(v)[1] for v in range(32)]
    out = ["/* GENERATED by tools/a2font.py; do not edit. */", "",
           "#include <stdint.h>", "",
           "/* ' '-DEL (DEL: the cursor), 8 rows each, 5 bits a row, bit 4 the",
           "   leftmost column */",
           "const uint8_t a2_font[96 * 8] = {"]
    for c in range(96):
        g = rows[c * 8:c * 8 + 8]
        out.append("    " + ", ".join("0x%02X" % b for b in g) + ",   /* %s */" %
                   ("DEL" if c == 95 else repr(chr(c + 32))))
    out.append("};")
    out += ["", "/* a row's 5 bits as the cell's left and right bytes, in white */",
            "const uint8_t a2_fpl[32] = {"]
    out += ["    " + ", ".join("0x%02X" % b for b in lefts[i:i + 8]) + "," for i in range(0, 32, 8)]
    out += ["};", "const uint8_t a2_fpr[32] = {"]
    out += ["    " + ", ".join("0x%02X" % b for b in rights[i:i + 8]) + "," for i in range(0, 32, 8)]
    out.append("};")
    os.makedirs(os.path.dirname(OUT_C), exist_ok=True)
    with open(OUT_C, "w") as fh:
        fh.write("\n".join(out) + "\n")


def sheet(rows):
    """Every glyph in white and each hue: 5 bands of 5 text rows."""
    s = hgr.Screen(lines=5 * 41)
    chars = [chr(c) for c in range(32, 128)]
    y = 0
    for hue in (hgr.WHITE, hgr.VIOLET, hgr.GREEN, hgr.BLUE, hgr.ORANGE):
        for i, ch in enumerate(chars):
            if i and i % 20 == 0:
                y += 8
            put(s, y, i % 20, ch, hue, rows)
        y += 8 + 1
    s.render(OUT_PNG)


def main():
    rows = font()
    write_c(rows)
    sheet(rows)
    print("wrote %s and %s" % (os.path.relpath(OUT_C, ROOT), os.path.relpath(OUT_PNG, ROOT)))


if __name__ == "__main__":
    main()
