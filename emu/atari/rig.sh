#!/usr/bin/env bash
# rig.sh -- the 800 ticker in asim (libatari800, emu/atari/asim.c) over
# NetSIO, against a private fujinet-pc ATARI and tools/fakefeed.py, in a
# network namespace of their own (so nothing reaches the real feeds, and no
# port can clash). Adapted from fujinet-fujiblast's tools/atarisim/rig.sh.
#
#   emu/atari/rig.sh OUT [fakefeed args...]
#
#   OUT        a new directory: asim's dumps (sNNNN.mem every EVERY seconds),
#              ticker.log (emu/atari/screen.py's decode), the logs
#   IMAGE      the disk (default r2r/atari/rss-ticker.atr), mounted in slot
#              1; asim cold starts and the FujiNet boots it
#   FNPC_DIST  a fujinet-pc ATARI dist with the XML parser (default
#              ~/Workspace/fn-h25/build/dist, 2026-12-01); copied, never run
#              in place
#   SECS       seconds to run after the cold start (default 300)
#   EVERY      seconds between dumps (default 4)
#   ESC=T      press ESC at T seconds, then dump the screen every 15 s for
#              90 s (config1..6: CONFIG loading, then up)
#   GTIA=1     log every ANTIC/GTIA write (gtia.log: frame, scanline, ...)
#   POKEY=1    log POKEY writes (ticks and chimes are counted from it)
#   WAV=1      record the sound (sound.wav)
#   PAL=1, XL=1  a PAL machine / an 800XL (default: an NTSC 800, 48K)
#   LIVE=1     no namespace and no fakefeed: the real network, on NetSIO
#              9987 (your own hub holds 9997). One run, never in a loop.
#
# asim keeps to real time on NetSIO, so SECS is wall-clock time too.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
PROJ="$(dirname "$(dirname "$HERE")")"
OUT="$(realpath -m "${1:?usage: emu/atari/rig.sh OUT [fakefeed args...]}")"
shift
IMAGE="$(realpath "${IMAGE:-$PROJ/r2r/atari/rss-ticker.atr}")"
MAP="${IMAGE%.atr}.map"
FNPC_DIST="${FNPC_DIST:-$HOME/Workspace/fn-h25/build/dist}"
SECS="${SECS:-300}"
EVERY="${EVERY:-4}"
ASIM="$HERE/asim"
[ -x "$ASIM" ] || make -C "$HERE" >/dev/null
if [ -n "${LIVE:-}" ]; then PORT=9987; WEB=8189; else PORT=9997; WEB=8013; fi

rm -rf "$OUT"
mkdir -p "$OUT/fn/SD"

# fujinet-pc: the disk in slot 1 (host 1 is SD), CONFIG off, our NetSIO port
cp -a "$FNPC_DIST/fujinet" "$FNPC_DIST/run-fujinet" "$FNPC_DIST/data" "$OUT/fn/"
cp "$IMAGE" "$OUT/fn/SD/rss-ticker.atr"
python3 -I - "$FNPC_DIST/fnconfig.ini" "$OUT/fn/fnconfig.ini" "$PORT" <<'PY'
import re, sys
out, sec = [], ""
for line in open(sys.argv[1]).read().splitlines():
    line = line.rstrip("\r")
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
    if sec in ("GoogleDrive", "S3", "OneDrive") or sec.startswith("Mount"):
        continue
    if sec == "General" and line.startswith("configenabled="):
        line = "configenabled=0"
    if sec == "BOIP" and line.startswith("port="):
        line = "port=" + sys.argv[3]
    out.append(line)
out += ["", "[Mount1]", "hostslot=1", "path=/rss-ticker.atr", "mode=r"]
open(sys.argv[2], "w").write("\r\n".join(out) + "\r\n")
PY

# asim's script: boot, then a dump every EVERY seconds (60 frames a second;
# 50 on PAL)
FPS=60; [ -n "${PAL:-}" ] && FPS=50
python3 -I - "$OUT/script.txt" "$SECS" "$EVERY" "$FPS" "${ESC:-}" "$OUT" \
    "${GTIA:-}" "${POKEY:-}" "${WAV:-}" <<'PY'
import sys
path, secs, every, fps, esc, out, gtia, pokey, wav = sys.argv[1:]
secs, every, fps = int(secs), int(every), int(fps)
s = ["wait 120", "coldstart"]
if gtia: s.append("gtia gtia.log")         # (asim puts them in its OUT)
if pokey: s.append("pokey pokey.log")
if wav: s.append("wav sound.wav")
t = 0
esc = int(esc) if esc else None
while t + every <= secs:
    if esc is not None and t < esc <= t + every:
        s += ["wait %d" % ((esc - t) * fps), "keycode 28", "wait 6", "nokey"]
        for n in range(1, 7):           # CONFIG loads over SIO: a while
            s += ["wait %d" % (15 * fps), "shot config%d" % n]
        break
    t += every
    s += ["wait %d" % (every * fps), "shot s%04d" % t]
open(path, "w").write("\n".join(s) + "\n")
PY

run() {
    if [ -z "${LIVE:-}" ]; then
        ip link set lo up
        python3 -I "$PROJ/tools/fakefeed.py" --port 8099 --log "$OUT/feed.log" "$@" \
            > "$OUT/fakefeed.out" 2>&1 &
        ff=$!
    fi
    ( cd "$OUT/fn" && exec setsid ./run-fujinet -u "http://127.0.0.1:$WEB" -c fnconfig.ini -s SD ) \
        > "$OUT/fujinet.log" 2>&1 &
    fn=$!
    trap 'kill -- -$fn ${ff:-} 2>/dev/null; true' EXIT
    for _ in $(seq 40); do ss -ltn | grep -q ":$PORT " && break; sleep 0.25; done
    sleep 1
    "$ASIM" ${XL:+-xl} ${PAL:+-pal} -netsio "$PORT" - "$OUT/script.txt" "$OUT" \
        > "$OUT/asim.log" 2>&1 || true
}
export -f run
export OUT PROJ PORT WEB ASIM XL PAL LIVE
if [ -n "${LIVE:-}" ]; then
    run "$@"
else
    unshare -rn bash -c 'run "$@"' run "$@"
fi

# anything of ours still running (run-fujinet restarts fujinet), found by
# its directory: never by pattern (pgrep -f matches this shell too)
for d in /proc/[0-9]*; do
    [ "$(readlink "$d/cwd" 2>/dev/null)" = "$OUT/fn" ] && kill -9 "${d#/proc/}" 2>/dev/null
done
true

python3 -I "$HERE/screen.py" "$OUT" "$MAP" "$EVERY" | tail -3
grep -h CRASH "$OUT/asim.log" | head -3 || true
