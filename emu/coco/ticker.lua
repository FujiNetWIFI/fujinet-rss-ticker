-- ticker.lua -- MAME harness for the CoCo ticker (emu/coco/run.sh).
--
-- Types the boot command, then prints the 32 x 16 VDG screen at $0400 every
-- TK_EVERY seconds in emu/ticker.lua's format, so emu/check_posts.py reads
-- it: each text row with a colour letter per character (T title, W the
-- author/time bar, B body, C an SG4 block) and its feed, from src/coco/scr.c's
-- shadows (on the screen a title and a body look the same), and the
-- masthead's feed. Saves the screen's bytes at TK_SHOTS (emu/coco/shot.py
-- draws them), presses BREAK, and fails when no row comes in for TK_HANG
-- seconds.
--
-- Environment:
--   TK_MAP    the link map (rss-ticker.sym)     TK_OUT   where files go
--   TK_SECS   seconds to run                     TK_EVERY a screen every N s
--   TK_SHOTS  "s,s,..." times for a screen + shotNN.scr
--   TK_BREAK  the time to press BREAK; 8 s later TK_BOOT is typed (HDB-DOS
--             runs nothing by itself: a real FujiNet CoCo's DWLOAD ROM boots
--             CONFIG), and the screen is printed 10, 20 and 30 s after BREAK
--   TK_HANG   seconds without a new row that count as a hang (0: off)
--   TK_BOOT   what to type at TK_TYPE_AT frames (default RUN"AUTOEXEC")

local space = manager.machine.devices[":maincpu"].spaces["program"]
local out_dir = os.getenv("TK_OUT") or "."
local SCREEN, COLS, ROWS, MAST = 0x0400, 32, 16, 4
local COLOURS = { [0] = "G", "Y", "B", "R", "W", "C", "M", "O" }
local KIND = { [0] = "T", [1] = "W", [2] = "B", [3] = "C" }
local FEEDS = { "bbc", "techcrunch", "reuters", "kottke", "nyt", "wired", "ft", "xkcd",
                "guardian", "verge", "bloomberg", "df", "aljazeera", "ars", "wsj",
                "stratechery", "npr", "hn", "lifehacker", "mittr", "csstricks" }

local sym = {}
for line in io.lines(os.getenv("TK_MAP")) do
  local name, addr = line:match("^Symbol: (%S+) %(.*%) = (%x+)$")
  if name and not sym[name] then sym[name] = tonumber(addr, 16) end
end
for _, n in ipairs({ "_tk_frames", "_tk_rows", "_tk_rowc", "_tk_rowf", "_cur_feed",
                     "_tk_chimes", "_tk_ticks", "_tk_break" }) do
  if not sym[n] then error("ticker.lua: no " .. n .. " in the map") end
end

local log = io.open(out_dir .. "/ticker.log", "w")
local failures = 0
local function out(fmt, ...)
  local s = string.format(fmt, ...)
  print(s)
  log:write(s, "\n")
  log:flush()
end
local function now() return manager.machine.time:as_double() end
local function fail(fmt, ...)
  failures = failures + 1
  if failures <= 20 then out("FAIL %.2f " .. fmt, now(), ...) end
end

-- one screen byte: a character and a colour letter
local function cell(b, kind)
  if b >= 0x80 then return "#", COLOURS[(b >> 4) & 7] end
  local c = b & 0x3F
  local ch = c < 0x20 and string.char(c + 0x40) or string.char(c)
  if ch == " " then return " ", "." end
  return ch, KIND[kind] or "?"
end

