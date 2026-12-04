#!/usr/bin/env bash
# run.sh -- the CoCo ticker in MAME, against a private fujinet-pc (the COCO
# build: DriveWire over the Becker port, 65504) and tools/fakefeed.py, in a
# network namespace of their own. From fujinet-fujiblast's tools/cocosim.
#
#   emu/coco/run.sh OUT [fakefeed args...]
#
#   OUT        a new directory: ticker.log (emu/coco/ticker.lua), snapshots,
#              the logs
#   DISK       the disk (default r2r/coco/rss-ticker.dsk), in the FujiNet's
#              slot 1; HDB-DOS boots it with RUN"AUTOEXEC" (TK_BOOT)
#   MACHINE    coco (default: the CoCo 1/2, MC6847) or coco3
#   FNPC_DIST  a fujinet-pc COCO dist with the XML parser (default
#              ~/Workspace/fujinet-firmware/build/dist); copied, never run
#              in place
#   SECS       seconds to run (default 120). MAME runs at real speed:
#              DriveWire's waits are counted loops
#   WAV=1      record the sound (sound.wav)
#   LIVE=1     no namespace and no fakefeed: the real network. One run,
#              never in a loop
#   TK_*       passed to emu/coco/ticker.lua
#
# MAME is ~/Workspace/mame (./mame), ROMs from its roms/.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
PROJ="$(dirname "$(dirname "$HERE")")"
OUT="$(realpath -m "${1:?usage: emu/coco/run.sh OUT [fakefeed args...]}")"
shift
DISK="$(realpath "${DISK:-$PROJ/r2r/coco/rss-ticker.dsk}")"
MAP="${DISK%.dsk}.sym"
MACHINE="${MACHINE:-coco}"
FNPC_DIST="${FNPC_DIST:-$HOME/Workspace/fujinet-firmware/build/dist}"
SECS="${SECS:-120}"
MAME="${MAME:-$HOME/Workspace/mame}"
BIOS=hdbk12; [ "$MACHINE" = coco3 ] && BIOS=hdbk3
if [ -n "${LIVE:-}" ]; then WEB=8191; else WEB=8131; fi

rm -rf "$OUT"
mkdir -p "$OUT/fn/SD" "$OUT/cfg" "$OUT/snap" "$OUT/nvram"

# fujinet-pc: the disk in slot 1 (host 1 is SD), CONFIG off
cp -a "$FNPC_DIST/fujinet" "$FNPC_DIST/data" "$OUT/fn/"
cp "$DISK" "$OUT/fn/SD/rss-ticker.dsk"
python3 -I - "$FNPC_DIST/fnconfig.ini" "$OUT/fn/fnconfig.ini" <<'PY'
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
    out.append(line)
out += ["", "[Mount1]", "hostslot=1", "path=/rss-ticker.dsk", "mode=r"]
open(sys.argv[2], "w").write("\r\n".join(out) + "\r\n")
PY

# MAME: the Becker port on, the CoCo 3 on an RGB monitor; blank charset
# ROMs where MAME 0.289's set lacks them (the VDGs', the GIME's): its own
# pictures then show no text, so emu/coco/shot.py draws the screen from RAM
{
    echo '<?xml version="1.0"?>'
    echo '<mameconfig version="10"><system name="'"$MACHINE"'"><input>'
    echo '<port tag=":beckerport" type="CONFIG" mask="1" defvalue="0" value="1" />'
    [ "$MACHINE" = coco3 ] && echo '<port tag=":screen_config" type="CONFIG" mask="1" defvalue="0" value="1" />'
    echo '</input></system></mameconfig>'
} > "$OUT/cfg/$MACHINE.cfg"
for spec in mc6847:mc6847_charset.bin:280 mc6847t1:mc6847t1_charset_needredump.bin:1152 \
            gime_ntsc:gime_charset.bin:640 \
            gime_pal:gime_charset.bin:640; do
    IFS=: read -r dev name size <<< "$spec"
    mkdir -p "$OUT/romx/$dev"
    head -c "$size" /dev/zero > "$OUT/romx/$dev/$name"
done

sound=(-sound none)
[ -n "${WAV:-}" ] && sound=(-sound auto -wavwrite "$OUT/sound.wav")

run() {
    local pids=()
    if [ -z "${LIVE:-}" ]; then
        ip link set lo up
        python3 -I "$PROJ/tools/fakefeed.py" --port 8099 --log "$OUT/feed.log" "$@" \
            > "$OUT/fakefeed.out" 2>&1 &
        pids+=($!)
    fi
    ( cd "$OUT/fn" && exec ./fujinet -c fnconfig.ini -s SD -u "http://127.0.0.1:$WEB" ) \
        > "$OUT/fujinet.log" 2>&1 &
    pids+=($!)
    for _ in $(seq 40); do ss -ltn | grep -q ":65504 " && break; sleep 0.25; done
    sleep 1
    ( cd "$MAME" && TK_MAP="$MAP" TK_OUT="$OUT" TK_SECS="$SECS" \
        ./mame "$MACHINE" -rompath "roms;$OUT/romx" -ext "fdc,bios=$BIOS" \
            -video none "${sound[@]}" -snapshot_directory "$OUT/snap" \
            -cfg_directory "$OUT/cfg" -nvram_directory "$OUT/nvram" \
            -autoboot_script "$HERE/ticker.lua" -skip_gameinfo \
            -seconds_to_run $((SECS + 5)) > "$OUT/mame.log" 2>&1 ) || true
    kill "${pids[@]}" 2>/dev/null || true
}
export -f run
export OUT PROJ HERE MAP MACHINE BIOS WEB MAME SECS LIVE
export sound_args="${sound[*]}"
if [ -n "${LIVE:-}" ]; then
    run "$@"
else
    unshare -rn bash -c 'sound=($sound_args); run "$@"' run "$@"
fi

# anything of ours still running, found by its directory (never by
# pattern: pgrep -f matches this shell too)
for d in /proc/[0-9]*; do
    c="$(readlink "$d/cwd" 2>/dev/null)" || continue
    case "$c" in "$OUT/fn"|"$OUT") kill -9 "${d#/proc/}" 2>/dev/null ;; esac
done
true

grep -E '^(FAIL|VERDICT|rows scrolled)' "$OUT/ticker.log" 2>/dev/null || tail -n 20 "$OUT/mame.log"
