#!/usr/bin/env python3
"""sim.py -- the Apple II ticker in MAME, offline (no FujiNet: a
TICKER_FAKE_DATA or TICKER_SELFTEST build). From fujinet-fujibarrage's
tools/a2sim.

  emu/apple2/sim.py OUT [DISK]

Boots DISK (default r2r/apple2/rss-ticker.po) in MAME, with no window and as
fast as it goes, for SECS emulated seconds, and every EVERY frames dumps main
RAM $0000-$BFFF to OUT/dump/f<frame>.ram (once scr.c's tk_upd is even: no
row or character half drawn). emu/apple2/screen.py then makes OUT/ticker.log
(emu/check_posts.py's format) and pictures.

  MACHINE   apple2ee (default, an enhanced //e), apple2e, apple2c, apple2p
            (a II+)
  NOMOCK=1  no Mockingboard in slot 4 (apple2ee has one by default: the
            clock then counts its timer, not the VBL flag)
  SECS      emulated seconds (default 120)
  EVERY     frames between dumps (default 300)
  KEYS      a file of lines "SECONDS TEXT" (\\e is ESC), typed then
  WAV=1     the sound, to OUT/sound.wav
  REAL=1    in real time (throttled)

Prints the clock's mode and frame_count against MAME's frames at the end.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(os.path.dirname(HERE))
MAME = os.environ.get("MAME", os.path.expanduser("~/Workspace/mame"))


def symbols(mapfile):
    syms = {}
    text = open(mapfile).read()
    part = text.split("Exports list by name:")[1].split("Exports list by value:")[0]
    for name, addr in re.findall(r"(\S+)\s+([0-9A-F]{6})\s+\S+", part):
        syms[name] = int(addr, 16)
    return syms


def main():
    out = os.path.abspath(sys.argv[1])
    disk = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else
                           os.path.join(PROJ, "r2r/apple2/rss-ticker.po"))
    mapfile = os.path.splitext(disk)[0] + ".map"
    syms = symbols(mapfile)
    secs = float(os.environ.get("SECS", 120))
    every = int(os.environ.get("EVERY", 300))
    os.makedirs(os.path.join(out, "dump"), exist_ok=True)
    for f in os.listdir(os.path.join(out, "dump")):
        os.remove(os.path.join(out, "dump", f))

    keys = []
    if os.environ.get("KEYS"):
        for line in open(os.environ["KEYS"]):
            line = line.rstrip("\n")
            if not line.strip():
                continue
            t, _, text = line.partition(" ")
            text = text.replace("\\e", "\x1b").replace("\\n", "\r")
            keys.append((round(float(t) * 60), text))
    keylua = ",".join('{%d, "%s"}' % (f, "".join("\\%d" % ord(c) for c in s)) for f, s in keys)

    lua = """
local out = "%s"
local upd = %d
local fc = %d
local mode = %d
local every = %d
local last = %d
local keys = {%s}
local ki = 1
local mem = manager.machine.devices[":maincpu"].spaces["program"]
local frames = 0
local due = every
_G.TKSIM = emu.add_machine_frame_notifier(function()
  frames = frames + 1
  while ki <= #keys and frames >= keys[ki][1] do
    manager.machine.natkeyboard:post(keys[ki][2])
    print(string.format("KEY at frame %%d", frames))
    ki = ki + 1
  end
  if frames >= due and (mem:read_u8(upd) %% 2) == 0 then
    local f = io.open(string.format("%%s/dump/f%%06d.ram", out, frames), "wb")
    f:write(mem:read_range(0x0000, 0xBFFF, 8))
    f:close()
    due = frames + every
  end
  if frames >= last then
    print(string.format("END mame frames %%d, frame_count %%d, clock mode %%d",
      frames, mem:read_u16(fc), mem:read_u8(mode)))
    manager.machine:exit()
  end
end)
""" % (out, syms["_tk_upd"], syms["_frame_count"], syms["_clk_mode"], every,
       round(secs * 60), keylua)
    luafile = os.path.join(out, "sim.lua")
    open(luafile, "w").write(lua)
    machine = os.environ.get("MACHINE", "apple2ee")
    cmd = ["./mame", machine, "-rompath", "roms", "-flop1", disk,
           "-video", "none", "-sound", "none", "-autoboot_script", luafile, "-skip_gameinfo"]
    if not os.environ.get("REAL"):
        cmd.append("-nothrottle")
    if os.environ.get("NOMOCK"):
        cmd[2:2] = ["-sl4", ""]
    if os.environ.get("WAV"):
        k = cmd.index("-sound")
        cmd[k + 1] = "auto"
        cmd += ["-wavwrite", os.path.join(out, "sound.wav")]
    r = subprocess.run(cmd, cwd=MAME, capture_output=True, text=True, timeout=3600)
    for line in r.stdout.splitlines():
        if line.startswith(("END", "KEY")):
            print(line)
    if r.returncode:
        print(r.stdout[-2000:], r.stderr[-2000:])
    subprocess.run([sys.executable, "-I", os.path.join(HERE, "screen.py"), out, mapfile],
                   check=True)


if __name__ == "__main__":
    main()
