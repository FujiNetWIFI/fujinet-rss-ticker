-- ticker.lua -- MAME harness for the PC ticker (emu/dos/run.sh).
--
-- Finds the program's DGROUP (DS, once its tk_hook bytes are there: DOS
-- loads it wherever there is room), then prints the 20 text rows every
-- TK_EVERY seconds in emu/ticker.lua's format, so emu/check_posts.py reads
-- it: each row's text (upper-cased) with a letter per character (T title, W the author or
-- time, B body; . blank) and its feed, from src/msdos/scr.c's shadows. Saves
-- MAME's picture at TK_SHOTS, presses ESC at TK_ESC, and fails when no row
-- comes in for TK_HANG seconds.
--
-- Environment:
--   TK_SYMS   "name=offset,..." DGROUP offsets (emu/dos/run.sh, from the map)
--   TK_OUT    where files go                    TK_SECS   seconds to run
--   TK_EVERY  a screen every N s                TK_SHOTS  "s,s,..." pictures
--   TK_ESC    the time to press ESC: the screen DOS shows is printed 5 s on
--   TK_HANG   seconds without a new row that count as a hang (0: off)
--   TK_BAUD   the null modem's speed code (MAME's RS232_BAUD_*), or -1

local cpu = manager.machine.devices[":maincpu"]
local mem = cpu.spaces["program"]
local out_dir = os.getenv("TK_OUT") or "."
local COLS, ROWS = 40, 20
local KIND = { [0] = "T", [1] = "W", [2] = "B", [3] = "." }
local FEEDS = { "bbc", "techcrunch", "reuters", "kottke", "nyt", "wired", "ft", "xkcd",
                "guardian", "verge", "bloomberg", "df", "aljazeera", "ars", "wsj",
                "stratechery", "npr", "hn", "lifehacker", "mittr", "csstricks" }

local sym = {}
for name, off in (os.getenv("TK_SYMS") or ""):gmatch("([%w_]+)=(%d+)") do sym[name] = tonumber(off) end
for _, n in ipairs({ "tk_hook", "tk_text", "tk_rowc", "tk_rowf", "tk_rows", "tk_feed",
                     "tk_chimes", "tk_ticks", "frame_count", "plat_mem" }) do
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

local ds = nil
local function a(name) return ds * 16 + sym[name] end
local function u8(name, k) return mem:read_u8(a(name) + (k or 0)) end
local function u16(name, k) return mem:read_u16(a(name) + (k or 0)) end

