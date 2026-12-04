#!/usr/bin/env python3
"""adam_end.py MAP -- does the Adam program fit? (from fujinet-fujiblast)

The image's bootstrap (z88dk's adam_bootstrap.asm) sits at C800h and reads
the program's blocks to 0000h, so the program must end under C800h. Its
variables are cleared once it runs and may go past C800h, but must leave
the stack below D390h (the crt's SP) STACK_MIN bytes.
"""
import re
import sys

BOOTSTRAP = 0xC800
STACK_TOP = 0xD390
STACK_MIN = 768


def symbol(text, name):
    m = re.search(r"^%s\s*=\s*\$([0-9A-Fa-f]+)" % re.escape(name), text, re.M)
    if not m:
        sys.exit("adam_end.py: no %s in the map" % name)
    return int(m.group(1), 16)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    text = open(sys.argv[1]).read()
    end = symbol(text, "__DATA_END_tail")
    bss = symbol(text, "__BSS_END_tail")
    print("%s: the program ends at %04Xh (%d bytes under C800h), its variables at %04Xh "
          "(%d bytes of stack)" % (sys.argv[1], end, BOOTSTRAP - end, bss, STACK_TOP - bss))
    if end > BOOTSTRAP:
        sys.exit("adam_end.py: the program runs over the bootstrap at C800h")
    if bss > STACK_TOP - STACK_MIN:
        sys.exit("adam_end.py: the variables leave the stack under %d bytes" % STACK_MIN)


if __name__ == "__main__":
    main()
