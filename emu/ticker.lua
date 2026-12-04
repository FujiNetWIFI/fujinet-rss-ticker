-- ticker.lua -- MAME a5200 harness for the RSS ticker (emu/run.sh).
--
-- Prints the 19 visible rows (read through the display list's LMS pointers,
-- so what ANTIC shows) with a colour letter per character and the feed
-- whose colours the row has, and the masthead's feed; saves snapshots; and
-- fails on:
--   - a VSCROL or display-list write outside vertical blank,
--   - a write into the masthead buffer on screen,
--   - a write into the cart window,
--   - no row scrolled in for TK_HANG seconds (a hang).
-- It can press * and then show what CONFIG put on the screen.
--
-- Environment:
--   TK_MAP     the ld65 map (symbols)          TK_OUT   where files go
--   TK_SHOTS   "s,s,..." times for a dump + snapshot
--   TK_STAR    the time to press *             TK_SECS  when to stop
--   TK_HANG    seconds without a new row that count as a hang (default 0: off)
--   TK_EVERY   print the screen every so many seconds (default 0: off)
--   TK_PEEK    "symbol:bytes,..." printed in hex with each dump

local space = manager.machine.devices[":maincpu"].spaces["program"]
local cpu = manager.machine.devices[":maincpu"]
local screen = manager.machine.screens[":screen"]
local out_dir = os.getenv("TK_OUT") or "."

local sym = {}
for line in io.lines(os.getenv("TK_MAP")) do
  for name, addr in line:gmatch("(%S+)%s+(%x%x%x%x%x%x)%s+%u+") do
    sym[name] = tonumber(addr, 16)
  end
end
for _, n in ipairs({ "_scr_top", "_frames", "_cur_col", "_scroll_req", "_ring_pal",
                     "_mast_shown", "_pend_f" }) do
  if not sym[n] then error("ticker.lua: no " .. n .. " in the map") end
end

local DLRAM, REGION, ROWS, COLS, RING_ROWS = 0x2F90, 46, 19, 20, 20
local MAST_A, MAST_B, MAST_BYTES = 0x3000, 0x3640, 1600
local FEEDS = { "bbc", "techcrunch", "reuters", "kottke", "nyt", "wired", "ft", "xkcd",
                "guardian", "verge", "bloomberg", "df", "aljazeera", "ars", "wsj",
                "stratechery", "npr", "hn", "lifehacker", "mittr", "csstricks" }
local shown_feed = -1           -- the masthead's feed, as the VBI last flipped
local failures = 0
local log = io.open(out_dir .. "/ticker.log", "w")

local function out(fmt, ...)
  local s = string.format(fmt, ...)
  print(s)
  log:write(s, "\n")
  log:flush()
end

local function now() return manager.machine.time:as_double() end
local function pc() return cpu.state["PC"].value end

local function fail(fmt, ...)
  failures = failures + 1
  if failures <= 20 then out("FAIL %.2f " .. fmt, now(), ...) end
end

-- ---------------------------------------------------------------- the screen
local CLR = { [0] = "T", "W", "B", "C" }

local function row_addr(k)
  local o = DLRAM + REGION + k * 3
  return space:read_u8(o + 1) | (space:read_u8(o + 2) << 8)
end

