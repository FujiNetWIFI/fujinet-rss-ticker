#!/usr/bin/env bash
# run.sh -- the ticker in MAME's a5200 with the FujiNet cart, against a
# private fujinet-pc and tools/fakefeed.py, in a network namespace of its own
# (so nothing reaches the real feeds, and no port can clash).
#
#   emu/run.sh OUT [fakefeed args...]
#
#   OUT     a new directory for the log, snapshots, feed log, sound
#   FNPC    a copy of a fujinet-pc RS232 dist dir that knows .a52 and has the
#           XML parser (e.g. of ~/Workspace/fn-5200-book/build/dist); its
#           [BOIP] port is set here
#   IMAGE   the cart image (default r2r/atari5200/rss-ticker.bin), served at
#           power-on; * then swaps in the CONFIG baked into this MAME
#   SECS    emulated seconds to run (default 60)
#   WAV=1   record the sound to OUT/sound.wav
#   LIVE=1  no namespace and no fakefeed: the real network, at real speed
#           (one run, spaced visits; never in a loop)
#   TK_*    passed to emu/ticker.lua (TK_SHOTS, TK_STAR, TK_HANG, TK_EVERY)
#
# MAME is ~/Workspace/mame-a5200 (./a5200), ROMs from ~/Workspace/mame/roms.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
PROJ="$(dirname "$HERE")"
OUT="$(realpath -m "${1:?usage: emu/run.sh OUT [fakefeed args...]}")"
shift
IMAGE="$(realpath "${IMAGE:-$PROJ/r2r/atari5200/rss-ticker.bin}")"
: "${FNPC:?set FNPC to a fujinet-pc dist dir copy}"
FNPC="$(realpath "$FNPC")"
SECS="${SECS:-60}"
MAME="${MAME:-$HOME/Workspace/mame-a5200}"
ROMS="${ROMS:-$HOME/Workspace/mame/roms}"
BOIP=19991
FEED_PORT=8099

if [ -z "${LIVE:-}" ] && [ -z "${IN_NS:-}" ]; then
    exec unshare -rn env IN_NS=1 "$0" "$OUT" "$@"
fi
[ -n "${IN_NS:-}" ] && ip link set lo up

mkdir -p "$OUT"/{snap,nvram,cfg}
rm -f "$OUT"/{feed.log,ticker.log,sound.wav} "$OUT"/*.png
pids=()
cleanup() { for p in "${pids[@]}"; do kill "$p" 2>/dev/null || true; done; wait 2>/dev/null || true; }
trap cleanup EXIT

# fujinet-pc: BoIP on our port (the ini is CRLF)
sed -i "/^\[BOIP\]/,/^\[/ s/^port=[0-9]*\r\?$/port=$BOIP\r/" "$FNPC/fnconfig.ini"
grep -q "^port=$BOIP" "$FNPC/fnconfig.ini" || { echo "run.sh: couldn't set the BoIP port in $FNPC/fnconfig.ini" >&2; exit 1; }
(cd "$FNPC" && exec ./fujinet -c fnconfig.ini -s SD -u http://127.0.0.1:8188 >"$OUT/fujinet.log" 2>&1) &
pids+=($!)

if [ -z "${LIVE:-}" ]; then
    python3 -I "$PROJ/tools/fakefeed.py" --port $FEED_PORT --log "$OUT/feed.log" "$@" \
        >"$OUT/fakefeed.out" 2>&1 &
    pids+=($!)
fi

for _ in $(seq 50); do
    (exec 3<>/dev/tcp/127.0.0.1/$BOIP) 2>/dev/null && break
    sleep 0.2
done

# LIVE runs at real speed, so the feeds' visits are as far apart as on a
# real 5200 (Google News refuses requests close together)
throttle=(-nothrottle)
[ -n "${LIVE:-}" ] && throttle=()

sound=(-sound none)
[ -n "${WAV:-}" ] && sound=(-sound none -wavwrite "$OUT/sound.wav")

cd "$MAME"
export FUJINET_DEBUG="${FUJINET_DEBUG:-}"; [ -z "$FUJINET_DEBUG" ] && unset FUJINET_DEBUG
FUJINET_TCP=127.0.0.1:$BOIP FUJINET_IMAGE="$IMAGE" \
TK_MAP="${IMAGE%.bin}.map" TK_OUT="$OUT" TK_SECS="$SECS" \
    ./a5200 a5200 -rompath "$ROMS" -cartslot fujinet \
        -snapshot_directory "$OUT/snap" -nvram_directory "$OUT/nvram" -cfg_directory "$OUT/cfg" \
        -skip_gameinfo -autoboot_script "$HERE/ticker.lua" \
        -video none "${sound[@]}" "${throttle[@]}" -seconds_to_run $((SECS + 5)) \
        >"$OUT/mame.log" 2>&1 || true
grep -E '^(FAIL|VERDICT|rows scrolled)' "$OUT/ticker.log" || tail -n 20 "$OUT/mame.log"
