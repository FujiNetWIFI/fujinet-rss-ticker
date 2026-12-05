#!/usr/bin/env bash
# run.sh -- the PC ticker in MAME, against a private fujinet-pc (the RS232
# build) and tools/fakefeed.py, in a network namespace of their own. From
# fujinet-fujibarrage's tools/dosrig/rig.sh and emu/coco/run.sh. DOS boots
# from a copy of the rig's boot floppy, with FUJINET.SYS on COM1 (MAME's
# null modem, a socket to the FujiNet's BoIP port), the three programs and
# TSEL.COM copied on, and an AUTOEXEC.BAT that runs TSEL (or PROG).
#
#   emu/dos/run.sh OUT [fakefeed args...]
#
#   OUT        a new directory: ticker.log (emu/dos/ticker.lua), shotNN.png,
#              the logs
#   R2R        where the programs are (default r2r/msdos); their maps are
#              there too (emu/dos/build.sh's variants) or in build/
#   MACHINE    cga (default: the 5150), vga (the 5150 with MAME's VGA), pcjr
#              (the 0.263 MAME binary ~/Workspace/mame/mamed: its PCjr takes
#              -ramsize; RAM, default 128K)
#   PROG       what AUTOEXEC.BAT runs (default TSEL: it picks)
#   RUNS       the program that should end up running, whose map the rig
#              reads (default: TSEL's pick for MACHINE, else PROG)
#   BOOT       the boot floppy (default ~/Vintage/IBM 5160 PCXT/fn-dos21.img)
#   FNPC_DIST  a fujinet-pc RS232 dist with the XML parser (default
#              ~/Workspace/fujinet-pc-rs232/build/dist); copied, never run
#              in place
#   BAUD       FUJINET.SYS's and the null modem's (default 115200; the PCjr
#              9600)
#   ROMSTUB=1  ROMSTUB.COM (emu/dos/romstub.asm, built into build/) runs
#              first: the ISA card's ROM as far as the ticker can tell (with
#              NOFN=1 and a TICKER_FAKE_DATA build: ESC's path to CONFIG)
#   NOFN=1     no FujiNet at all: no FUJINET.SYS, no fujinet-pc (a
#              TICKER_FAKE_DATA build), MAME as fast as it goes
#   SECS       seconds to run, emulated (default 180: DOS takes ~60 to boot)
#   WAV=1      record the sound (sound.wav)
#   LIVE=1     no namespace and no fakefeed: the real network. One run,
#              never in a loop
#   TK_*       passed to emu/dos/ticker.lua
#
# MAME is ~/Workspace/mame (./mame), ROMs from its roms/.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
PROJ="$(dirname "$(dirname "$HERE")")"
OUT="$(realpath -m "${1:?usage: emu/dos/run.sh OUT [fakefeed args...]}")"
shift
R2R="$(realpath "${R2R:-$PROJ/r2r/msdos}")"
MACHINE="${MACHINE:-cga}"
PROG="${PROG:-TSEL}"
BOOT="${BOOT:-$HOME/Vintage/IBM 5160 PCXT/fn-dos21.img}"
FNPC_DIST="${FNPC_DIST:-$HOME/Workspace/fujinet-pc-rs232/build/dist}"
SECS="${SECS:-180}"
MAME="${MAME:-$HOME/Workspace/mame}"
BOIP=1990
WEB=8132
[ -n "${LIVE:-}" ] && WEB=8192

case "$MACHINE" in
    cga)  SYSTEM=ibm5150; MARGS=(-flop1); SER=-isa2:com:serport0; BAUD="${BAUD:-115200}"; PORT=1 ;;
    vga)  SYSTEM=ibm5150; MARGS=(-isa1 vga -flop1); SER=-isa2:com:serport0; BAUD="${BAUD:-115200}"; PORT=1 ;;
    pcjr) SYSTEM=ibmpcjr; MARGS=(-ramsize "${RAM:-128K}" -flop)
          SER=-serport; BAUD="${BAUD:-9600}"; PORT=2 ;;
    *)    echo "MACHINE: cga, vga or pcjr" >&2; exit 2 ;;