local function dump(tag)
  local f = space:read_u8(sym["_cur_feed"])
  out("---- %s at %.2f s (rows %d, masthead %s)", tag, now(),
      space:read_u16(sym["_tk_rows"]), FEEDS[f + 1] or "none")
  for r = MAST, ROWS - 1 do
    local k = r - MAST
    local kind = space:read_u8(sym["_tk_rowc"] + k)
    local feed = space:read_u8(sym["_tk_rowf"] + k)
    local txt, col = {}, {}
    for x = 0, COLS - 1 do
      local ch, c = cell(space:read_u8(SCREEN + r * COLS + x), kind)
      txt[#txt + 1] = ch
      col[#col + 1] = c
    end
    out("%2d |%s| %s %s", k, table.concat(txt), table.concat(col), FEEDS[feed + 1] or "none")
  end
end

-- the screen as BASIC or CONFIG leaves it: text only
local function dump_plain(tag)
  out("---- %s screen at %.2f s", tag, now())
  for r = 0, ROWS - 1 do
    local t = {}
    for x = 0, COLS - 1 do t[#t + 1] = (cell(space:read_u8(SCREEN + r * COLS + x), 0)) end
    out("%s", (table.concat(t):gsub("%s+$", "")))
  end
end

local function find_field(name)
  for _, port in pairs(manager.machine.ioport.ports) do
    for fname, field in pairs(port.fields) do
      if fname == name then return field end
    end
  end
  error("ticker.lua: no input " .. name)
end

local shots = {}
for t in (os.getenv("TK_SHOTS") or ""):gmatch("[%d.]+") do shots[#shots + 1] = tonumber(t) end
local secs = tonumber(os.getenv("TK_SECS") or "60")
local every = tonumber(os.getenv("TK_EVERY") or "0")
local hang = tonumber(os.getenv("TK_HANG") or "0")
local brk_at = tonumber(os.getenv("TK_BREAK") or "")
local type_at = tonumber(os.getenv("TK_TYPE_AT") or "90")
local boot = os.getenv("TK_BOOT") or 'RUN"AUTOEXEC"'
local next_every = every > 0 and every or nil
local next_shot, frames = 1, 0
local last_rows, last_move, started = nil, 0, false
local brk_state, brk_field, brk_booted = 0, nil, false

_G.__tk_sub = emu.add_machine_frame_notifier(function()
  frames = frames + 1
  local t = now()
  if frames == type_at then manager.machine.natkeyboard:post(boot .. "\n") end

  local rows = space:read_u16(sym["_tk_rows"])
  if last_rows == nil or rows ~= last_rows then
    if last_rows ~= nil then started = true end
    last_rows, last_move = rows, t
  end
  if hang > 0 and started and brk_state == 0 and t - last_move > hang then
    fail("no row scrolled in for %.0f s: hung?", t - last_move)
    dump("hang")
    last_move = t
  end

  if next_shot <= #shots and t >= shots[next_shot] then
    local tag = string.format("shot%02d", next_shot)
    dump(tag)
    -- the screen's bytes, for emu/coco/shot.py (MAME's own picture has no
    -- text: its charset ROMs are blank)
    local f = io.open(out_dir .. "/" .. tag .. ".scr", "wb")
    for a = SCREEN, SCREEN + ROWS * COLS - 1 do f:write(string.char(space:read_u8(a))) end
    f:close()
    next_shot = next_shot + 1
  end
  if next_every and t >= next_every then
    if brk_state == 0 then dump("every") end
    next_every = next_every + every
  end

  if brk_at and brk_state == 0 and t >= brk_at then
    dump("before BREAK")
    brk_field = brk_field or find_field("BREAK")
    brk_field:set_value(1)
    brk_state = 1
  elseif brk_state == 1 and t >= brk_at + 0.2 then
    brk_field:set_value(0)
    brk_state = 2
  elseif brk_state >= 2 and brk_state <= 4 and t >= brk_at + 10 * (brk_state - 1) then
    dump_plain(string.format("CONFIG +%ds", 10 * (brk_state - 1)))
    brk_state = brk_state + 1
  end
  -- after the cold start, boot CONFIG's disk as a DWLOAD ROM or a user would
  if brk_state >= 2 and not brk_booted and t >= brk_at + 8 then
    manager.machine.natkeyboard:post(boot .. "\n")
    brk_booted = true
  end

  if t >= secs then
    out("rows scrolled in: %d, ticks: %d, chime frames: %d", rows,
        space:read_u16(sym["_tk_ticks"]), space:read_u8(sym["_tk_chimes"]) * 15)
    out("VERDICT %s: %d failure(s)", failures == 0 and "PASS" or "FAIL", failures)
    manager.machine:exit()
  end
end)
