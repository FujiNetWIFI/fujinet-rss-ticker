"""keys.py KEYS SECS -- emu/adam/run.sh's keys, on adamrig's keyboard
(--stdin-keys) at their times: lines "SECONDS TEXT", where \\e is ESCAPE,
\\n RETURN and \\1-\\6 the SmartKeys I-VI. Then quiet for SECS in all.
(From fujinet-fujibarrage's tools/adamrig/run-adam.sh.)"""
import sys
import time

start = time.time()
esc = {"n": b"\r", "b": b"\b", "e": b"\x1b", "\\": b"\\"}
for line in open(sys.argv[1]):
    if not line.strip() or line.startswith("#"):
        continue
    at, _, text = line.rstrip("\n").partition(" ")
    time.sleep(max(0, float(at) - (time.time() - start)))
    out, i = [], 0
    while i < len(text):
        c = text[i]
        if c == "\\" and i + 1 < len(text):
            i += 1
            c = text[i]
            out.append(bytes([0x80 + int(c)]) if c in "123456" else esc[c])
        else:
            out.append(c.encode())
        i += 1
    for b in out:                       # about a key a frame or so
        sys.stdout.buffer.write(b)
        sys.stdout.buffer.flush()
        time.sleep(0.12)
time.sleep(max(0, float(sys.argv[2]) - (time.time() - start)))
