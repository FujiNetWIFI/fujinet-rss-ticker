# RSS ticker

The newest posts from 21 news, tech and other feeds, typed out as a ticker
on an Atari 5200 with a FujiNet cart, an Atari 400/800/XL/XE (48K), a
TRS-80 Color Computer 1, 2 or 3, a Coleco Adam, an IBM PC or compatible
(CGA, PCjr or Tandy 1000, VGA or MCGA), or an Apple II+, //e, //c or IIgs,
with a FujiNet. It is built on
fujinet-atariage-ticker, with the same look and
behaviour.

![The ticker on the Atari 5200](docs/ticker.png)

*The Atari 5200, in MAME.*

![The ticker on the Atari 800](docs/ticker-800.png)

*The Atari 800, in atari800, on the live feeds.*

![The ticker on the CoCo](docs/ticker-coco.png)

*The CoCo, in MAME, on the live feeds: drawn from its screen memory in the
MC6847's own characters.*

![The ticker on the Adam](docs/ticker-adam.png)

*The Adam, in adamcore (FujiNet Go Adam's core).*

![The ticker on a PC with CGA](docs/ticker-msdos-cga.png)

*A PC with CGA (TICKER.EXE), in MAME, on the live feeds: the whole screen in
Reuters' palette.*

![The ticker on a PCjr](docs/ticker-msdos-jr.png)

*A PCjr (TICKERJR.EXE), in MAME.*

![The ticker on a PC with VGA](docs/ticker-msdos-vga.png)

*A PC with VGA (TICKVGA.EXE), in MAME.*

![The ticker on an Apple II](docs/ticker-apple2.png)

*An Apple //e, in AppleWin's core (FujiNet Go Apple II's) as a composite
monitor shows it, on the live feeds: HGR, the headline and byline in
artifact colour, the body in white.*

## What it does

It visits the feeds in turn, one about every 20 s, so it gets round all 21 in
about 7 minutes plus the time spent typing.

On a feed's first visit it shows the feed's 3 newest posts. On later visits it
shows any posts dated after the newest one it saw last time, at most 4, oldest
first. New posts are found by date, not by position, because BBC, the Guardian
and Google News don't list their newest post first. A story that a feed
re-dates when it updates it isn't shown twice.

Each post comes with its source's masthead, a soft two-note chime, and three
parts:
- the title, up to 3 rows;
- the author, or the post's time (e.g. `16:00 UTC`) when the feed names no
  author;
- up to 140 characters of the post.

The masthead is the source's logo on its brand colours: 40 lines of ANTIC mode
E. A post's rows keep their source's colours as they scroll up under the next
masthead.

Each row scrolls up smoothly, one scanline a frame. It is then typed at 300
baud (30 characters a second; 25 on a PAL machine), with a quiet tick per
character. A block cursor blinks between posts. `*` on the 5200's keypad,
ESC on the 800, BREAK on the CoCo, or ESCAPE on the Adam goes back to CONFIG.
On the PC, ESC goes back to CONFIG through the FujiNet ISA card's ROM; with a
serial FujiNet (FUJINET.SYS) it goes back to DOS.

### The feeds

The feeds are listed in rotation order. The Google News ones are spread out,
because Google News refuses requests that come close together.

| Feed | Format | Notes |
|---|---|---|
| BBC News, TechCrunch | RSS | |
| Reuters | RSS via Google News | the title's " - Reuters" is cut; no snippet |
| Kottke | Atom | |
| The New York Times, Wired, Financial Times | RSS | |
| xkcd | RSS | the snippet is the comic's alt text |
| The Guardian | RSS | |
| The Verge | Atom | |
| Bloomberg | RSS via Google News | |
| Daring Fireball | Atom | |
| Al Jazeera, Ars Technica | RSS | |
| The Wall Street Journal | RSS via Google News | WSJ's own feeds stopped in Jan 2025 |
| Stratechery, NPR | RSS | |
| Hacker News | RSS | the snippet is the story's site |
| Lifehacker | RSS via Google News | its own feed is 3.4 MB, over the FujiNet's 512 KB limit |
| MIT Technology Review, CSS-Tricks | RSS | |

`tools/feeds.py` holds the list. Change it and rebuild.

### Errors

An error is typed once, as a row in the source's colours. That feed then sits
out 1, 2, 4 and at most 8 rounds.

| Row | Means |
|---|---|
| `<FEED> BLOCKED (ERR 212)` | HTTP 401-403, e.g. Cloudflare's challenge |
| `<FEED> REFUSED (ERR 214)` | another 4xx, e.g. 429 (too many requests) |
| `<FEED> IS DOWN (ERR 215)` | 5xx |
| `<FEED> UNREADABLE (ERR n)` | a 200 that isn't a feed |
| `NO CONNECTION TO <FEED> (ERR n)` | no network, DNS, TLS... (said once while it lasts) |
| `FUJINET HAS NO XML PARSER: UPDATE IT` | firmware older than 2026-09-16 (#1557) |

## Status

As of 2026-12-04 it has run only in emulation, not on real hardware.

The 5200, in MAME:
- one live rotation of all 21 feeds through fujinet-pc;
- 900 emulated seconds against fakefeed, with every added post shown once;
- error, long-body, sound and `*` runs.

The 800, in atari800 (`emu/atari`) over NetSIO:
- one live rotation of all 21 feeds through fujinet-pc ATARI;
- canned posts, NTSC and PAL, with display timing checked from the chips'
  write log;
- 15 minutes against fakefeed, with every added post shown once;
- error, long-body and ESC-to-CONFIG runs.

The CoCo, in MAME (`emu/coco`) over DriveWire (the Becker port):
- one live rotation of all 21 feeds through fujinet-pc COCO;
- a CoCo 1/2 and a CoCo 3 on canned posts;
- 15 minutes against fakefeed, with every added post shown once;
- error, long-body, BREAK-to-CONFIG and sound (WAV) runs;
- the self-test build: 0 BAD.

The Adam, in adamcore (`emu/adam`) over AdamNet-over-IP:
- one live rotation of all 21 feeds through fujinet-pc ADAM (firmware master);
- canned posts;
- 25 minutes against fakefeed (5 s visits, so later visits come round), with
  every added post shown once;
- error, long-body, sound (WAV), booted-from-CONFIG and ESCAPE-to-CONFIG runs;
- every RAM and VRAM dump checked: the screen shows what the shadow holds;
- the self-test build: 0 BAD.

The PC, in MAME (`emu/dos`) with FUJINET.SYS on COM1, through fujinet-pc
RS232:
- one live rotation of all 21 feeds (CGA). TechCrunch (403) and the
  Guardian (406) refused this host that day, curl too, so their error rows
  were typed; every other feed was shown;
- CGA (the 5150) and VGA: 15 and 10 minutes against fakefeed, with every
  added post shown once (bar one each, added in the run's last second); the
  PCjr (128K, 9600 baud): 25 minutes, 85 of 86, none twice;
- error and long-body runs (CGA);
- TSEL picks each machine's program, and TICKVGA or TICKERJR typed on a
  CGA hands over to TICKER; TICKER runs on a VGA too (the palette
  registers' path);
- ESC: back to DOS's prompt in DOS's own mode; with a stand-in for the ISA
  card's ROM (`emu/dos/romstub.asm`), the FujiNet is told to boot CONFIG
  (command D6h, CONFIG) and the PC warm-starts;
- sound (WAV): a tick a character, the chime's 880 and 1320 Hz, silence
  while idle;
- MCGA: DOSBox-X's, which TSEL takes to TICKVGA (looked at by eye);
- speed in 86Box (below).

The Apple II, in AppleWin's core with an in-process FujiNet on SmartPort
(`emu/apple2/run.sh`), and in MAME (`emu/apple2/sim.py`):
- one live rotation of all 21 feeds (an enhanced //e). TechCrunch (403) and
  the Guardian (406) refused this host, as they did the PC's, so their error
  rows were typed; every other feed was shown;
- 25 minutes against fakefeed (5 s visits), with every added post shown
  once (62 of 62);
- error and long-body runs: each error typed once though asked three times;
  9K bodies close the feed, which opens again and finds the next post by
  key;
- ESC: the FujiNet boots CONFIG, whose host list comes up;
- canned posts in MAME on an enhanced //e (with and without a
  Mockingboard), a //c and a II+, each on its own clock; the self-test
  build: 0 BAD; sound (WAV): a click a character, the chime's 888 and
  1300 Hz, silence while idle;
- the stacks: the C stack went 77 bytes deep of its 256, the 6502's under
  128.

## Building

```
make atari5200       # r2r/atari5200/rss-ticker.bin: a 32K cart image (load it as .a52)
defoogi make atari   # r2r/atari/rss-ticker.com (an XEX) and rss-ticker.atr (boots with picoboot)
defoogi make coco    # r2r/coco/rss-ticker.dsk: TICKER.BIN and AUTOEXEC.BAS
defoogi make adam    # r2r/adam/rss-ticker.ddp
defoogi make msdos   # r2r/msdos/rss-ticker.img: TICKER.EXE, TICKERJR.EXE, TICKVGA.EXE, TSEL.COM
defoogi make apple2  # r2r/apple2/rss-ticker.po: ProDOS, TICKER.SYSTEM and TICKER
make test            # fold, date and pick on the host, over every saved feed; the PC's LZ
make mast            # regenerate the mastheads (Pillow, rsvg-convert; XRoar's source for the CoCo preview)
```

The 5200 builds on the host. It needs:
- cc65;
- `~/Workspace/fnlib-5200` (fujinet-lib-experimental, branch add-atari5200),
  which has the 5200 bus, the crt0 that skips the BIOS title, and the keypad;
- `mekkogx/`, vendored from fk-5200, which has the atari5200 platform.

The 800, the CoCo, the Adam, the PC and the Apple II build in defoogi,
which has mekkogx's `atr`, CMOC, decb, z88dk, Open Watcom, mtools and
AppleCommander. Their
fujinet-lib is release 5.1.1, downloaded into `_cache`.

`src/gen/feeds.c` (the feed table) is written again on every build. The
mastheads (`src/atari/gen/mast.s`, `src/coco/gen/mast.c`,
`src/adam/gen/mast.c`, `src/msdos/*/gen/mast.c`, `src/apple2/gen/mast.c`)
are checked in, so a
build doesn't need Pillow.

Test builds take `TICKER_DEFS`. Delete `build/` between variants:

```
make atari5200 TICKER_DEFS='-DTICKER_FAKE_DATA -DVISIT_SECS=5'   # canned posts, no FujiNet
make atari5200 TICKER_DEFS='-DTICKER_PROBE'                      # open every feed once, report
make atari5200 FEED_BASE=http://127.0.0.1:8099/                  # the rig's fakefeed
defoogi make atari FEED_BASE=http://127.0.0.1:8099/               # (the same for the 800)
```

### The two Ataris

They share `src/atari`, as fujinet-fujiblast's two do: the same ANTIC, GTIA
and POKEY at other addresses (`src/atari/screen.inc`, `.ifdef
__ATARI5200__`).

The 5200's image is byte-identical to the one built before the 800 came in.
That makes `cmp` the check for any change to the shared files.

On the 800:
- **The graphics** sit at $AE00-$BFFF. A first load chunk (`src/atari/start.s`)
  switches BASIC off on an XL/XE and checks for 48K and no cartridge. It also
  puts MEMTOP under the graphics, so cc65's stack ends there.
- **The VBI** is the immediate one, so it scrolls, blinks and chimes through
  SIO too. It leaves with CRITIC set, so the OS's stage 2 never runs: run late,
  that rewrites ANTIC's display list pointer mid-screen. The VBI writes the
  top colours itself.
- **SIO is slow.** Every query is a 256-byte frame at 19,200 baud: about
  270 ms a date in the rig. A visit to a feed that lists its newest first
  (`sorted` in `tools/feeds.py`) stops reading dates after three old ones
  (`SCAN_STOP`); the 5200 reads them all, fast.
- **ESC** sets the FujiNet's boot mode to CONFIG and cold-starts. It doesn't
  use `fuji_set_boot_config(1)`: the firmware (2026-12) ignores "on" there,
  and the cold start boots the ticker again.
- **PAL** machines type at 25 characters a second, and waits are counted in
  their 50 frames. The colours are tuned for NTSC, so PAL hues shift a
  little.

### The CoCo

The CoCo version runs on the screen a CoCo boots with: the VDG's 32 × 16
text, at $0400. One program covers the CoCo 1, 2 and 3.

```
rows 0-3   the masthead: SG4 semigraphics, 64 × 8 blocks in the VDG's 8 colours
rows 4-15  the posts, 32 columns: the title, the author or time as an inverse
           bar, the body, then a divider: a line in the feed's colour, with
           a block cursor in that colour blinking at its left
```

- **Colour:** VDG text is dark on green or inverse, nothing else. Colour
  comes from SG4 blocks only: the masthead, the dividers and the cursor.
- **Scrolling:** the VDG can't fine-scroll, so a new row moves the text up a
  whole row.
- **Mastheads:** `tools/cocomast.py` builds each logo by hand on a 64 × 8
  grid. It uses two pixel fonts, blocks with letters cut out of them (BBC's
  blocks, Wired's alternating boxes, NPR's), and small icons. An SG4 cell
  holds one colour, which the tool checks. A feed's accent colour is never
  green: the text rows are green, so a green cursor or divider would vanish.
  All 21 are under [Mastheads](#mastheads).
- **Sound:** the 6-bit DAC. A click a character, and the two-note chime from
  timed loops. Every write keeps $FF20's bit 1, the bit-banger's RS-232 out,
  which DriveWire uses.
- **Starting it:** AUTOEXEC.BAS is `10 RUNM"TICKER"`. The program loads at
  $0E00, over the BASIC program that loads it: `LOADM"TICKER":EXEC` gives
  `?SN ERROR`, because the rest of the line is gone by then.
- **Quitting:** BREAK sets the FujiNet to boot CONFIG and cold-starts.
- **CMOC:** a byte times a small constant gives a byte, with no warning: the
  minutes in `date.c` came out wrong until `W16()` widened them. A
  `TICKER_SELFTEST` build types the portable code's fixed cases as OK or BAD
  on the target, which catches this kind of thing.

### The Adam

The Adam's version draws the whole screen in Graphics II on the TMS9918A:

```
rows 0-4   the masthead: 256 x 40 pixels from the same logos as the Ataris',
           two colours to each 8-pixel run
rows 5-23  the posts, 32 columns, each row in its feed's colours (the
           Ataris' looks: bg, title, author or time, body, cursor), kept as
           it scrolls up
```

- **Font:** the Namco arcade font that the other Adam FujiNet games use
  (fujinet-5cardstud's), which has capitals only. Its lower case is drawn to
  match, after the NES promo's: x-height on rows 2-6, descenders on rows 6-7.
  `tools/adamfont.py` holds both and writes `src/adam/gen/font.c`.
- **Scrolling:** the TMS can't fine-scroll, so a new row moves the text up a
  whole row, at once. Graphics II gives each third of the screen its own 256
  characters, so `src/adam/scr.c` keeps a cache per third of the (letter,
  colour) pairs on show, each made once in a free slot and shared. A new
  row is written into the name table that isn't shown, and shown at the next
  frame; rows that move into another third get that third's slots first, in
  slots nothing shows. No row is redrawn on screen.
- **The frame clock** is the VDP's interrupt, the Z80's NMI
  (`src/adam/vdp.asm`). It also blinks the cursor and plays the sound, so
  both go on while EOS waits on AdamNet. The VDP's writers lock it out, as
  fujinet-fujiblast's do. Booted from CONFIG, the VDP's interrupt line can
  already be down; start-up reads the VDP's status first, or the clock
  never ticks.
- **Sound:** the SN76489. A tick is half a millisecond of white noise; the
  chime is two notes that fade.
- **Quitting:** ESCAPE sets the FujiNet to boot CONFIG and starts EOS over
  (`eos_init`), as CONFIG does to boot a disk. A jump to 0 in the
  SmartWriter ROM hung in adamcore.
- **z88dk's sccz80**, as the 5.1.1 Adam lib and eos.lib are built with it.
  It warns that `++s >= 255` is always false on a `uint8_t`, and it can't
  take `sizeof` a struct member. The self-test build gives 0 BAD.

### The PC (MS-DOS)

One 360K disk holds three programs, built from `src/msdos` with Open
Watcom (small model, 8086 instructions). Its `AUTOEXEC.BAT` runs
`TSEL.COM` (`tools/dos/tsel.asm`), which types the right one at DOS's
prompt:

| Program | Machine | Screen | Sound |
|---|---|---|---|
| `TICKER.EXE` | CGA (and EGA) | mode 4, 320 x 200, 4 colours | the speaker |
| `TICKERJR.EXE` | PCjr (128K), Tandy 1000 | mode 9, 320 x 200, 16 colours | the SN76496 |
| `TICKVGA.EXE` | VGA, MCGA | mode 13h, 320 x 200, 256 colours | the speaker |

A program typed on a machine it can't use hands over to `TICKER`, which
runs on all of them. The disk isn't bootable: it is run from DOS with the
FujiNet's driver, as the FujiNet's DOS games are.

```
lines 0-39    the masthead, 320 x 40, from the same logos as the others'
lines 40-199  the posts: 20 rows of 40 columns, each row in its feed's
              colours, kept as it scrolls up
```

- **Colours:**
  - **CGA**'s four colours are each feed's own: its background (any of the
    16) and one of the four palettes, which `tools/dosmast.py` picks to
    draw the logo and the rows best (or `cga` in `tools/looks.py`). The
    whole screen takes them when the feed's masthead comes in, older rows
    too.
  - **PCjr and Tandy:** the 16 RGBI colours, each look colour the nearest
    (`rgbi` in `tools/looks.py` where that's wrong).
  - **VGA and MCGA:** each masthead keeps its anti-aliasing in up to 32
    colours, in one of two DAC banks that take turns, so a new masthead's
    colours are in place before it is drawn. The rows' colours are fixed
    DAC entries.
  - Colours are set through the BIOS only: INT 10h AH=0Bh on a CGA, the
    palette registers (AH=10h) on an EGA, VGA, PCjr or Tandy, the DAC
    calls on a VGA or MCGA.
- **Font:** the Adam's: Namco capitals with lower case drawn to match
  (`tools/adamfont.py`), 8 x 8.
- **Scrolling:** a whole row at a time, as on the Adam: the screen's text is
  moved up 8 lines. One line a frame would mean 12-48K moved every frame.
- **The clock:** the PIT runs at 60 Hz (`src/msdos/timer.asm`) and passes the
  BIOS its 18.2 ticks a second. It also blinks the cursor (an XOR of its
  cell) and plays the chime, so both go on while the ticker waits on the
  FujiNet.
- **Sound:** a tick is a click of the speaker, or 0.4 ms of the SN76496's
  noise. The chime is 880 Hz then 1320 Hz; on the SN76496 it fades.
- **The FujiNet** is INT F5h, FUJINET.SYS's or the ISA card's ROM, through
  fujinet-lib's msdos release. With neither, the vector is pointed at a stub
  that fails every call, so the ticker says it has no connection.
- **Quitting:** ESC. With the card's ROM (`FUJIROM` in INT F5h's segment, as
  CONFIG checks), the FujiNet is set to boot CONFIG and the PC warm-starts.
  With FUJINET.SYS, everything is unhooked and DOS gets its screen mode back.
- **The PCjr's memory:** mode 9 takes the top 32K of the first 128K, which
  DOS hands out to programs. TICKERJR sets the mode without clearing it,
  and says so and ends if it overlaps the screen. The programs load in 41K
  (TICKER), 42K (TICKERJR) and 60K (TICKVGA), stack included (2K, of which
  the rig saw under 300 bytes used). On a 128K PCjr with PC DOS 2.1 and
  FUJINET.SYS, TICKERJR's memory ends at 87K (Watcom's start-up keeps a
  little heap past the program), 9K under the screen at 96K.

Speed on a real PC's timing (86Box, `emu/dos/86box.sh`; a frame is 16.7 ms):

| Machine | Row move | Masthead | Character | Late characters |
|---|---|---|---|---|
| IBM 5150, CGA, 4.77 MHz | 64 ms | 123 ms | 1.6 ms | 0 |
| PCjr | 84 ms | 215 ms | 2.7 ms | 11-16 of 2186, a frame each |
| Tandy 1000 | 62 ms | 140 ms | 1.8 ms | 0 |
| IBM XT, 8-bit VGA (OTI-037C) | 267 ms | 133 ms | 1.1 ms | 0 |
| 8 MHz 8086, VGA (PC2086) | 122 ms | 72 ms | 0.6 ms | 0 |

Every machine types at 30 characters a second; the row move is a pause
between rows. Moving it with `rep movsw` was 2.3 times slower on both VGAs,
and no faster on the others, than Watcom's `_fmemmove`. The LZ copies are
`rep movsb`: Watcom's C loop kept both far pointers in memory, and the
PCjr's mastheads took 1.6 s.

### The Apple II

The Apple's version runs on a II+, //e, //c or IIgs with 64K, from a ProDOS
disk, and draws the whole screen in HGR page 1 (280 x 192):

```
lines 0-39    the masthead, in artifact colour
lines 40-191  19 rows of 20 columns: each cell 2 bytes (14 dots) by 8 lines,
              the headline and byline in the feed's hues, the body in white,
              on black; a row keeps its hues as it scrolls up
```

- **Why 20 columns:** a coloured HGR pixel is two dots, so a coloured letter
  gets half the dots of a white one. A 14-dot cell is 7 colour pixels: a 5 x 7
  letter and a gap of 2. At 40 columns a coloured letter would be 3 pixels
  wide, every other pair touching. (The Ataris have 20 columns too.)
- **One font for white and colour** (`tools/a2font.py`): 5 x 7 with lower
  case, on "fat pixels" two dots wide. White lights both dots, so strokes
  and gaps are two dots and a colour monitor shows them white and black. A
  hue keeps only its own dots: the cell's left byte ANDed with $55 and the
  right with $2A for violet (blue with bit 7 set), the other way for green
  (orange). Each row sets its own bit 7, so any row can take any hue.
- **Colours:** the headline is the brand's hue, the byline another (the
  card's, or the headline's complement: violet-green, blue-orange), the
  cursor the brand's (`tools/a2mast.py`, overrides in `looks.py`'s `a2`
  and `a2_card`).
- **Scrolling:** there is no hardware scroll, so a new row copies lines
  48-191 up 8 lines (`src/apple2/hgr.s`, about 70K cycles).
- **The frame clock** (`src/apple2/clock.s`): nothing interrupts the ticker,
  so every wait calls `frame_tick`, which counts what passed since the last
  call. With a Mockingboard it counts its 6522's timer, exactly. Otherwise:
  the //e's VBL flag ($C019), polled; the IIgs's, the other way up; the //c's,
  which latches; and on a II+, which has none, a quarter of a frame spun a
  call. Polled, a long scroll or chime loses frames, which only makes a
  wait longer. The cursor blinks from the same calls, so it holds still
  while the ticker talks to the FujiNet.
- **Finding a Mockingboard:** a 6522's port A direction register must read
  back $55 and $AA, and then its timer must count. The timer alone isn't
  enough: an empty slot reads the floating bus, which passed the timer test
  in MAME's II+.
- **Sound:** the speaker. A tick is four clicks; the chime 888 Hz for 0.1 s,
  then 1300 Hz.
- **Quitting:** ESC sets the FujiNet to boot CONFIG, switches the ROM in,
  spoils the power-up byte and jumps through the reset vector: a cold start.
- **Memory** (`src/apple2/ticker.cfg`): `date.c`, `feed.c` and `pick.c` go
  under HGR at $0803-$1FFF, the rest at $4000-$BDFF, with the C stack
  above it. `TICKER.SYSTEM` (`tools/apple2/loader.s`, from
  fujinet-fujibarrage) loads it around the HGR page; cc65's own loader
  would cap it at $BB00.
- **SmartPort:** fujinet-lib 5.1.1 sends a CONTROL before every STATUS: two
  bus transactions, each holding the machine. `src/feed.c` polls bytes
  waiting with `sp_status_nw` itself on the Apple (as fujinet-fujiblast
  does), which takes a third off a date query's calls.

## Mastheads

On the Ataris, `tools/mkmast.py` draws each masthead from the logo in
`assets/logos` (see `SOURCES-*.md` there for where each came from) and the
colours in `tools/looks.py`:
- the logo is placed on its brand background;
- each pixel takes the nearest of four colours;
- accent rules under the logo become colour bands of their own, switched by
  display list interrupts.

The 21 mastheads pack to 7.3K with a small LZ77 coder; the masthead's lines
repeat the lines above them. They are unpacked into the RAM buffer that isn't
on screen, and the VBI flips to it.

`make mast` also writes `_cache/mastheads.png`: every masthead over a sample
of its rows. Pass `--bios` to `tools/mkmast.py` to draw them in the 5200's
own font. The preview uses atari800's palette, which is paler than a real
set or MAME and turns oranges brown, so `tools/looks.py` picks the warm
colours by hand.

![The Atari mastheads](docs/mastheads.png)

The CoCo's are composed by hand in `tools/cocomast.py`, as SG4 blocks (see
[The CoCo](#the-coco)). `make mast` also writes
`_cache/coco-mastheads.png`: every masthead over the same sample post, in
the MC6847's characters and MAME's VDG colours, which were measured from
real hardware. The characters come from XRoar's source (`tools/vdg.py`
reads `src/mc6847/font-6847.c` under `XROAR`, by default
`~/Workspace/xroar-1.11`); without it the preview is skipped.

![The CoCo mastheads](docs/coco-mastheads.png)

The Adam's are drawn by `tools/tmsmast.py` with mkmast's drawing, at the
TMS9918's 256 pixels (each 8/7 as wide as tall). Each pixel takes the
nearest of the look's colours, which map to the nearest TMS colours (`tms`
in `tools/looks.py` where that's wrong). Greys go to black, grey or white by
how light they are, as the nearest colour of a dark grey is green. A run of
8 pixels with more than two colours keeps the pair that draws it best. They
pack to 11K with the same LZ77 code, unpacked by `src/adam/vdp.asm`.
`make mast` also writes `docs/adam-mastheads.png`, with sample rows in the
Adam's font (`tools/adamfont.py`).

![The Adam mastheads](docs/adam-mastheads.png)

The PC's are drawn by `tools/dosmast.py`, with mkmast's drawing at 320 x 40
(each pixel 5/6 as wide as tall), three times: in each feed's CGA palette,
in the 16 RGBI colours, and anti-aliased in up to 32 VGA colours (the
look's own and blends of each pair). They pack to 12K, 13K and 32K with
the same LZ77 code, each a far array of its own. The CGA's and the PCjr's
are packed as lines in order, though their screens keep the even and odd
lines (CGA) or every fourth line (PCjr) in banks of their own; that way a
line follows the one above it, and the PCjr's pack 30% smaller.
`src/msdos/unlz.c` unpacks them straight onto the screen, and `make test`
checks it against the Python. `make mast` also writes the three sheets, with sample rows in
each build's colours. On the CGA sheet each tile shows the screen as it is
while that feed's masthead is up.

![The PC's CGA mastheads](docs/msdos-cga-mastheads.png)

![The PC's PCjr and Tandy mastheads](docs/msdos-jr-mastheads.png)

![The PC's VGA mastheads](docs/msdos-vga-mastheads.png)

The Apple's are drawn by `tools/a2mast.py`, with mkmast's drawing at 280 x
40 dots (each about 0.91 as wide as tall). Each of the look's colours
becomes black, white or a hue, a grey by its lightness; each dot takes the
nearest look colour, and is lit if that is white, or a hue on whose phase
the dot falls. Bit 7 goes with the majority of a byte's hue dots. A white dot
with no lit neighbour would show as a hue between two black strokes, so it
takes its brighter neighbour with it. They pack to 8.4K with the same LZ77
code, unpacked by `src/apple2/hgr.s`. `make mast` also writes
`docs/apple2-mastheads.png` and the font sheet `docs/apple2-font.png`, on
`tools/hgr.py`'s NTSC model (from fujinet-fujiblast).

![The Apple II mastheads](docs/apple2-mastheads.png)

![The Apple II font](docs/apple2-font.png)

## Testing

`emu/run.sh` runs the image in MAME's a5200 with the FujiNet cart, against a
private fujinet-pc and `tools/fakefeed.py`. fakefeed serves the 21 feeds saved
in `tests/data/feeds`, and adds posts in each feed's own format. All three run
inside a network namespace of their own. `emu/ticker.lua` does the checking:
- it prints the 19 visible rows with a colour letter per character and each
  row's feed;
- it saves snapshots;
- it counts ticks and chimes;
- it can press `*` and print CONFIG's screen;
- it fails on any VSCROL, display-list or masthead flip outside vertical
  blank, any write into the masthead on screen or the cart window, or no new
  row for `TK_HANG` seconds.

`emu/check_posts.py` then checks that every post fakefeed added was shown,
once.

```
FNPC=<copy of a fujinet-pc RS232 dist> SECS=900 TK_EVERY=4 TK_HANG=120 \
    emu/run.sh /tmp/soak --add-each 1 --insert-at 3 --redate bbc
emu/check_posts.py /tmp/soak
emu/run.sh /tmp/err --status bbc=403 --status reuters=429 --status ft=503
emu/run.sh /tmp/long --add-each 1 --long 9000      # bodies over the 8K drain limit
```

Use `--add-each` (every Nth request), not a time: unthrottled MAME seconds
aren't the wall clock's, which is also why fakefeed dates its posts by its
own clock.

`LIVE=1` runs against the real feeds, at real speed. Use it for one rotation,
never in a loop.

The 800's rig is `emu/atari/rig.sh`. asim (a scripted libatari800, vendored
from fujinet-fujiblast) boots the disk from a private fujinet-pc ATARI over
NetSIO, with fakefeed, all in a network namespace. It runs in real time, and
dumps RAM every few seconds. `emu/atari/screen.py` decodes those dumps into the
same log, for `check_posts.py`. With `GTIA=1` it also fails on any VSCROL or
display list pointer write after ANTIC has started the masthead.

The CoCo's rig is `emu/coco/run.sh`. It uses MAME's `coco` or `coco3`, with
HDB-DOS and the Becker port, against a private fujinet-pc COCO and fakefeed,
in a namespace. It runs in real time, because DriveWire's waits are counted
loops. `emu/coco/ticker.lua` writes the same log for `check_posts.py`,
and saves the screen's bytes at `TK_SHOTS`. MAME's charset ROMs are blank
here, so its own picture has no text: `emu/coco/shot.py` draws the saved
screens with `tools/vdg.py`, and `--strip` puts several side by side.

```
SECS=900 TK_EVERY=4 emu/coco/run.sh /tmp/soakc --add-each 1 --insert-at 3
emu/check_posts.py /tmp/soakc
defoogi make coco TICKER_DEFS=-DTICKER_SELFTEST && SECS=40 TK_EVERY=1 emu/coco/run.sh /tmp/st
LIVE=1 SECS=900 TK_SHOTS=60,240,420 emu/coco/run.sh /tmp/live    # once, never in a loop
emu/coco/shot.py --strip docs/ticker-coco.png /tmp/live/shot0[123].scr
```

The Adam's rig is `emu/adam/run.sh`. `emu/adam/adamrig.c` (adamcore's
headless runner, built against `~/Workspace/adamcore/build/libadamcore.a`)
listens for AdamNet over IP, and a private fujinet-pc ADAM dials it and
serves the image as the first disk, with fakefeed, in a namespace. That
fujinet-pc is built from fujinet-firmware master into `_cache/fw-adam`
(`git clone --shared`, then cmake `-DFUJINET_TARGET=ADAM`, targets
`fujinet` and `dist`); the older fujinet-pc-adam has no XML parser. adamrig
dumps RAM and VRAM every `DUMP` frames: `emu/adam/screen.py` decodes them
into the same log, and `emu/adam/vramcheck.py` checks every text cell on
screen against `src/adam/scr.c`'s shadow. `CONFIG=1` boots through CONFIG,
the user's way; `KEYS` types (`\e` is ESCAPE).

```
defoogi make adam TICKER_DEFS=-DVISIT_SECS=5 FEED_BASE=http://127.0.0.1:8099/
SECS=1500 DUMP=240 emu/adam/run.sh /tmp/soaka --add-each 1 --insert-at 3 --redate bbc
emu/check_posts.py /tmp/soaka
emu/adam/vramcheck.py /tmp/soaka r2r/adam/rss-ticker.map
CONFIG=1 KEYS=keys WAV=1 emu/adam/run.sh /tmp/cfga     # keys: "70 \e"
```

The PC's rig is `emu/dos/run.sh`. It boots PC DOS 2.1 in MAME's 5150 (CGA),
the 5150 with MAME's VGA, or the PCjr (MAME 0.263, whose PCjr takes 128K),
with FUJINET.SYS on the serial port. MAME's null modem is a socket to a
private fujinet-pc RS232, and fakefeed runs beside it, in a namespace.
`emu/dos/ticker.lua` finds the program's data segment by a marker, writes
the same log for `check_posts.py` (upper-cased, like the others'), saves
MAME's pictures and presses ESC. `emu/dos/build.sh` builds a variant from
clean, with its maps, into `build/dos-NAME`. `NOFN=1` runs a canned build
with no FujiNet, as fast as MAME goes. `ROMSTUB=1` puts in
`emu/dos/romstub.asm`, which stands in for the ISA card's ROM and records
the calls made to it. `emu/dos/86box.sh` times a `TICKER_STATS` build in
86Box.

```
emu/dos/build.sh rig '-DVISIT_SECS=5' FEED_BASE=http://127.0.0.1:8099/
SECS=1000 TK_EVERY=3 R2R=build/dos-rig emu/dos/run.sh /tmp/soakd --add-each 2 --redate bbc
MACHINE=vga ... ; MACHINE=pcjr SECS=1600 ... --add-each 1   # (the PCjr: 9600 baud)
emu/check_posts.py /tmp/soakd
emu/dos/build.sh fake '-DTICKER_FAKE_DATA -DVISIT_SECS=5'
NOFN=1 TK_ESC=120 R2R=build/dos-fake emu/dos/run.sh /tmp/escd       # ESC to DOS
ROMSTUB=1 NOFN=1 TK_ESC=120 R2R=build/dos-fake emu/dos/run.sh /tmp/escr   # (defoogi-build romstub.com first)
emu/dos/build.sh stats '-DTICKER_FAKE_DATA -DVISIT_SECS=5 -DTICKER_STATS'
VM="$HOME/Vintage/IBM 4860 PCjr" emu/dos/86box.sh /tmp/speedjr
```

MAME's 8088 runs 2-3 times too fast to time anything, so speed comes from
86Box only.

The Apple II's live rig is `emu/apple2/run.sh`. `emu/apple2/a2rig.c` (from
fujinet-fujibarrage) is AppleWin's core from fujinet-go-apple2-desktop's
`build/core`, an enhanced //e with a Mockingboard, with that desktop's
`libfujinet.so` in the same process on SmartPort over SLIP, and fakefeed, in
a namespace. It dumps main RAM every `EVERY` frames once no row is half
drawn, and saves AppleWin's composite picture every `SNAP`;
`emu/apple2/screen.py` decodes the dumps into the same log, and draws HGR
pictures of its own. fakefeed adds posts by request, so `FAST=1` (frames
flat out) is fine there: 25 emulated minutes take about a minute. AppleWin
answers SmartPort in no emulated time, so the rig can't time the bus.
`STACKS=1` reports how deep both stacks went.

`emu/apple2/sim.py` runs a canned or self-test build in MAME, with no
FujiNet: `MACHINE` is `apple2ee` (default), `apple2c` or `apple2p` (a II+),
`NOMOCK=1` empties slot 4, `KEYS` types (`\e` is ESC), `WAV=1` records.
MAME's //c reports a Mockingboard too: `-DFORCE_CLK=2` tests its VBL.

```
defoogi make apple2 TICKER_DEFS=-DVISIT_SECS=5 FEED_BASE=http://127.0.0.1:8099/
FAST=1 SECS=1500 emu/apple2/run.sh /tmp/soak2 --add-each 2
emu/check_posts.py /tmp/soak2
FAST=1 SECS=1500 emu/apple2/run.sh /tmp/err2 --add-each 2 --status bbc=403 --status techcrunch=429 --status reuters=503 --status kottke=200
FAST=1 SECS=1500 emu/apple2/run.sh /tmp/long2 --add-each 2 --burst 2 --long 9000 --feeds wired,ars,verge,npr
FAST=1 SECS=90 KEYS=keys emu/apple2/run.sh /tmp/esc2      # keys: "60 27" (ESC)
defoogi make apple2 TICKER_DEFS='-DTICKER_FAKE_DATA -DVISIT_SECS=5'
MACHINE=apple2p NOMOCK=1 SECS=40 emu/apple2/sim.py /tmp/iip
LIVE=1 SECS=1500 SNAP=600 emu/apple2/run.sh /tmp/live2    # a plain build; once, never in a loop
```

```
SECS=900 EVERY=4 POKEY=1 emu/atari/rig.sh /tmp/soak8 --add-each 1 --insert-at 3
emu/check_posts.py /tmp/soak8
SECS=150 GTIA=1 POKEY=1 PAL=1 emu/atari/rig.sh /tmp/pal8   # (a canned build)
```

## Notes

- **Every item's date is read, on most feeds.** A visit can't stop early,
  because the newest post can be anywhere in an unsorted feed: Bloomberg's
  was item 45 of 100. On the 5200 a date costs about 45 ms in the rig, so
  the Guardian (112 items) takes 5.7 s. On the 800 it costs about 270 ms,
  so the Guardian takes about 30 s. In adamcore a date costs about 140 ms
  (16 s for the Guardian): a query and its answer are eight AdamNet
  transactions, and adamcore's link to fujinet-pc seems to take about a frame
  each, so a real Adam may well be faster. The 800, the CoCo and the Adam
  stop early on feeds that list their newest first.
- **Never the same query twice in a row.** The FujiNet's parser takes a
  repeated query as "the next match". Every query here names its item.
- **Queries go at their exact length.** On FujiBus firmware (the 5200 cart's
  ESP32-S3, and fujinet-pc RS232), `rs232Network::fujidev_set_query` keeps
  every byte of the query, NULs included, as of 2026-12. A query padded to
  256 bytes, as SIO clients send it, then matches nothing. `src/feed.c` sends
  `strlen` bytes on the 5200 and the PC (whose INT F5h goes to FujiBus
  too), and on the Adam and the Apple II, where AdamNet and SmartPort would
  spend time on the padding (SmartPort's firmware cuts a query at its first
  NUL anyway).
- **The parser's line ending is set to `$FF`.** UTF-8 never uses that byte.
  Otherwise it is `$9B` on the cart and CR LF on fujinet-pc.
- **Entities are decoded on the Atari.** Feeds encode some entities twice (Al
  Jazeera's `&#039;`), and bodies are HTML, so `src/fold.c` decodes entities
  and drops tags itself.
- **A post body over 8K closes the feed instead of being drained.** The next
  post is then found again by its key (its link's or id's CRC-16 and length).

## Layout

| Path | What |
|---|---|
| `src/main.c` | the rotation, the queue, typing, errors |
| `src/feed.c` | one feed through the FujiNet's XML parser, RSS or Atom |
| `src/fold.c` | HTML and entities, UTF-8 to ASCII, word wrap, link CRC (portable) |
| `src/date.c` | RFC 822 and ISO 8601 dates (portable) |
| `src/pick.c` | which posts are new (portable) |
| `src/plat.h` | what a platform provides |
| `src/atari/` | both Ataris: display list, masthead buffers, VBI and DLI, screen and sound; the 800's start chunk and linker config |
| `src/atari5200/` | the 5200's linker config |
| `src/coco/` | the CoCo: screen, IRQ clock, keys, sound, CONFIG; CMOC header shims; mastheads |
| `src/adam/` | the Adam: screen and glyph cache, keys, CONFIG (`scr.c`); VDP writers, NMI, sound, LZ unpacker (`vdp.asm`); mastheads |
| `src/msdos/` | the PC: plat.h over a screen (`scr.c`), the machine, keys, CONFIG (`plat.c`), the 60 Hz clock (`timer.asm`), LZ (`unlz.c`); `cga/`, `jr/`, `vga/` each build's screen and mastheads; `spk/` the speaker, `jr/snd.c` the SN76496 |
| `src/apple2/` | the Apple II: plat.h's screen (`scr.c`); the machine, ESC, sound, CONFIG (`plat.c`); HGR cells, scroll and LZ (`hgr.s`); the clock, Mockingboard detection and speaker (`clock.s`); linker config; font and mastheads |
| `tools/` | `feeds.py`, `looks.py`, `mkfeeds.py`, `mkmast.py`, `cocomast.py`, `tmsmast.py`, `dosmast.py`, `a2font.py`, `a2mast.py`, `mkvectors.py`, `fakefeed.py`; `vdg.py` draws VDG screens; `hgr.py` HGR bytes and an NTSC picture of them; `adam_end.py` checks the Adam program's size; `dos/tsel.asm` the PC's program picker; `apple2/loader.s` the Apple's TICKER.SYSTEM |
| `assets/logos/` | the logos, and where each came from |
| `emu/` | the MAME rig (5200), `emu/atari/` the atari800 rig, `emu/coco/` the CoCo's MAME rig, `emu/adam/` the Adam's adamcore rig, `emu/dos/` the PC's MAME and 86Box rigs, `emu/apple2/` the Apple II's AppleWin and MAME rigs |
