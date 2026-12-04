#!/usr/bin/env bash
# run.sh -- the Adam ticker in adamcore (emu/adam/adamrig.c, FujiNet Go
# Adam's core, headless) against a private fujinet-pc (an ADAM build with
# the XML parser) and tools/fakefeed.py, in a network namespace of their
# own. From fujinet-fujibarrage's tools/adamrig/run-adam.sh and
# emu/coco/run.sh. The emulator listens for AdamNet over IP (BoIP); the
# FujiNet dials it and serves the image as the Adam's first disk.
#
#   emu/adam/run.sh OUT [fakefeed args...]
#
#   OUT        a new directory: ticker.log (emu/adam/screen.py), shots/
#              (pictures), dump/ (RAM and VRAM), the logs
#   IMAGE      the image (default r2r/adam/rss-ticker.ddp)
#   FNPC_DIST  a fujinet-pc ADAM dist with the XML parser (default
#              _cache/fw-adam/build/dist: fujinet-firmware master, built
#              with cmake -DFUJINET_TARGET=ADAM); copied, never run in place
#   SECS       seconds to run (default 120), in real time
#   EVERY      a picture every n frames (default 600)
#   DUMP       RAM and VRAM every n frames (default 120)
#   KEYS       a file of lines "SECONDS TEXT": \e ESCAPE, \n RETURN, \1-\6
#              SmartKeys I-VI
#   CONFIG=1   boot through the FujiNet's CONFIG, the user's way: SmartKey
#              VI (BOOT) at CONFIG_AT seconds (default 14)
#   WAV=1      the sound too (sound.wav)
#   LIVE=1     no namespace and no fakefeed: the real network. One run,
#              never in a loop
#
# adamcore is ~/Workspace/adamcore (build/libadamcore.a), the ROMs
# ~/Workspace/adam-roms.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
PROJ="$(dirname "$(dirname "$HERE")")"
OUT="$(realpath -m "${1:?usage: emu/adam/run.sh OUT [fakefeed args...]}")"
shift
IMAGE="$(realpath "${IMAGE:-$PROJ/r2r/adam/rss-ticker.ddp}")"
MAP="${IMAGE%.ddp}.map"
FNPC_DIST="${FNPC_DIST:-$PROJ/_cache/fw-adam/build/dist}"
SECS="${SECS:-120}"
EVERY="${EVERY:-600}"
DUMP="${DUMP:-120}"
ADAMCORE="${ADAMCORE:-$HOME/Workspace/adamcore}"
ROMS="${ROMS:-$HOME/Workspace/adam-roms}"
BOIP=9993
if [ -n "${LIVE:-}" ]; then WEB=8193; else WEB=8133; fi

# the runner, built when its source is newer
RIG="$HERE/adamrig"
if [ ! -x "$RIG" ] || [ "$HERE/adamrig.c" -nt "$RIG" ] || [ "$ADAMCORE/build/libadamcore.a" -nt "$RIG" ]; then
    cc -O2 -I "$ADAMCORE/include" -I "$ADAMCORE/src" -o "$RIG" "$HERE/adamrig.c" \
        "$ADAMCORE/build/libadamcore.a" -lm -lpthread
fi

rm -rf "$OUT"
mkdir -p "$OUT/fn/SD" "$OUT/shots" "$OUT/dump"
cp -a "$FNPC_DIST/fujinet" "$FNPC_DIST/data" "$OUT/fn/"
cp "$IMAGE" "$OUT/fn/SD/rss-ticker.ddp"
python3 -I - "$FNPC_DIST/fnconfig.ini" "$OUT/fn/fnconfig.ini" "${CONFIG:-0}" "$BOIP" <<'PY'
import re, sys
out, sec = [], ""
for line in open(sys.argv[1]).read().splitlines():
    line = line.rstrip("\r")
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
    if sec in ("GoogleDrive", "S3", "OneDrive", "BOIP") or sec.startswith("Mount"):
        continue
    if sec == "General" and line.startswith("configenabled="):
        line = "configenabled=" + sys.argv[3]
    if sec == "General" and line.startswith("boot_mode="):
        line = "boot_mode=0"
    out.append(line)
out += ["", "[Mount1]", "hostslot=1", "path=/rss-ticker.ddp", "mode=r",
        "", "[BOIP]", "enabled=1", "host=127.0.0.1", "port=" + sys.argv[4]]
open(sys.argv[2], "w").write("\r\n".join(out) + "\r\n")
PY

: > "$OUT/keys"
[ "${CONFIG:-0}" = 1 ] && printf '%s \\6\n' "${CONFIG_AT:-14}" >> "$OUT/keys"
[ -n "${KEYS:-}" ] && cat "$KEYS" >> "$OUT/keys"

run() {
    local pids=()
    if [ -z "${LIVE:-}" ]; then
        ip link set lo up
        python3 -I "$PROJ/tools/fakefeed.py" --port 8099 --log "$OUT/feed.log" "$@" \
            > "$OUT/fakefeed.out" 2>&1 &
        pids+=($!)
    fi
    # the emulator listens first; the FujiNet dials it once it is up
    python3 -I "$HERE/keys.py" "$OUT/keys" $((SECS + 2)) | \
        "$RIG" -os7 "$ROMS/OS7.rom" -eos "$ROMS/EOS.rom" -wp "$ROMS/WP.rom" -fujinet "$BOIP" \
            --throttle --stdin-keys --frames $((SECS * 60)) \
            --ppm-every "$EVERY" "$OUT/shots/f" --dump-every "$DUMP" "$OUT/dump/f" \
            ${WAV:+--wav "$OUT/sound.wav"} > "$OUT/emu.log" 2>&1 &
    local emu=$!
    sleep 0.5
    ( cd "$OUT/fn" && exec ./fujinet -c fnconfig.ini -s SD -u "http://127.0.0.1:$WEB" ) \
        > "$OUT/fujinet.log" 2>&1 &
    pids+=($!)
    wait $emu || true
    kill "${pids[@]}" 2>/dev/null || true
}
export -f run
export OUT PROJ HERE RIG ROMS BOIP WEB SECS EVERY DUMP LIVE WAV
if [ -n "${LIVE:-}" ]; then
    run "$@"
else
    unshare -rn bash -c 'run "$@"' run "$@"
fi

# anything of ours still running, found by its directory (never by
# pattern: pgrep -f matches this shell too)
for d in /proc/[0-9]*; do
    c="$(readlink "$d/cwd" 2>/dev/null)" || continue
    case "$c" in "$OUT/fn"|"$OUT") kill -9 "${d#/proc/}" 2>/dev/null ;; esac
done

for f in "$OUT"/shots/f*.ppm; do
    [ -e "$f" ] && magick "$f" "${f%.ppm}.png" && rm "$f"
done
python3 -I "$HERE/screen.py" "$OUT" "$MAP" || true
grep -E '^(VERDICT|rows scrolled|chime frames)' "$OUT/ticker.log" 2>/dev/null || tail -n 20 "$OUT/emu.log"
