#!/usr/bin/env bash
# run.sh -- the Apple II ticker in AppleWin's core (emu/apple2/a2rig.c:
# FujiNet Go Apple II's core, headless) with an in-process FujiNet on
# SmartPort, against tools/fakefeed.py, in a network namespace of their own.
# From fujinet-fujibarrage's tools/a2rig/rig.sh and emu/adam/run.sh.
#
#   emu/apple2/run.sh OUT [fakefeed args...]
#
#   OUT        a new directory: ticker.log (emu/apple2/screen.py), dump/
#              (main RAM), shots/ (AppleWin's composite picture, a*.png;
#              tools/hgr.py's, f*.png), a2rig.log (FujiNet's log too)
#   IMAGE      the disk (default r2r/apple2/rss-ticker.po; its .map beside
#              it). Build it with FEED_BASE=http://127.0.0.1:8099/ for
#              fakefeed
#   SECS       emulated seconds (default 120)
#   EVERY      frames between RAM dumps (default 300)
#   SNAP       frames between AppleWin pictures (default 1800)
#   KEYS       a file of lines "SECONDS KEY" (a2rig's key: 27 is ESC)
#   FAST=1     frames flat out (fakefeed adds posts by request, not by time)
#   NOMOCK=1   no Mockingboard (the clock is then the //e's VBL flag)
#   STACKS=1   at 10 s, the 6502 stack's $0100-$017F and the C stack's
#              $BE00-$BEBF filled with $A5: the last dump shows how deep
#              each went (stack depth: in the summary)
#   LIVE=1     no namespace and no fakefeed: the real network, in real
#              time. One run, never in a loop
#
# FujiNet is fujinet-go-apple2-desktop's libfujinet.so (A2D); a2rig links
# its build/core libraries. The FujiNet config loses its cloud sections
# (they hold tokens) and boots the disk from SD slot 1.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
PROJ="$(dirname "$(dirname "$HERE")")"
OUT="$(realpath -m "${1:?usage: emu/apple2/run.sh OUT [fakefeed args...]}")"
shift
IMAGE="$(realpath "${IMAGE:-$PROJ/r2r/apple2/rss-ticker.po}")"
MAP="${IMAGE%.po}.map"
SECS="${SECS:-120}"
EVERY="${EVERY:-300}"
SNAP="${SNAP:-1800}"
A2D="${A2D:-$HOME/Workspace/fujinet-go-apple2-desktop}"
FNOUT="$A2D/tools/fujinet/work/out"

# the runner, built when its source is newer
RIG="$HERE/a2rig"
B="$A2D/build/core"
LIBS=("$B/libapple2session.a" "$B/applewin-libretro/applewin_libretro.a"
      "$B/applewin-common2/libcommon2.a" "$B/applewin-source/libappleii.a"
      "$B/applewin-libyaml/libyaml.a" "$B/applewin-minizip/libminizip.a"
      "$B/applewin-resource/libapple2roms.a" "$B/applewin-libwindows/libwindows.a")
if [ ! -x "$RIG" ] || [ "$HERE/a2rig.c" -nt "$RIG" ] || [ "$B/libapple2session.a" -nt "$RIG" ]; then
    cc -O2 -Wall -I"$A2D/core/applewin" -c "$HERE/a2rig.c" -o "$HERE/a2rig.o"
    c++ -o "$RIG" "$HERE/a2rig.o" "${LIBS[@]}" -lz -lSDL3 -lpthread -ldl
    rm -f "$HERE/a2rig.o"
fi

rm -rf "$OUT"
mkdir -p "$OUT/fn/SD/FujiNet" "$OUT/shots" "$OUT/dump"
cp -a "$FNOUT/data" "$OUT/fn/"
python3 -I - "$FNOUT/fnconfig.ini" "$OUT/fn/fnconfig.ini" <<'PY'
import re, sys
out, sec = [], ""
for line in open(sys.argv[1]).read().splitlines():
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
    if sec in ("GoogleDrive", "S3", "OneDrive") or sec.startswith("Mount"):
        continue
    if sec == "General" and line.startswith("configenabled="):
        line = "configenabled=0"
    if sec == "General" and line.startswith("boot_mode="):
        line = "boot_mode=0"
    if sec == "BOIP" and line.startswith("host="):
        line = "host=127.0.0.1"
    if sec == "BOIP" and line.startswith("port="):
        line = "port=1985"
    out.append(line)
