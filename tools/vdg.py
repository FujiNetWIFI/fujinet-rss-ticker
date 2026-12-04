"""vdg.py -- draw CoCo VDG text screens as an MC6847 shows them.

Bytes are as in screen memory at $0400, 32 to a row:
  bit 7 set   an SG4 block: colour in bits 6-4, pixels in bits 3-0
              (top left, top right, bottom left, bottom right)
  bit 6 set   a character, dark on green; clear: inverse, green on dark

The characters are the MC6847's own, from XRoar's transcription of its ROM
(src/mc6847/font-6847.c). XRoar is GPL, so the font is read from an XRoar
source tree, not copied here: set XROAR (default ~/Workspace/xroar-1.11).
The colours are MAME's mc6847 palette, measured from real hardware.

Needs Pillow.
"""

import os
import re

from PIL import Image

XROAR = os.environ.get("XROAR", os.path.expanduser("~/Workspace/xroar-1.11"))

SG4 = [(0x30, 0xD2, 0x00), (0xC1, 0xE5, 0x00), (0x4C, 0x3A, 0xB4), (0x9A, 0x32, 0x36),
       (0xBF, 0xC8, 0xAD), (0x41, 0xAF, 0x71), (0xC8, 0x4E, 0xF0), (0xD4, 0x7F, 0x00)]
BLACK = (0x26, 0x30, 0x16)
GREEN, DARK = (0x30, 0xD2, 0x00), (0x00, 0x7C, 0x00)
COLS, CW, CH = 32, 8, 12

_font = None


def font():
    """The 64 characters, 12 rows of 8 dots each (bit 7 the leftmost)."""
    global _font
    if _font is None:
        path = os.path.join(XROAR, "src", "mc6847", "font-6847.c")
        if not os.path.exists(path):
            raise FileNotFoundError("no %s: set XROAR to an XRoar source tree" % path)
        body = open(path).read().split("{", 1)[1]
        _font = [int(v, 16) for v in re.findall(r"0x[0-9a-fA-F]{2}", body)]
        assert len(_font) == 64 * CH, "font-6847.c: %d bytes" % len(_font)
    return _font


def code(ch, inverse=False):
    """An ASCII character as the ticker stores it (src/coco/scr.c's vdg())."""
    v = ord(ch.upper())
    v = v + 0x40 if v < 0x40 else v
    return v & 0xBF if inverse else v


def draw(data, border=(0, 0), scale=2):
    """An image of the rows in data, with a black border of (x, y) dots."""
    f = font()
    rows = len(data) // COLS
    bx, by = border
    im = Image.new("RGB", (COLS * CW + 2 * bx, rows * CH + 2 * by), BLACK)
    p = im.load()
    for i, b in enumerate(data[:rows * COLS]):
        x0, y0 = bx + (i % COLS) * CW, by + (i // COLS) * CH
        if b & 0x80:
            c = SG4[(b >> 4) & 7]
            for y in range(CH):
                for x in range(CW):
                    p[x0 + x, y0 + y] = c if b & (8 >> ((y >= 6) * 2 + (x >= 4))) else BLACK
            continue
        fg, bg = (DARK, GREEN) if b & 0x40 else (GREEN, DARK)
        glyph = f[(b & 0x3F) * CH:(b & 0x3F) * CH + CH]
        for y in range(CH):
            for x in range(CW):
                p[x0 + x, y0 + y] = fg if glyph[y] & (0x80 >> x) else bg
    return im.resize((im.size[0] * scale, im.size[1] * scale), Image.NEAREST)
