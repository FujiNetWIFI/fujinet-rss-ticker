#!/usr/bin/env python3
"""screen.py OUT MAP -- the Adam rig's RAM dumps (OUT/dump/f<frame>.ram,
emu/adam/adamrig.c) as OUT/ticker.log, in emu/ticker.lua's format, so
emu/check_posts.py reads it: each text row with a kind letter per character
(T title, W the author or time, B body, C a pause row; . a space) and its
feed. The text comes from src/adam/scr.c's shadow (tk_text, tk_rowc,
tk_rowf), located through the link map. It is upper-cased, as the other
ports type it.
"""

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(HERE)), "tools"))
from feeds import FEEDS  # noqa: E402

COLS, ROWS = 32, 19
KIND = {0: "T", 1: "W", 2: "B", 3: "C"}
G_CURSOR = 96


def symbols(path):
    sym = {}
    for line in open(path):
        m = re.match(r"^(_\w+)\s*=\s*\$([0-9A-Fa-f]+)", line)
        if m:
            sym[m.group(1)] = int(m.group(2), 16)
    return sym


def main():
    out, mp = sys.argv[1], sys.argv[2]
    sym = symbols(mp)
    ids = [f["id"] for f in FEEDS]
    dumps = sorted((int(m.group(1)), n) for n in os.listdir(os.path.join(out, "dump"))
                   for m in [re.match(r"f(\d+)\.ram$", n)] if m)
    lines = []
    ram = b""
    for frame, name in dumps:
        ram = open(os.path.join(out, "dump", name), "rb").read()

        def u8(a):
            return ram[a]

        def u16(a):
            return ram[a] | ram[a + 1] << 8
        feed = u8(sym["_cur_feed"])
        lines.append("---- f%06d at %.2f s (rows %d, masthead %s)" %
                     (frame, frame / 59.922, u16(sym["_tk_rows"]),
                      ids[feed] if feed < len(ids) else "none"))
        for r in range(ROWS):
            kind = u8(sym["_tk_rowc"] + r)
            f = u8(sym["_tk_rowf"] + r)
            txt, col = [], []
            for x in range(COLS):
                g = u8(sym["_tk_text"] + r * COLS + x)
                ch = "#" if g == G_CURSOR else chr(g + 32) if g < 95 else "?"
                txt.append(ch.upper())
                col.append("." if ch == " " else KIND.get(kind, "?"))
            lines.append("%2d |%s| %s %s" % (r, "".join(txt), "".join(col),
                                            ids[f] if f < len(ids) else "none"))
    if ram:
        lines.append("rows scrolled %d, frames %d, ticks %d, slots reclaimed %d" %
                     (u16(sym["_tk_rows"]), u16(sym["_frame_count"]), u16(sym["_tk_ticks"]),
                      u16(sym["_tk_reclaimed"])))
        lines.append("chime frames: %d" % (u16(sym["_tk_chimes"]) * 15))
    with open(os.path.join(out, "ticker.log"), "w") as fh:
        fh.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
