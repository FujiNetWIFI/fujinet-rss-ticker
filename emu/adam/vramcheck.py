#!/usr/bin/env python3
"""vramcheck.py OUT MAP [FONT] -- does the Adam's screen show what
src/adam/scr.c thinks it does? For every dump in OUT/dump, each text cell of
the name table shown (R2) must point at a slot of its third whose pattern
is the shadow's glyph (the Adam's font made bold) and whose colours are the
shadow's colour, the cursor's cell aside. Prints the cells that don't, a
line per dump, and exits 1 if any.
"""

import os
import re
import sys

COLS, TOP, ROWS = 32, 5, 19
G_CURSOR = 96
FONT = os.path.expanduser("~/Workspace/z88dk/libsrc/font/font_8x8/"
                          "font_8x8_coleco_adam_system.bin")
CURSOR = bytes([0xFC] * 7 + [0])


def symbols(path):
    sym = {}
    for line in open(path):
        m = re.match(r"^(_\w+)\s*=\s*\$([0-9A-Fa-f]+)", line)
        if m:
            sym[m.group(1)] = int(m.group(2), 16)
    return sym


def main():
    out, mp = sys.argv[1], sys.argv[2]
    font = open(sys.argv[3] if len(sys.argv) > 3 else FONT, "rb").read()
    bold = bytes(b | b >> 1 for b in font)
    sym = symbols(mp)
    bad_dumps = 0
    names = sorted(n for n in os.listdir(os.path.join(out, "dump")) if n.endswith(".ram"))
    for n in names:
        ram = open(os.path.join(out, "dump", n), "rb").read()
        vr = open(os.path.join(out, "dump", n[:-4] + ".vram"), "rb").read()
        regs = vr[16384:16392]
        if regs[0] != 0x02:
            continue                    # not the ticker's screen (yet)
        if ram[sym["_tk_upd"]] & 1:
            continue                    # caught half way through a change
        front = (regs[2] & 0x0F) * 0x400
        cur_slot = ram[sym["_cur_slot"]]
        cur_at = ram[sym["_cur_at"]]
        bad = []
        for r in range(ROWS):
            row = r + TOP
            t = row >> 3
            for x in range(COLS):
                s = vr[front + row * COLS + x]
                g = ram[sym["_tk_text"] + r * COLS + x]
                c = ram[sym["_tk_col"] + r * COLS + x]
                pat = vr[t * 0x800 + s * 8:t * 0x800 + s * 8 + 8]
                col = vr[0x2000 + t * 0x800 + s * 8:0x2000 + t * 0x800 + s * 8 + 8]
                if r == ROWS - 1 and x == cur_at and cur_slot != 0xFF and s == cur_slot:
                    if pat != CURSOR:
                        bad.append((r, x, "cursor"))
                    continue
                want = bold[g * 8:g * 8 + 8] if g < 96 else CURSOR
                if g == 0:
                    ok = not any(pat) and all(b & 15 == c & 15 for b in col)
                else:
                    ok = pat == want and all(b == c for b in col)
                if not ok:
                    bad.append((r, x, "%r/%02X" % (chr(g + 32), c)))
        if bad:
            bad_dumps += 1
            print("%s: %d cells wrong: %s" % (n, len(bad), " ".join(
                "%d,%d=%s" % b for b in bad[:12])))
    print("%d dumps, %d with wrong cells" % (len(names), bad_dumps))
    return 1 if bad_dumps else 0


if __name__ == "__main__":
    sys.exit(main())
