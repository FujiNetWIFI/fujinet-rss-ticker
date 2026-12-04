#!/usr/bin/env python3
"""adamfont.py -- the Adam's font: the Namco arcade font the other Adam
FujiNet games use, with lower case drawn to match.

  python3 -I tools/adamfont.py

NAMCO is fujinet-5cardstud's src/adam/font.bin (also M.U.L.E.'s and
FujiBlast's) without a-z, which there are copies of A-Z. LOWER is drawn in
the same style, after the NES promo's lower case (fujinet-ads/nes/video/
font.py) fitted to 8 x 8: capitals sit on rows 0-6, 7 pixels wide (row 7
and column 7 blank); lower case has its x-height on rows 2-6 and ascenders
from row 0; g j p q y keep their tops on row 2, with 4-row bodies and
descenders on rows 6-7.

Output:
  src/adam/gen/font.c     adam_font[96 * 8]: ' '-DEL, 8 bytes each, MSB left

font() gives the same 768 bytes to tools/tmsmast.py (the masthead preview)
and emu/adam/vramcheck.py.
"""

import os

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT_C = os.path.join(ROOT, "src", "adam", "gen", "font.c")

NAMCO = {
    0x20: "00 00 00 00 00 00 00 00",  # ' '
    0x21: "18 18 18 18 00 18 18 00",  # '!'
    0x22: "6C 6C 24 48 00 00 00 00",  # '"'
    0x23: "00 28 7C 28 7C 28 00 00",  # '#'
    0x24: "10 3C 50 38 14 78 10 00",  # '$'
    0x25: "42 A4 48 10 24 4A 84 00",  # '%'
    0x26: "70 C8 E8 70 9E 8C 76 00",  # '&'
    0x27: "30 30 10 20 00 00 00 00",  # "'"
    0x28: "0C 18 30 30 30 18 0C 00",  # '('
    0x29: "30 18 0C 0C 0C 18 30 00",  # ')'
    0x2A: "00 10 54 38 54 10 00 00",  # '*'
    0x2B: "00 10 10 7C 10 10 00 00",  # '+'
    0x2C: "00 00 00 30 30 10 20 00",  # ','
    0x2D: "00 00 00 7C 00 00 00 00",  # '-'
    0x2E: "00 00 00 00 00 30 30 00",  # '.'
    0x2F: "02 04 08 10 20 40 80 00",  # '/'
    0x30: "38 4C C6 C6 C6 64 38 00",  # '0'
    0x31: "18 38 18 18 18 18 7E 00",  # '1'
    0x32: "7C C6 0E 3C 78 E0 FE 00",  # '2'
    0x33: "7E 0C 18 3C 06 C6 7C 00",  # '3'
    0x34: "1C 3C 6C CC FE 0C 0C 00",  # '4'
    0x35: "FC C0 FC 06 06 C6 7C 00",  # '5'
    0x36: "3C 60 C0 FC C6 C6 7C 00",  # '6'
    0x37: "FE C6 0C 18 30 30 30 00",  # '7'
    0x38: "78 C4 E4 78 9E 86 7C 00",  # '8'
    0x39: "7C C6 C6 7E 06 0C 78 00",  # '9'
    0x3A: "00 30 30 00 00 30 30 00",  # ':'
    0x3B: "30 30 00 30 30 10 20 00",  # ';'
    0x3C: "00 0C 18 30 18 0C 00 00",  # '<'
    0x3D: "00 00 7C 00 7C 00 00 00",  # '='
    0x3E: "00 30 18 0C 18 30 00 00",  # '>'
    0x3F: "7C C6 1C 30 00 30 30 00",  # '?'
    0x40: "7C C6 F6 D6 FC C0 7C 00",  # '@'
    0x41: "38 6C C6 C6 FE C6 C6 00",  # 'A'
    0x42: "FC C6 C6 FC C6 C6 FC 00",  # 'B'
    0x43: "3C 66 C0 C0 C0 66 3C 00",  # 'C'
    0x44: "F8 CC C6 C6 C6 CC F8 00",  # 'D'
    0x45: "FE C0 C0 FC C0 C0 FE 00",  # 'E'
    0x46: "FE C0 C0 FC C0 C0 C0 00",  # 'F'
    0x47: "3E 60 C0 CE C6 66 3E 00",  # 'G'
    0x48: "C6 C6 C6 FE C6 C6 C6 00",  # 'H'
    0x49: "7E 18 18 18 18 18 7E 00",  # 'I'
    0x4A: "06 06 06 06 C6 C6 7C 00",  # 'J'
    0x4B: "C6 CC D8 F0 F8 DC CE 00",  # 'K'
    0x4C: "C0 C0 C0 C0 C0 C0 FE 00",  # 'L'
    0x4D: "C6 EE FE FE D6 C6 C6 00",  # 'M'
    0x4E: "C6 E6 F6 FE DE CE C6 00",  # 'N'
    0x4F: "7C C6 C6 C6 C6 C6 7C 00",  # 'O'
    0x50: "FC C6 C6 C6 FC C0 C0 00",  # 'P'
    0x51: "7C C6 C6 C6 DE CC 7A 00",  # 'Q'
    0x52: "FC C6 C6 CE F8 DC CE 00",  # 'R'
    0x53: "78 CC C0 7C 06 C6 7C 00",  # 'S'
    0x54: "7E 18 18 18 18 18 18 00",  # 'T'
    0x55: "C6 C6 C6 C6 C6 C6 7C 00",  # 'U'
    0x56: "C6 C6 C6 EE 7C 38 10 00",  # 'V'
    0x57: "C6 C6 C6 D6 FE EE C6 00",  # 'W'
    0x58: "C6 EE 7C 38 7C EE C6 00",  # 'X'
    0x59: "66 66 66 3C 18 18 18 00",  # 'Y'
    0x5A: "FE 0E 1C 38 70 E0 FE 00",  # 'Z'
    0x5B: "38 30 30 30 30 30 38 00",  # '['
    0x5C: "80 40 20 10 08 04 02 00",  # '\\'
    0x5D: "38 18 18 18 18 18 38 00",  # ']'
    0x5E: "10 28 00 00 00 00 00 00",  # '^'
    0x5F: "00 00 00 00 00 00 FE 00",  # '_'
    0x60: "10 08 00 00 00 00 00 00",  # '`'
    0x7B: "0C 18 18 30 18 18 0C 00",  # '{'
    0x7C: "10 10 10 10 10 10 10 00",  # '|'
    0x7D: "30 18 18 0C 18 18 30 00",  # '}'
    0x7E: "34 58 00 00 00 00 00 00",  # '~'
    0x7F: "AA 54 AA 54 AA 54 AA 00",  # DEL
}

