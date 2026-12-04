#!/usr/bin/env python3
"""shot.py -- draw CoCo screens from their bytes: emu/coco/run.sh's
shotNN.scr (512 bytes from $0400) to shotNN.png, with the MC6847's own
characters and a black border (tools/vdg.py; MAME's charset ROMs are blank
here, so its own picture has no text).

  emu/coco/shot.py FILE.scr...                each to FILE.png
  emu/coco/shot.py --strip OUT.png FILE.scr...  side by side, as docs/ticker-coco.png
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
import vdg  # noqa: E402
from PIL import Image  # noqa: E402

BORDER = (16, 12)


def shot(fn):
    return vdg.draw(open(fn, "rb").read()[:512], BORDER)


args = sys.argv[1:]
if args[:1] == ["--strip"]:
    ims = [shot(fn) for fn in args[2:]]
    strip = Image.new("RGB", (sum(im.size[0] for im in ims), ims[0].size[1]))
    x = 0
    for im in ims:
        strip.paste(im, (x, 0))
        x += im.size[0]
    strip.save(args[1])
    print(args[1])
else:
    for fn in args:
        shot(fn).save(fn[:-4] + ".png")
        print(fn[:-4] + ".png")