local function dump(tag)
  local f = u8("tk_feed")
  out("---- %s at %.2f s (rows %d, masthead %s)", tag, now(), u16("tk_rows"),
      FEEDS[f + 1] or "none")
  for r = 0, ROWS - 1 do
    local kind = u8("tk_rowc", r)
    local feed = u8("tk_rowf", r)
    local txt, col = {}, {}
    for x = 0, COLS - 1 do
      local ch = string.char(u8("tk_text", r * COLS + x))
      txt[#txt + 1] = ch
      col[#col + 1] = ch == " " and "." or (KIND[kind] or "?")
    end
    -- (upper case, as the other rigs' logs: emu/check_posts.py matches "RIG POST")
    out("%2d |%s| %s %s", r, table.concat(txt):upper(), table.concat(col), FEEDS[feed + 1] or "none")
  end
end

-- the text screen DOS shows (after ESC): mode 3's B800 or mode 7's B000
local function dump_text(tag)
  local mode = mem:read_u8(0x449)
  local base = mode == 7 and 0xB0000 or 0xB8000
  local cols = mem:read_u16(0x44A)
  out("---- %s at %.2f s: BIOS mode %d, %d columns", tag, now(), mode, cols)
  for r = 0, 24 do
    local t = {}
    for x = 0, cols - 1 do
      local c = mem:read_u8(base + (r * cols + x) * 2)
      t[#t + 1] = (c >= 32 and c < 127) and string.char(c) or " "
    end
    local s = table.concat(t):gsub("%s+$", "")
    if s ~= "" then out("%2d %s", r, s) end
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
local esc_field = nil
local stub_n, warm = nil, nil

local shots = {}
for t in (os.getenv("TK_SHOTS") or ""):gmatch("[%d.]+") do shots[#shots + 1] = tonumber(t) end
local secs = tonumber(os.getenv("TK_SECS") or "60")
local every = tonumber(os.getenv("TK_EVERY") or "0")
local hang = tonumber(os.getenv("TK_HANG") or "0")
local esc_at = tonumber(os.getenv("TK_ESC") or "")
local baud = tonumber(os.getenv("TK_BAUD") or "-1")
local next_every = every > 0 and every or nil
local next_shot, frames = 1, 0
local last_rows, last_move, started = nil, 0, false
local esc_state = 0
local snaps = io.open(out_dir .. "/snaps.txt", "w")

_G.__tk_sub = emu.add_machine_frame_notifier(function()
  frames = frames + 1
  local t = now()
  if frames == 1 and baud >= 0 then
    for tag, port in pairs(manager.machine.ioport.ports) do
      if tag:find("null_modem:RS232_[RT]XBAUD") then
        for _, field in pairs(port.fields) do field.user_value = baud end
      end
    end
  end
  if t >= secs then
    if ds then
      out("rows scrolled in: %d, ticks: %d, chime frames: %d", u16("tk_rows"),
          u16("tk_ticks"), u16("tk_chimes") * 15)
      if sym["_STACKLOW"] then
        local lo, n = u16("_STACKLOW"), 0
        while mem:read_u8(ds * 16 + lo + n) == 0xA5 do n = n + 1 end
        out("stack never used: %d bytes", n)
      end
    else
      fail("the ticker never started")
    end
    out("VERDICT %s: %d failure(s)", failures == 0 and "PASS" or "FAIL", failures)
    manager.machine:exit()
    return
  end
  if esc_state >= 1 then
    -- the stub's record, as soon as it changes (a warm start's POST may
    -- clear it)
    local n = mem:read_u8(0x4F3)
    if n ~= stub_n then
      out("%.3f s: INT F5h stub: device %02X, command %02X, aux1 %02X, calls %d", t,
          mem:read_u8(0x4F0), mem:read_u8(0x4F1), mem:read_u8(0x4F2), n)
      stub_n = n
    end
    local w = mem:read_u16(0x472)
    if w ~= warm then
      out("%.3f s: 0040:0072 (warm start) %04X, BIOS mode %d", t, w, mem:read_u8(0x449))
      warm = w
    end
    if esc_field and t >= esc_at + 0.2 then
      esc_field:set_value(0)
      esc_field = nil
    end
    if esc_state == 1 and t >= esc_at + 5 then
      dump_text("after ESC")
      esc_state = 2
    elseif esc_state == 2 and t >= esc_at + 90 then
      dump_text("ESC + 90 s")
      esc_state = 3
    end
    return
  end

  if ds == nil then
    local d = cpu.state["DS"].value
    local h = d * 16 + sym["tk_hook"]
    -- (and scr_init done: plat_mem[0] is our PSP)
    if mem:read_u8(h) == 0x3C and mem:read_u8(h + 1) == 0xC3 and
       mem:read_u8(h + 2) == 0x5A and mem:read_u8(h + 3) == 0xA5 and
       mem:read_u16(d * 16 + sym["plat_mem"]) ~= 0 and
       mem:read_u8(d * 16 + sym["tk_rowc"]) == 0xFF then
      ds = d
      out("DGROUP %04X at %.2f s; PSP %04X, end %04X, video %04X, free %04X paragraphs",
          ds, t, u16("plat_mem", 0), u16("plat_mem", 2), u16("plat_mem", 4), u16("plat_mem", 6))
    else
      return
    end
  end

  local rows = u16("tk_rows")
  if last_rows == nil or rows ~= last_rows then
    if last_rows ~= nil then started = true end
    last_rows, last_move = rows, t
  end
  if hang > 0 and started and t - last_move > hang then
    fail("no row scrolled in for %.0f s: hung?", t - last_move)
    dump("hang")
    last_move = t
  end

  if next_shot <= #shots and t >= shots[next_shot] then
    local tag = string.format("shot%02d", next_shot)
    dump(tag)
    manager.machine.video:snapshot()
    snaps:write(tag, "\n")
    snaps:flush()
    next_shot = next_shot + 1
  end
  if next_every and t >= next_every then
    dump("every")
    next_every = math.max(next_every + every, t + every / 2)
  end

  if esc_at and t >= esc_at then
    dump("before ESC")
    stub_n = mem:read_u8(0x4F3)
    warm = mem:read_u16(0x472)
    out("before ESC: INT F5h stub calls %d, 0040:0072 %04X", stub_n, warm)
    esc_field = esc_field or find_field("Esc")
    esc_field:set_value(1)
    esc_state = 1
  end
end)
