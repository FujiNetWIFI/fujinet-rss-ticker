# RSS ticker

The newest posts from 21 news, tech and other feeds, typed out as a ticker
on an Atari 5200 with a FujiNet cart, an Atari 400/800/XL/XE (48K), a
TRS-80 Color Computer 1, 2 or 3, or a Coleco Adam, with a FujiNet. It is
built on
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

## Building

```
make atari5200       # r2r/atari5200/rss-ticker.bin: a 32K cart image (load it as .a52)
defoogi make atari   # r2r/atari/rss-ticker.com (an XEX) and rss-ticker.atr (boots with picoboot)
defoogi make coco    # r2r/coco/rss-ticker.dsk: TICKER.BIN and AUTOEXEC.BAS
defoogi make adam    # r2r/adam/rss-ticker.ddp
make test            # fold, date and pick on the host, over every saved feed
make mast            # regenerate the mastheads (Pillow, rsvg-convert; XRoar's source for the CoCo preview)
```

The 5200 builds on the host. It needs:
- cc65;
- `~/Workspace/fnlib-5200` (fujinet-lib-experimental, branch add-atari5200),
  which has the 5200 bus, the crt0 that skips the BIOS title, and the keypad;
- `mekkogx/`, vendored from fk-5200, which has the atari5200 platform.

The 800, the CoCo and the Adam build in defoogi, which has mekkogx's `atr`,
CMOC, decb and z88dk. Their fujinet-lib is release 5.1.1, downloaded into
`_cache`.

`src/gen/feeds.c` (the feed table) is written again on every build. The
mastheads (`src/atari/gen/mast.s`, `src/coco/gen/mast.c`,
`src/adam/gen/mast.c`) are checked in, so a build doesn't need Pillow.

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
  `strlen` bytes on the 5200, and on the Adam, where AdamNet would spend
  30 ms a query on the padding.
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
| `tools/` | `feeds.py`, `looks.py`, `mkfeeds.py`, `mkmast.py`, `cocomast.py`, `tmsmast.py`, `mkvectors.py`, `fakefeed.py`; `vdg.py` draws VDG screens; `adam_end.py` checks the Adam program's size |
| `assets/logos/` | the logos, and where each came from |
| `emu/` | the MAME rig (5200), `emu/atari/` the atari800 rig, `emu/coco/` the CoCo's MAME rig, `emu/adam/` the Adam's adamcore rig |