local function dump(tag)
  local top = space:read_u8(sym["_scr_top"])
  out("---- %s at %.2f s (scr_top %d, cur_col %d, masthead %s)", tag, now(),
      top, space:read_u8(sym["_cur_col"]), FEEDS[shown_feed + 1] or "?")
  for k = 0, ROWS - 1 do
    local a = row_addr(k)
    local txt, col = {}, {}
    for x = 0, COLS - 1 do
      local b = space:read_u8(a + x)
      local g = b & 0x3F
      if b == 0xFC then
        txt[#txt + 1] = "#"
        col[#col + 1] = "C"
      elseif g == 0 then
        txt[#txt + 1] = " "
        col[#col + 1] = "."
      else
        txt[#txt + 1] = string.char(g + 32)
        col[#col + 1] = CLR[b >> 6]
      end
    end
    local pal = space:read_u8(sym["_ring_pal"] + (top + k) % RING_ROWS)
    out("%2d |%s| %s %s", k, table.concat(txt), table.concat(col), FEEDS[pal + 1] or "?")
  end
  for name, n in (os.getenv("TK_PEEK") or ""):gmatch("([%w_]+):(%d+)") do
    local a, hex = sym[name], {}
    if a then
      for i = 0, tonumber(n) - 1 do hex[#hex + 1] = string.format("%02X", space:read_u8(a + i)) end
      out("   %s = %s", name, table.concat(hex, " "))
    end
  end
end

-- CONFIG's 40 x 24 mode-2 screen at $3C00, as text.
local function dump_config()
  out("---- CONFIG screen at %.2f s", now())
  for y = 0, 23 do
    local s = {}
    for x = 0, 39 do
      local c = space:read_u8(0x3C00 + y * 40 + x) & 0x7F
      if c < 0x40 then c = c + 0x20 elseif c < 0x60 then c = 0x20 end
      s[#s + 1] = string.char(c)
    end
    out("%s", (table.concat(s):gsub("%s+$", "")))
  end
end

local function snap(tag)
  screen:snapshot(string.format("%s/%s.png", out_dir, tag))
end

-- ---------------------------------------------------------------- guards
-- Inside a tap, never touch the bus (it crashes this MAME): the beam's
-- place comes from the time to the next vblank. Up to ~22 lines after
-- vblank starts (scanline 8) the next one is >= 15 ms away.
local armed = false
local function in_vblank()
  return screen:time_until_vblank_start():as_double() * 1000 >= 15.0
end
local taps = {}
taps[#taps + 1] = space:install_write_tap(0xD405, 0xD405, "vscrol", function(offset, data, mask)
  if armed and not in_vblank() then
    fail("VSCROL = %d outside vblank (PC $%04X)", data, pc())
  end
end)
-- the masthead buffers: the VBI flips _mast_shown; main unpacks into the
-- other one only
local mast_shown, pend = 0, 0
taps[#taps + 1] = space:install_write_tap(sym["_pend_f"], sym["_pend_f"], "pend", function(offset, data, mask)
  pend = data
end)
taps[#taps + 1] = space:install_write_tap(sym["_mast_shown"], sym["_mast_shown"], "shown", function(offset, data, mask)
  mast_shown = data
  shown_feed = pend
  if armed and not in_vblank() then
    fail("masthead flipped outside vblank (PC $%04X)", pc())
  end
end)
taps[#taps + 1] = space:install_write_tap(MAST_A, MAST_B + MAST_BYTES - 1, "mast", function(offset, data, mask)
  local buf = offset >= MAST_B and 1 or 0
  if armed and buf == mast_shown then
    fail("write $%02X to the masthead on screen at $%04X (PC $%04X)", data, offset, pc())
  end
end)
taps[#taps + 1] = space:install_write_tap(DLRAM, 0x2FFF, "dlist", function(offset, data, mask)
  if armed and not in_vblank() then
    fail("display list $%04X = $%02X outside vblank (PC $%04X)", offset, data, pc())
  end
end)
taps[#taps + 1] = space:install_write_tap(0x4000, 0xAFFF, "rom", function(offset, data, mask)
  fail("write $%02X to cart $%04X (PC $%04X)", data, offset, pc())
end)
-- POKEY: count the ticks (AUDC1 on) and chimes (AUDC2 on)
local ticks, chime_frames = 0, 0
taps[#taps + 1] = space:install_write_tap(0xE801, 0xE801, "audc1", function(offset, data, mask)
  if data ~= 0 then ticks = ticks + 1 end
end)
taps[#taps + 1] = space:install_write_tap(0xE803, 0xE803, "audc2", function(offset, data, mask)
  if data ~= 0 then chime_frames = chime_frames + 1 end
end)
_G.__tk_taps = taps

-- ---------------------------------------------------------------- the run
local shots = {}
for t in (os.getenv("TK_SHOTS") or ""):gmatch("[%d.]+") do shots[#shots + 1] = tonumber(t) end
local star_at = tonumber(os.getenv("TK_STAR") or "")
local secs = tonumber(os.getenv("TK_SECS") or "30")
local hang = tonumber(os.getenv("TK_HANG") or "0")
local every = tonumber(os.getenv("TK_EVERY") or "0")
local next_every = every > 0 and every or nil
local star_state = 0
local last_top, last_move = nil, 0
local rows_in = 0
local next_shot = 1
local last_second, last_ticks, last_chime = 0, 0, 0

local function field(port, name)
  local p = manager.machine.ioport.ports[port]
  local f = p and p.fields[name]
  if not f then error("ticker.lua: no input " .. port .. " / " .. name) end
  return f
end

_G.__tk_sub = emu.add_machine_frame_notifier(function()
  local t = now()
  if not armed and t >= 1.0 and star_state == 0 then armed = true end

  local top = space:read_u8(sym["_scr_top"])
  if last_top == nil or top ~= last_top then
    if last_top ~= nil then rows_in = rows_in + 1 end
    last_top, last_move = top, t
  end
  if hang > 0 and (star_state == 0) and t - last_move > hang then
    fail("no row scrolled in for %.0f s: hung?", t - last_move)
    dump("hang")
    snap("hang")
    last_move = t
  end

  if math.floor(t) > last_second then
    last_second = math.floor(t)
    if ticks ~= last_ticks or chime_frames ~= last_chime then
      log:write(string.format("sound %d s: ticks %d chime frames %d\n", last_second,
                              ticks - last_ticks, chime_frames - last_chime))
      last_ticks, last_chime = ticks, chime_frames
    end
  end

  if next_shot <= #shots and t >= shots[next_shot] then
    local tag = string.format("shot%02d", next_shot)
    dump(tag)
    snap(tag)
    next_shot = next_shot + 1
  end
  if next_every and t >= next_every then
    dump("every")
    next_every = next_every + every
  end

  if star_at and star_state == 0 and t >= star_at then
    dump("before *")
    field(":keypad.0", "[*]"):set_value(1)
    star_state = 1
    armed = false       -- the hand-over clears RAM, display list and all
  elseif star_state == 1 and t >= star_at + 0.1 then
    field(":keypad.0", "[*]"):set_value(0)
    star_state = 2
  elseif star_state == 2 and t >= star_at + 6 then
    dump_config()
    snap("config")
    star_state = 3
  end

  if t >= secs then
    out("rows scrolled in: %d, ticks: %d, chime frames: %d", rows_in, ticks, chime_frames)
    out("VERDICT %s: %d failure(s)", failures == 0 and "PASS" or "FAIL", failures)
    manager.machine:exit()
  end
end)
