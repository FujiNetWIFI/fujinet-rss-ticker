#!/usr/bin/env python3
"""screen.py OUT MAP -- the Apple II rigs' RAM dumps (OUT/dump/f<frame>.ram,
main RAM from $0000: emu/apple2/sim.py, emu/apple2/run.sh) as OUT/ticker.log,
in emu/ticker.lua's format, so emu/check_posts.py reads it: each text row
with a kind letter per character (T title, W the author or time, B body, C a
pause row; . a space) and its feed. The text comes from src/apple2/scr.c's
shadow (tk_text, tk_rowc, tk_rowf), located through the link map, upper-
cased as the other ports type it.

Pictures: OUT/shots/f<frame>.png for every SHOT-th dump (default 10) and the
last, drawn from HGR page 1 with tools/hgr.py's NTSC model.
"""

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(HERE)), "tools"))
import hgr  # noqa: E402
from feeds import FEEDS  # noqa: E402

COLS, ROWS = 20, 19
KIND = {0: "T", 1: "W", 2: "B", 3: "C"}


def symbols(mapfile):
    syms = {}
    text = open(mapfile).read()
    part = text.split("Exports list by name:")[1].split("Exports list by value:")[0]
    for name, addr in re.findall(r"(\S+)\s+([0-9A-F]{6})\s+\S+", part):
        syms[name] = int(addr, 16)
    return syms


def line_addr(y):
    return 0x2000 + (y & 7) * 0x400 + ((y >> 3) & 7) * 0x80 + (y >> 6) * 0x28


def picture(ram, path):
    s = hgr.Screen()
    for y in range(192):
        a = line_addr(y)
        s.b[y] = list(ram[a:a + 40])
    s.render(path)


def main():
    out, mp = sys.argv[1], sys.argv[2]
    sym = symbols(mp)
    ids = [f["id"] for f in FEEDS]
    every_shot = int(os.environ.get("SHOT", 10))
    dumps = sorted((int(m.group(1)), n) for n in os.listdir(os.path.join(out, "dump"))
                   for m in [re.match(r"f(\d+)\.ram$", n)] if m)
    os.makedirs(os.path.join(out, "shots"), exist_ok=True)
    lines = []
    ram = b""
    for k, (frame, name) in enumerate(dumps):
        ram = open(os.path.join(out, "dump", name), "rb").read()

        def u8(a):
            return ram[a]

        def u16(a):
            return ram[a] | ram[a + 1] << 8
        feed = u8(sym["_tk_feed"])
        lines.append("---- f%06d at %.2f s (rows %d, masthead %s)" %
                     (frame, frame / 59.92, u16(sym["_tk_rows"]),
                      ids[feed] if feed < len(ids) else "none"))
        for r in range(ROWS):
            kind = u8(sym["_tk_rowc"] + r)
            f = u8(sym["_tk_rowf"] + r)
            txt, col = [], []
            for x in range(COLS):
                ch = chr(u8(sym["_tk_text"] + r * COLS + x))
                if not " " <= ch <= "~":
                    ch = "?"
                txt.append(ch.upper())
                col.append("." if ch == " " else KIND.get(kind, "?"))
            lines.append("%2d |%s| %s %s" % (r, "".join(txt), "".join(col),
                                            ids[f] if f < len(ids) else "none"))
        if k % every_shot == 0 or k == len(dumps) - 1:
            picture(ram, os.path.join(out, "shots", "f%06d.png" % frame))
    if ram:
        lines.append("rows scrolled %d, frames %d, ticks %d" %
                     (u16(sym["_tk_rows"]), u16(sym["_frame_count"]), u16(sym["_tk_ticks"])))
        lines.append("chime frames: %d" % (u16(sym["_tk_chimes"]) * 15))
    with open(os.path.join(out, "ticker.log"), "w") as fh:
        fh.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