esac
declare -A CODES=([9600]=7 [19200]=9 [38400]=11 [57600]=12 [115200]=13)

rm -rf "$OUT"
mkdir -p "$OUT/fn/SD" "$OUT/cfg" "$OUT/snap" "$OUT/nvram"
if [ "$MACHINE" = pcjr ]; then
    # MAME 0.289's PCjr won't boot with -ram: the 0.263 binary (mamed),
    # from a directory of its own with the ROMs beside it
    mkdir -p "$OUT/mamed"
    ln -s "$MAME/mamed" "$OUT/mamed/mame"
    ln -s "$MAME/roms" "$OUT/mamed/roms"
    MAME="$OUT/mamed"
fi

# The programs' DGROUP symbols (the map's are seg:off from the load image's
# start; DGROUP's own line says where it starts)
syms() {
    python3 -I - "$1" <<'PY'
import re, sys
text = open(sys.argv[1]).read()
dg = re.search(r"^DGROUP\s+([0-9a-f]{4}):([0-9a-f]{4})", text, re.M)
base = int(dg.group(1), 16) * 16 + int(dg.group(2), 16)
out = {}
for seg, off, name in re.findall(r"^([0-9a-f]{4}):([0-9a-f]{4})[+*]?\s+_(\w+)\s*$", text, re.M):
    a = int(seg, 16) * 16 + int(off, 16) - base
    if 0 <= a < 0x10000:
        out.setdefault(name, a)
print(",".join("%s=%d" % kv for kv in out.items()))
PY
}
prog_lc="$(echo "$PROG" | tr A-Z a-z)"
case "$PROG" in
    TSEL) case "$MACHINE" in cga) mp=ticker ;; vga) mp=tickvga ;; pcjr) mp=tickerjr ;; esac ;;
    *) mp="$prog_lc" ;;
esac
mp="${RUNS:-$mp}"               # the program that ends up running (a hand-over)
MAP="$R2R/$mp-msdos.map"           # (a variant's copy, beside its programs)
[ -f "$MAP" ] || MAP="$PROJ/build/$mp-msdos.map"
TK_SYMS="$(syms "$MAP")"

# The boot floppy: FUJINET.SYS on the FujiNet's port, the programs
cp "$BOOT" "$OUT/boot.img"
mdel -i "$OUT/boot.img" ::AUTOEXEC.BAT 2>/dev/null || true
if [ -n "${NOFN:-}" ]; then
    mdel -i "$OUT/boot.img" ::CONFIG.SYS 2>/dev/null || true
else
    printf 'DEVICE=FUJINET.SYS FUJI_PORT=%s FUJI_BPS=%s\r\n' "$PORT" "$BAUD" > "$OUT/config.sys"
    mcopy -o -i "$OUT/boot.img" "$OUT/config.sys" ::CONFIG.SYS
fi
if [ -n "${ROMSTUB:-}" ]; then
    mcopy -o -i "$OUT/boot.img" "$PROJ/build/romstub.com" ::ROMSTUB.COM
    printf '@ECHO OFF\r\nROMSTUB\r\n%s\r\n' "$PROG" > "$OUT/autoexec.bat"
else
    printf '@ECHO OFF\r\n%s\r\n' "$PROG" > "$OUT/autoexec.bat"
fi
mcopy -o -i "$OUT/boot.img" "$OUT/autoexec.bat" ::AUTOEXEC.BAT
for f in ticker tickerjr tickvga; do
    mcopy -o -i "$OUT/boot.img" "$R2R/$f.exe" "::$(echo $f | tr a-z A-Z).EXE"
done
mcopy -o -i "$OUT/boot.img" "$R2R/tsel.com" ::TSEL.COM

# fujinet-pc: BoIP on our port, at BAUD, CONFIG off, the cloud sections out
if [ -z "${NOFN:-}" ]; then
    cp -a "$FNPC_DIST/fujinet" "$FNPC_DIST/data" "$OUT/fn/"
    python3 -I - "$FNPC_DIST/fnconfig.ini" "$OUT/fn/fnconfig.ini" "$BOIP" "$BAUD" <<'PY'