# 7 columns (the 8th is the gap); rows not given are blank
LOWER = {
    "a": {2: ".####..", 3: ".....##", 4: ".######", 5: "##...##", 6: ".######"},
    "b": {0: "##.....", 1: "##.....", 2: "######.", 3: "##...##", 4: "##...##", 5: "##...##",
          6: "######."},
    "c": {2: ".#####.", 3: "##.....", 4: "##.....", 5: "##.....", 6: ".#####."},
    "d": {0: ".....##", 1: ".....##", 2: ".######", 3: "##...##", 4: "##...##", 5: "##...##",
          6: ".######"},
    "e": {2: ".#####.", 3: "##...##", 4: "#######", 5: "##.....", 6: ".#####."},
    "f": {0: "...###.", 1: "..##...", 2: "######.", 3: "..##...", 4: "..##...", 5: "..##...",
          6: "..##..."},
    "g": {2: ".######", 3: "##...##", 4: "##...##", 5: ".######", 6: ".....##", 7: ".#####."},
    "h": {0: "##.....", 1: "##.....", 2: "######.", 3: "##...##", 4: "##...##", 5: "##...##",
          6: "##...##"},
    "i": {0: "..##...", 2: ".###...", 3: "..##...", 4: "..##...", 5: "..##...", 6: ".####.."},
    "j": {0: "....##.", 2: "...###.", 3: "....##.", 4: "....##.", 5: "....##.", 6: "##..##.",
          7: ".####.."},
    "k": {0: "##.....", 1: "##.....", 2: "##..##.", 3: "##.##..", 4: "####...", 5: "##.##..",
          6: "##..##."},
    "l": {0: ".###...", 1: "..##...", 2: "..##...", 3: "..##...", 4: "..##...", 5: "..##...",
          6: ".####.."},
    "m": {2: "###.##.", 3: "##.#.##", 4: "##.#.##", 5: "##.#.##", 6: "##...##"},
    "n": {2: "######.", 3: "##...##", 4: "##...##", 5: "##...##", 6: "##...##"},
    "o": {2: ".#####.", 3: "##...##", 4: "##...##", 5: "##...##", 6: ".#####."},
    "p": {2: "######.", 3: "##...##", 4: "##...##", 5: "######.", 6: "##.....", 7: "##....."},
    "q": {2: ".######", 3: "##...##", 4: "##...##", 5: ".######", 6: ".....##", 7: ".....##"},
    "r": {2: "##.###.", 3: "###..##", 4: "##.....", 5: "##.....", 6: "##....."},
    "s": {2: ".######", 3: "##.....", 4: ".#####.", 5: ".....##", 6: "######."},
    "t": {0: "..##...", 1: "..##...", 2: "######.", 3: "..##...", 4: "..##...", 5: "..##...",
          6: "...###."},
    "u": {2: "##...##", 3: "##...##", 4: "##...##", 5: "##...##", 6: ".######"},
    "v": {2: "##...##", 3: "##...##", 4: "##...##", 5: ".##.##.", 6: "..###.."},
    "w": {2: "##...##", 3: "##.#.##", 4: "##.#.##", 5: "#######", 6: ".##.##."},
    "x": {2: "##...##", 3: ".##.##.", 4: "..###..", 5: ".##.##.", 6: "##...##"},
    "y": {2: "##...##", 3: "##...##", 4: "##...##", 5: ".######", 6: ".....##", 7: ".#####."},
    "z": {2: "#######", 3: "....##.", 4: "..###..", 5: ".##....", 6: "#######"},
}


