#!/usr/bin/env python3
"""mkunlzvec.py -- vectors for tests/test_unlz.c: every packed stream in the
PC's mastheads (src/msdos/*/gen/mast.c), unpacked by mkmast's Python unlz,
plus a few made here (tmsmast.lz), each also with 37 added to the bytes
copied as they are (the VGA's DAC bank).

  mkunlzvec.py OUT

The CGA's and the PCjr's are also unpacked onto a banked screen
(unlz_lines: 2 banks of 80-byte lines, 4 of 160), laid out here.

OUT: records of kind (u8: 0 unlz, 1 unlz_lines), add or log2 banks (u8),
line width (u16), packed length (u32), unpacked length (u32: for
unlz_lines, the whole screen, every byte not written 0xEE), the packed
bytes, the unpacked bytes. Little-endian.
"""
import os
import random
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, "tools"))
import mkmast  # noqa: E402
import tmsmast  # noqa: E402


def unlz_add(packed, add):
    out, i = [], 0
    while packed[i]:
        c = packed[i]
        if c < 128:
            out += [(b + add) & 0xFF for b in packed[i + 1:i + 1 + c]]
            i += 1 + c
        else:
            off = packed[i + 1] | packed[i + 2] << 8
            for _ in range(c - 125):
                out.append(out[-off])
            i += 3
    return out, i + 1


LINES = {"cga": (1, 80), "jr": (2, 160)}


def banked(raw, log2, width):
    screen = bytearray([0xEE]) * ((1 << log2) * 0x2000)
    for y in range(len(raw) // width):
        at = ((y & ((1 << log2) - 1)) << 13) + (y >> log2) * width
        screen[at:at + width] = bytes(raw[y * width:(y + 1) * width])
    return list(screen)


def streams():
    for build, skip in (("cga", 0), ("jr", 0), ("vga", 96)):
        text = open(os.path.join(ROOT, "src", "msdos", build, "gen", "mast.c")).read()
        for body in re.findall(r"__far m_\w+\[\] = \{(.*?)\};", text, re.S):
            data = [int(h, 16) for h in re.findall(r"0x([0-9A-F]{2})", body)][skip:]
            while data:
                _, n = unlz_add(data, 0)
                yield data[:n], LINES.get(build)
                data = data[n:]
    rnd = random.Random(7)
    for size in (1, 4, 127, 128, 300, 5000):
        made = [rnd.randrange(4) for _ in range(size)]
        yield tmsmast.lz(made), None
        yield tmsmast.lz([rnd.randrange(256) for _ in range(size)]), None
        yield tmsmast.lz([9] * size), None


def main():
    with open(sys.argv[1], "wb") as fh:
        n = 0
        for packed, lines in streams():
            for add in (0, 37):
                raw, used = unlz_add(packed, add)
                assert used == len(packed)
                if add == 0:
                    assert raw == mkmast.unlz(packed)
                fh.write(struct.pack("<BBHII", 0, add, 0, len(packed), len(raw)))
                fh.write(bytes(packed) + bytes(raw))
                n += 1
            if lines:
                log2, width = lines
                screen = banked(mkmast.unlz(packed), log2, width)
                fh.write(struct.pack("<BBHII", 1, log2, width, len(packed), len(screen)))
                fh.write(bytes(packed) + bytes(screen))
                n += 1
    print("%d vectors" % n)


if __name__ == "__main__":
    main()