import re, sys
out, sec = [], ""
for line in open(sys.argv[1]).read().splitlines():
    line = line.rstrip("\r")
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
    if sec in ("GoogleDrive", "S3", "OneDrive") or re.match(r"(Host|Mount)\d", sec):
        continue
    if sec == "General" and line.startswith("configenabled="):
        line = "configenabled=0"
    if sec == "BOIP" and line.startswith("host="):
        line = "host=127.0.0.1"
    if sec == "BOIP" and line.startswith("port="):
        line = "port=" + sys.argv[3]
    if sec == "Serial" and line.startswith("baud="):
        line = "baud=" + sys.argv[4]
    out.append(line)
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY
fi

serial=()
throttle=(-nothrottle)
code=-1
if [ -z "${NOFN:-}" ]; then
    serial=("$SER" null_modem -bitb "socket.127.0.0.1:$BOIP")
    throttle=()                 # the FujiNet and fakefeed keep real time
    code="${CODES[$BAUD]}"
fi
sound=(-sound none)
[ -n "${WAV:-}" ] && sound=(-sound auto -wavwrite "$OUT/sound.wav")

run() {
    local pids=()
    if [ -z "${LIVE:-}" ] && [ -z "${NOFN:-}" ]; then
        ip link set lo up
        python3 -I "$PROJ/tools/fakefeed.py" --port 8099 --log "$OUT/feed.log" "$@" \
            > "$OUT/fakefeed.out" 2>&1 &
        pids+=($!)
    fi
    if [ -z "${NOFN:-}" ]; then
        ( cd "$OUT/fn" && exec ./fujinet -c fnconfig.ini -s SD -u "http://127.0.0.1:$WEB" ) \
            > "$OUT/fujinet.log" 2>&1 &
        pids+=($!)
        for _ in $(seq 40); do ss -ltn | grep -q ":$BOIP " && break; sleep 0.25; done
        sleep 1
    fi
    ( cd "$MAME" && TK_SYMS="$TK_SYMS" TK_OUT="$OUT" TK_SECS="$SECS" TK_BAUD="$code" \
        ./mame "$SYSTEM" -rompath roms "${MARGS[@]}" "$OUT/boot.img" "${serial[@]}" \
            -video none "${sound[@]}" "${throttle[@]}" -snapshot_directory "$OUT/snap" \
            -cfg_directory "$OUT/cfg" -nvram_directory "$OUT/nvram" \
            -autoboot_script "$HERE/ticker.lua" -skip_gameinfo > "$OUT/mame.log" 2>&1 ) || true
    kill "${pids[@]}" 2>/dev/null || true
}
export -f run
export OUT PROJ HERE SYSTEM SER BOIP WEB MAME SECS LIVE NOFN TK_SYMS code
export margs_args="${MARGS[*]}" serial_args="${serial[*]}" sound_args="${sound[*]}" \
       throttle_args="${throttle[*]}"
if [ -n "${LIVE:-}" ] || [ -n "${NOFN:-}" ]; then
    run "$@"
else
    unshare -rn bash -c 'MARGS=($margs_args); serial=($serial_args); sound=($sound_args);
                         throttle=($throttle_args); run "$@"' run "$@"
fi

# anything of ours still running, found by its directory (never by
# pattern: pgrep -f matches this shell too)
for d in /proc/[0-9]*; do
    c="$(readlink "$d/cwd" 2>/dev/null)" || continue
    case "$c" in "$OUT/fn"|"$OUT") kill -9 "${d#/proc/}" 2>/dev/null ;; esac
done

# MAME's pictures, named for the shots that asked for them
if [ -f "$OUT/snaps.txt" ] && [ -d "$OUT/snap/$SYSTEM" ]; then
    paste -d' ' "$OUT/snaps.txt" <(ls "$OUT/snap/$SYSTEM" | sort) | while read -r tag f; do
        [ -n "$f" ] && mv "$OUT/snap/$SYSTEM/$f" "$OUT/$tag.png"
    done
fi
grep -E '^(FAIL|VERDICT|rows scrolled|DGROUP)' "$OUT/ticker.log" 2>/dev/null || tail -n 20 "$OUT/mame.log"