def glyph_lower(rows):
    out = []
    for r in range(8):
        s = rows.get(r, ".......")
        assert len(s) == 7 and set(s) <= set(".#"), s
        out.append(sum(0x80 >> i for i, ch in enumerate(s) if ch == "#"))
    return out


def font():
    """768 bytes: ' '-DEL, 8 bytes each, MSB left."""
    data = []
    for c in range(0x20, 0x80):
        if chr(c) in LOWER:
            data += glyph_lower(LOWER[chr(c)])
        else:
            g = [int(h, 16) for h in NAMCO[c].split()]
            assert len(g) == 8, hex(c)
            data += g
    return bytes(data)


def main():
    data = font()
    out = ["/* GENERATED by tools/adamfont.py; do not edit.",
           "   The Namco arcade font, with lower case drawn to match: ' '-DEL,",
           "   8 bytes each, MSB left. */", "",
           "#include <stdint.h>", "",
           "const uint8_t adam_font[96 * 8] = {"]
    for c in range(0x20, 0x80):
        g = data[(c - 0x20) * 8:(c - 0x20) * 8 + 8]
        name = "DEL" if c == 0x7F else repr(chr(c))
        out.append("    " + ", ".join("0x%02X" % b for b in g) + ",   /* %s */" % name)
    out.append("};")
    os.makedirs(os.path.dirname(OUT_C), exist_ok=True)
    with open(OUT_C, "w") as fh:
        fh.write("\n".join(out) + "\n")
    print("%s: %d glyphs" % (os.path.relpath(OUT_C, ROOT), len(data) // 8))


if __name__ == "__main__":
    main()
