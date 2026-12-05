#!/usr/bin/env bash
# 86box.sh -- the PC ticker's speed on a real PC's timing: 86Box (cycle-
# exact: a 4.77 MHz 8088 with CGA's wait states, a PCjr, a Tandy 1000, an
# XT with an 8-bit VGA card ...), headless, no FujiNet. From
# fujinet-fujibarrage's tools/dosrig/86box.sh (MAME's 8088 runs 2-3x too
# fast to time anything).
#
#   emu/dos/86box.sh OUT [SECS]
#
# The programs (R2R, default build/dos-stats) must be a TICKER_STATS build
# on canned posts (emu/dos/build.sh stats '-DTICKER_FAKE_DATA
# -DVISIT_SECS=5 -DTICKER_STATS'): they write A:\STATS.TXT, the frames 60
# row moves, 21 mastheads and 800 cells took, then the characters typed
# late, after 100 rows. VM is the 86Box machine copied (default ~/Vintage/
# IBM 5150 PC); VMSET, settings over it in the rig's copy only: "Section|
# key = value" lines separated by ';' (an empty value drops the key). PROG:
# what AUTOEXEC.BAT runs (default TSEL). SECS default 300 (real time).
#
#   the PCjr:        VM="$HOME/Vintage/IBM 4860 PCjr"
#   a Tandy 1000:    VM="$HOME/Vintage/Tandy 1000"
#   an XT, 8-bit VGA: VMSET='Machine|machine = ibmxt;Video|gfxcard = oti037c'
#   an 8 MHz 8086 with VGA (the PS/2 Model 25/30's stand-in):
#     VMSET='Machine|machine = pc2086;Machine|cpu_family = 8086;
#       Machine|cpu_speed = 8000000;Machine|mem_size = 640;Video|gfxcard = internal;
#       Input devices|keyboard_type =;Floppy and CD-ROM drives|fdd_01_type = 525_2dd'
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
PROJ="$(dirname "$(dirname "$HERE")")"
OUT="$(realpath -m "${1:?usage: emu/dos/86box.sh OUT [SECS]}")"
SECS="${2:-300}"
R2R="$(realpath "${R2R:-$PROJ/build/dos-stats}")"
VM="${VM:-$HOME/Vintage/IBM 5150 PC}"
BOOT="${BOOT:-$HOME/Vintage/IBM 5160 PCXT/fn-dos21.img}"
PROG="${PROG:-TSEL}"
# (no joystick: 86Box would read the host's game controllers)
VMSET="Input devices|joystick_type = none;${VMSET:-}"
rm -rf "$OUT"
mkdir -p "$OUT/vm"

cp "$BOOT" "$OUT/boot.img"
mdel -i "$OUT/boot.img" ::CONFIG.SYS ::AUTOEXEC.BAT 2>/dev/null || true
printf '@ECHO OFF\r\n%s\r\n' "$PROG" > "$OUT/autoexec.bat"
mcopy -o -i "$OUT/boot.img" "$OUT/autoexec.bat" ::AUTOEXEC.BAT
for f in ticker tickerjr tickvga; do
    mcopy -o -i "$OUT/boot.img" "$R2R/$f.exe" "::$(echo $f | tr a-z A-Z).EXE"
done
mcopy -o -i "$OUT/boot.img" "$R2R/tsel.com" ::TSEL.COM

[ -d "$VM/nvr" ] && cp -a "$VM/nvr" "$OUT/vm/"
CFG="$VM/86box.cfg"; [ -f "$CFG" ] || CFG="$VM/86Box.cfg"
python3 -I - "$CFG" "$OUT/vm/86box.cfg" "$OUT/boot.img" "$VMSET" <<'PY'
import re, sys
sets = {}
for item in sys.argv[4].split(";"):
    if "|" in item:
        sec_, kv = item.split("|", 1)
        k, _, v = kv.partition("=")
        sets.setdefault(sec_.strip(), {})[k.strip()] = v.strip()
out, sec = [], ""
lines = open(sys.argv[1]).read().splitlines()
for i, line in enumerate(lines):
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
    if line.startswith(("fdd_01_fn", "fdd_0", "vid_renderer", "hdd_", "serial")) and \
            "history" not in line and "type" not in line:
        continue
    k = line.split("=")[0].strip()
    if not m and k in sets.get(sec, {}):
        v = sets[sec].pop(k)
        if not v:
            continue
        line = k + " = " + v
    out.append(line)
    if sec == "General" and m:
        out.append("vid_renderer = qt_software")
    if sec == "Floppy and CD-ROM drives" and m:
        out.append("fdd_01_fn = " + sys.argv[3])
    nxt = lines[i + 1] if i + 1 < len(lines) else "["
    if nxt.startswith("[") and sec in sets:
        out += [k2 + " = " + v2 for k2, v2 in sets.pop(sec).items() if v2]
for sec_, kv in sets.items():
    out += ["", "[" + sec_ + "]"] + [k2 + " = " + v2 for k2, v2 in kv.items() if v2]
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY

QT_QPA_PLATFORM=offscreen timeout -s KILL "$SECS" 86Box -N -P "$OUT/vm" > "$OUT/86box.log" 2>&1 || true
mtype -i "$OUT/boot.img" ::STATS.TXT > "$OUT/stats.txt" 2>/dev/null || echo "(no STATS.TXT)" > "$OUT/stats.txt"
cat "$OUT/stats.txt"