out += ["", "[Mount1]", "hostslot=1", "path=/rss-ticker.po", "mode=r"]
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY
cp "$IMAGE" "$OUT/fn/SD/rss-ticker.po"

# the script: a RAM dump every EVERY frames, a picture every SNAP, the keys
python3 -I - "$MAP" "$OUT/script.txt" "$SECS" "$EVERY" "$SNAP" "${KEYS:-}" "${STACKS:-}" <<'PY'
import re, sys
mp, out, secs, every, snap, keys, stacks = sys.argv[1:8]
t = open(mp).read().split("Exports list by name:")[1].split("Exports list by value:")[0]
s = {n: int(a, 16) for n, a in re.findall(r"(\S+)\s+([0-9A-F]{6})\s+\S+", t)}
upd = s["_tk_upd"]
ev = []
total = int(float(secs) * 60)
for f in range(int(every), total + 1, int(every)):
    ev.append((f, 1, "dumpram dump/f 0x%x" % upd))
for f in range(int(snap), total + 1, int(snap)):
    ev.append((f, 2, "snapf shots/a"))
if keys:
    for line in open(keys):
        w = line.split()
        if len(w) >= 2:
            ev.append((round(float(w[0]) * 60), 0, "key " + w[1]))
ev.append((total, 3, "snapf shots/a"))
if stacks:
    for a in list(range(0x0100, 0x0180)) + list(range(0xBE00, 0xBEC0)):
        ev.append((600, 0, "poke 0x%x 0xa5" % a))
ev.sort()
cur, lines = 0, []
for f, _, c in ev:
    if f > cur:
        lines.append("wait %d" % (f - cur))
        cur = f
    lines.append(c)
open(out, "w").write("\n".join(lines) + "\n")
PY

run() {
    local pids=()
    if [ -z "${LIVE:-}" ]; then
        ip link set lo up
        python3 -I "$PROJ/tools/fakefeed.py" --port 8099 --log "$OUT/feed.log" "$@" \
            > "$OUT/fakefeed.out" 2>&1 &
        pids+=($!)
        sleep 0.5
    fi
    "$RIG" ${FAST:+-fast} -fn "$FNOUT/libfujinet.so" "$OUT/fn" "$OUT/script.txt" "$OUT" \
        > "$OUT/a2rig.log" 2>&1 || echo "a2rig exit $?" >> "$OUT/a2rig.log"
    kill "${pids[@]}" 2>/dev/null || true
}
export -f run
export OUT PROJ RIG FNOUT LIVE FAST NOMOCK
if [ -n "${LIVE:-}" ]; then
    run "$@"
else
    unshare -rn bash -c 'run "$@"' run "$@"
fi

python3 -I "$HERE/screen.py" "$OUT" "$MAP" || true
if [ -n "${STACKS:-}" ]; then
    python3 -I - "$OUT" <<'PY'
import os, sys
d = os.path.join(sys.argv[1], "dump")
ram = open(os.path.join(d, sorted(os.listdir(d))[-1]), "rb").read()
def untouched(lo, hi):
    n = 0
    while lo + n < hi and ram[lo + n] == 0xA5:
        n += 1
    return n
print("stack depth: 6502 stack untouched $0100-$%04X (%d of 128 filled bytes); "
      "C stack untouched $BE00-$%04X (%d of 192)" %
      (0x0100 + untouched(0x100, 0x180) - 1, untouched(0x100, 0x180),
       0xBE00 + untouched(0xBE00, 0xBEC0) - 1, untouched(0xBE00, 0xBEC0)))
PY
fi
cat "$OUT/a2rig.out" 2>/dev/null | tail -n 3
grep -E '^(rows scrolled|chime frames)' "$OUT/ticker.log" 2>/dev/null || tail -n 20 "$OUT/a2rig.log"
