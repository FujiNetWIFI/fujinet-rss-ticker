#!/usr/bin/env python3
"""screen.py -- what the 800 ticker showed, from asim's RAM dumps.

  emu/atari/screen.py OUT MAP [EVERY]

Reads OUT/sNNNN.mem (64K each, NNNN the second it was taken) and writes
OUT/ticker.log in emu/ticker.lua's format, so emu/check_posts.py reads it
too: the 19 visible rows, read through the display list's LMS pointers as
ANTIC does, with a colour letter per character and the feed whose colours
each row has, and the masthead's feed. Then, from OUT/pokey.log, the ticks
(AUDC1) and chime frames (AUDC2); from OUT/gtia.log, any VSCROL write once
ANTIC reads the masthead (scanline 32) or display list pointer write on the
screen (8-247), the OS's own aside; and a
hang: no row scrolled in for HANG seconds (default 120).

Prints a summary and "VERDICT PASS|FAIL".
"""

import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(HERE)), "tools"))
from feeds import FEEDS  # noqa: E402

DLRAM, REGION, ROWS, COLS, RING_ROWS = 0xBE10, 46, 19, 20, 20
CLR = "TWBC"


def symbols(path):
    text = open(path).read()
    text = text.split("Exports list by name:")[1].split("Exports list by value:")[0]
    return {n: int(a, 16) for n, a in re.findall(r"(\S+)\s+([0-9A-F]{6})\s+\S+", text)}


def main():
    out, mp = sys.argv[1], sys.argv[2]
    hang = float(os.environ.get("HANG", "120"))
    sym = symbols(mp)
    ids = [f["id"] for f in FEEDS]
    log = open(os.path.join(out, "ticker.log"), "w")
    fails = []
    last_top, last_move, rows_in = None, 0, 0
    for path in sorted(glob.glob(os.path.join(out, "s[0-9]*.mem"))):
        t = int(os.path.basename(path)[1:5])
        m = open(path, "rb").read()
        top = m[sym["_scr_top"]]
        if last_top is None or top != last_top:
            if last_top is not None:
                rows_in += (top - last_top) % RING_ROWS
            last_top, last_move = top, t
        elif t - last_move > hang:
            fails.append("no row scrolled in for %d s at %d s: hung?" % (t - last_move, t))
            last_move = t
        feed = m[sym["_pend_f"]]
        log.write("---- every at %d.00 s (scr_top %d, cur_col %d, masthead %s%s)\n" % (
            t, top, m[sym["_cur_col"]], ids[feed] if feed < len(ids) else "?",
            ", swap pending" if m[sym["_mast_req"]] else ""))
        for k in range(ROWS):
            o = DLRAM + REGION + k * 3
            a = m[o + 1] | m[o + 2] << 8
            txt, col = [], []
            for x in range(COLS):
                b = m[a + x]
                g = b & 0x3F
                if b == 0xFC:
                    txt.append("#")
                    col.append("C")
                elif g == 0:
                    txt.append(" ")
                    col.append(".")
                else:
                    txt.append(chr(g + 32))
                    col.append(CLR[b >> 6])
            pal = m[sym["_ring_pal"] + (top + k) % RING_ROWS]
            log.write("%2d |%s| %s %s\n" % (k, "".join(txt), "".join(col),
                                            ids[pal] if pal < len(ids) else "?"))

    ticks = chime = 0
    pk = os.path.join(out, "pokey.log")
    if os.path.exists(pk):
        for line in open(pk):
            # audible writes only, and not the OS's: its SIO writes $A0 (a
            # silent pure tone) to every AUDC
            f = line.strip().split(",")
            if len(f) == 5 and int(f[4], 16) & 0x0F and int(f[2], 16) < 0xC000:
                if f[3] == "1":
                    ticks += 1
                elif f[3] == "3":
                    chime += 1
    gt = os.path.join(out, "gtia.log")
    if os.path.exists(gt):
        bad = 0
        for line in open(gt):
            f = line.strip().split(",")
            # the OS's own writes (its cold start clears the chips) aside;
            # VSCROL counts from line 32, where ANTIC reads the masthead
            # under the 24 blank lines (the scroll region is lower still);
            # a display list pointer write anywhere on screen restarts it
            if len(f) != 5 or int(f[2], 16) >= 0xC000:
                continue
            line = int(f[1])
            if (f[3] == "A5" and 32 <= line <= 247) or \
               (f[3] in ("A2", "A3") and 8 <= line <= 247):
                bad += 1
                if bad <= 10:
                    fails.append("%s = %s at frame %s scanline %s: on screen" %
                                 ({"A5": "VSCROL", "A2": "DLISTL", "A3": "DLISTH"}[f[3]],
                                  f[4], f[0], f[1]))
        if bad > 10:
            fails.append("... %d such writes in all" % bad)
    for f in fails:
        log.write("FAIL %s\n" % f)
    summary = "rows scrolled in: %d, ticks: %d, chime frames: %d" % (rows_in, ticks, chime)
    verdict = "VERDICT %s: %d failure(s)" % ("PASS" if not fails else "FAIL", len(fails))
    log.write(summary + "\n" + verdict + "\n")
    log.close()
    for f in fails[:10]:
        print("FAIL", f)
    print(summary)
    print(verdict)


if __name__ == "__main__":
    main()
