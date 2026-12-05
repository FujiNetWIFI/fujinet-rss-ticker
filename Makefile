PRODUCT = rss-ticker

# The newest posts of 21 news, tech and other feeds, in turn, as a ticker,
# through a FujiNet.
#
#   make atari5200    r2r/atari5200/rss-ticker.bin, a 32K cart image (host)
#   defoogi make atari
#                     r2r/atari/rss-ticker.com (an XEX) and a bootable .atr
#   defoogi make coco r2r/coco/rss-ticker.dsk: TICKER.BIN and an AUTOEXEC.BAS
#                     (10 RUNM"TICKER")
#                     (CoCo 1, 2 and 3: the VDG's text screen)
#   defoogi make adam r2r/adam/rss-ticker.ddp (the Coleco Adam: Graphics II)
#   defoogi make msdos
#                     r2r/msdos/rss-ticker.img, a 360K disk: TICKER.EXE (CGA),
#                     TICKERJR.EXE (PCjr, Tandy 1000), TICKVGA.EXE (VGA,
#                     MCGA), and TSEL.COM, which AUTOEXEC.BAT runs to pick one
#   defoogi make apple2
#                     r2r/apple2/rss-ticker.po, a ProDOS disk: TICKER.SYSTEM
#                     (tools/apple2/loader.s) loads TICKER (an Apple II+,
#                     //e, //c or IIgs, 64K: HGR with artifact colour)
#   make test         src/fold.c, date.c, pick.c on the host, over every
#                     saved feed in tests/data/feeds; src/msdos/unlz.c over
#                     the PC's mastheads
#   make feeds        regenerate src/gen/feeds.c (tools/feeds.py)
#   make mast         regenerate the mastheads (Pillow, rsvg-convert): the
#                     Ataris', the CoCo's, the Adam's and the PC's; and the
#                     Adam's font (src/adam/gen/font.c, tools/adamfont.py);
#                     the Apple II's (tools/a2font.py, tools/a2mast.py)
#
# The two Ataris share src/atari: the same ANTIC, GTIA and POKEY at other
# addresses, and other OS vectors (src/atari/screen.inc, .ifdef
# __ATARI5200__).
#
# The 5200 builds on the host: its bus lives only in ~/Workspace/fnlib-5200
# (fujinet-lib-experimental, branch add-atari5200), whose crt0 skips the
# BIOS title and keeps the keypad. The 800 builds in defoogi, which has
# mekkogx's `atr` for the disk; its fujinet-lib is a release, downloaded
# into _cache (only this directory is mounted in the container).
#
# Test builds (TICKER_DEFS goes to the compiler; delete build/ between):
#   make atari5200 TICKER_DEFS='-DTICKER_FAKE_DATA -DVISIT_SECS=5'
#   make atari5200 FEED_BASE=http://127.0.0.1:8099/   (the rig's fakefeed)
# Every build writes src/gen/feeds.c again, so a plain build always has the
# real URLs.
PLATFORMS = atari5200 atari coco adam msdos apple2

# SRC_DIRS may use the literal %PLATFORM% token.
SRC_DIRS = src src/gen src/%PLATFORM% src/%PLATFORM%/gen

ifneq ($(filter atari coco adam msdos apple2,$(PLATFORM)),)
  # 5.0.0 is the first release with PARSER_XML; the FujiNet must run
  # firmware from 2026-09-16 (#1557) or later for its XML parser.
  FUJINET_LIB = 5.1.1
else
  FUJINET_LIB = $(HOME)/Workspace/fnlib-5200
endif

# ---- Atari 5200: src/atari assembled for the cart
ifeq ($(PLATFORM),atari5200)
  SRC_DIRS += src/atari src/atari/gen
endif
# display.s and vbi.s .include screen.inc.
EXTRA_INCLUDE_ATARI5200 = src/atari

# $2C00-$3FFF holds the font, the row ring, the display list and the two
# masthead buffers (src/atari/screen.inc).
ATARI5200_CFG = src/atari5200/ticker.cfg
CFLAGS_EXTRA_ATARI5200 = -Os $(TICKER_DEFS)
LDFLAGS_EXTRA_ATARI5200 = -Wl -D,__RESERVED_MEMORY__=0x1400

# ---- Atari 8-bit: an XEX that picoboot (or CONFIG) loads, no DOS. Its first
# chunk (src/atari/start.s) switches BASIC off and puts MEMTOP under the
# graphics at $AE00-$BFFF (src/atari/screen.inc). Memory: src/atari/ticker.cfg.
EXTRA_INCLUDE_ATARI = src/atari
# SCAN_STOP: visits to newest-first feeds stop at the old posts (src/main.c)
CFLAGS_EXTRA_ATARI = -Os -DSCAN_STOP $(TICKER_DEFS)
LDFLAGS_EXTRA_ATARI = -C src/atari/ticker.cfg -m r2r/atari/$(PRODUCT).map
EXECUTABLE_EXTRA_DEPS_ATARI = src/atari/ticker.cfg

# ---- TRS-80 Color Computer (1, 2, 3): the VDG's 32 x 16 text screen with
# SG4 semigraphics (src/coco/scr.c), CMOC. CMOC has no string.h & co.:
# src/coco/include has shims (cmoc.h and coco.h hold the functions and the
# types). -O1: CMOC 0.1.100's -O2 drops index reloads (fujinet-fujiblast).
# -Wgives-byte: CMOC does byte op byte, small constants included, in 8 bits.
EXTRA_INCLUDE_COCO = src/coco/include src/coco
CFLAGS_EXTRA_COCO = -O1 -funsigned-char -Wgives-byte -DWRAP_W=32 -DSCAN_STOP $(TICKER_DEFS)
# From $0E00, BASIC's program area (free: the ticker never goes back to
# BASIC): the program and its bss end well under BASIC's stack near $7F00.
# --limit fails the link past $7800. It loads over the BASIC program that
# loads it, so AUTOEXEC.BAS is RUNM, which jumps to the program without
# reading the rest of its line (LOADM:EXEC gives ?SN ERROR: the line is gone).
LDFLAGS_EXTRA_COCO = --org=0E00 --limit=7800 --lwlink=$(CURDIR)/tools/coco/lwlink-map
ifeq ($(PLATFORM),coco)
  # DECB names are 8 characters at most: coco/disk-post copies the program
  # as TICKER.BIN, with an AUTOEXEC.BAS that runs it
  DISK_EXECUTABLES :=
  DISK_EXTRA_DEPS += r2r/coco/$(PRODUCT).bin Makefile
endif

# ---- Coleco Adam: Graphics II on the TMS9918A (src/adam), z88dk's sccz80:
# the 5.1.1 Adam lib and eos.lib are built with it. The VDP's frame
# interrupt is the NMI (src/adam/vdp.asm, CRT_ENABLE_NMI=2); z88dk's screen
# set-up and console are left out (the ticker draws its own). The program
# and its bss must end under C800h, where the boot block sits: adam/
# executable-post checks the map.
EXTRA_INCLUDE_ADAM = src/adam
ADAM_PRAGMAS = -pragma-define:CRT_ENABLE_NMI=2 -pragma-define:CRT_INITIALIZE_BSS=1 \
               -pragma-define:CRT_ENABLE_STDIO=0 -pragma-define:CLIB_DEFAULT_SCREEN_MODE=-1 \
               -pragma-define:CLIB_EXIT_SCREEN_MODE=-1 -pragma-redirect:fputc_cons=l_ret
CFLAGS_EXTRA_ADAM = -DWRAP_W=32 -DSCAN_STOP $(TICKER_DEFS)
LDFLAGS_EXTRA_ADAM = -m $(ADAM_PRAGMAS)

# ---- MS-DOS (an IBM PC, XT, AT, PCjr or compatible, 128K): three programs
# on one disk (PRODUCTS), Open Watcom's small model, 8086 instructions. Each
# is a screen of its own (src/msdos/<build>) over the rest of src/msdos:
#   TICKER    CGA mode 4, each feed's palette; the speaker (src/msdos/spk)
#   TICKERJR  the PCjr's and Tandy 1000's mode 9, 16 colours; the SN76496
#   TICKVGA   VGA and MCGA mode 13h, 256 colours; the speaker
# The FujiNet is INT F5h (FUJINET.SYS or the ISA card's ROM), through
# fujinet-lib's msdos release. AUTOEXEC.BAT runs TSEL.COM
# (tools/dos/tsel.asm), which types the one for the machine.
# (The ticker_/tickerjr_/tickvga_ variables stay in here: mekkogx would add
# a product's to every platform's pass of that name.)
ifeq ($(PLATFORM),msdos)
  PRODUCTS = ticker tickerjr tickvga
  ticker_SRC_DIRS = src/msdos/cga src/msdos/cga/gen src/msdos/spk
  ticker_CFLAGS = -DDOS_CGA
  tickerjr_SRC_DIRS = src/msdos/jr src/msdos/jr/gen
  tickerjr_CFLAGS = -DDOS_JR
  tickvga_SRC_DIRS = src/msdos/vga src/msdos/vga/gen src/msdos/spk
  tickvga_CFLAGS = -DDOS_VGA
endif
EXTRA_INCLUDE_MSDOS = src/msdos
# (-ad names the object in the .d without its directory: -adt names it)
CFLAGS_EXTRA_MSDOS = -zq -ms -os -s -zp1 -adt=$@ -DWRAP_W=40 -DSCAN_STOP $(TICKER_DEFS)
# (the stack: 2K; the rig saw under 300 bytes used, network calls and the
# timer included: emu/dos/ticker.lua's "stack never used")
LDFLAGS_EXTRA_MSDOS = OPTION map=build/$(PRODUCT)-msdos.map OPTION stack=2048
ASFLAGS_EXTRA_MSDOS = -zq -0
DISK_EXTRA_FILES_MSDOS = r2r/msdos/tsel.com

# ---- Apple II (II+, //e, //c, IIgs; 64K): HGR page 1 with artifact colour
# (src/apple2), cc65. A ProDOS disk: TICKER.SYSTEM (tools/apple2/loader.s,
# in place of cc65's loader.system, which caps a program at $BB00) loads
# TICKER around HGR page 1 and runs it; no BASIC.SYSTEM. Memory:
# src/apple2/ticker.cfg. 20 columns: fold.h's WRAP_W.
CFLAGS_EXTRA_APPLE2 = -Os -DSCAN_STOP $(TICKER_DEFS)
LDFLAGS_EXTRA_APPLE2 = -C src/apple2/ticker.cfg -m r2r/apple2/$(PRODUCT).map
EXECUTABLE_EXTRA_DEPS_APPLE2 = src/apple2/ticker.cfg
ifeq ($(PLATFORM),apple2)
  # ProDOS names: TICKER, not rss-ticker (apple2/disk-post)
  DISK_EXECUTABLES :=
  DISK_BASIC_SYSTEM :=
  DISK_EXTRA_DEPS += r2r/apple2/$(PRODUCT).a2s build/a2loader.bin Makefile
endif

include mekkogx/toplevel-rules.mk

# $4000-$BDFF can't hold it all: date.c, feed.c and pick.c go under HGR
# page 1 ($0803-$1FFF). (Make doesn't see a change here: delete their .o.)
A2OBJ = build/$(PRODUCT)/apple2/src
$(A2OBJ)/date.o $(A2OBJ)/feed.o $(A2OBJ)/pick.o: CFLAGS += --code-name LOWCODE --rodata-name LOWDATA

build/a2loader.bin: tools/apple2/loader.s tools/apple2/loader.cfg
	@mkdir -p build
	ca65 -o build/a2loader.o tools/apple2/loader.s
	ld65 -C tools/apple2/loader.cfg -o $@ build/a2loader.o

apple2/disk-post::
	ac -n $(DISK) TICKER
	ac -as $(DISK) TICKER < r2r/apple2/$(PRODUCT).a2s
	ac -p $(DISK) TICKER.SYSTEM SYS 0x2000 < build/a2loader.bin

r2r/msdos/tsel.com: tools/dos/tsel.asm
	@mkdir -p build r2r/msdos
	wasm -zq -fo=build/tsel.o $<
	wlink option quiet format dos com name $@ file build/tsel.o

msdos/disk-post::
	printf '@ECHO OFF\r\nTSEL\r\n' > build/autoexec.bat
	mcopy -o -i $(DISK) build/autoexec.bat "::AUTOEXEC.BAT"

adam/executable-post::
	python3 -I tools/adam_end.py r2r/adam/$(PRODUCT).map

coco/disk-post::
	@mkdir -p build
	printf '10 RUNM"TICKER"\n' > build/autoexec.bas
	decb copy -0 -a -l -r build/autoexec.bas $(DISK),AUTOEXEC.BAS
	decb copy -b -2 -r r2r/coco/$(PRODUCT).bin $(DISK),TICKER.BIN

.PHONY: test feeds mast

# the feed table, before every build (mkfeeds.py leaves an unchanged file
# alone, so nothing rebuilds for nothing)
$(R2R_DIR)/atari5200/$(MEKKO_TARGET) $(R2R_DIR)/atari/$(MEKKO_TARGET) $(R2R_DIR)/coco/$(MEKKO_TARGET) \
$(R2R_DIR)/adam/$(MEKKO_TARGET) $(R2R_DIR)/msdos/$(MEKKO_TARGET) $(R2R_DIR)/apple2/$(MEKKO_TARGET): feeds

HOST_SRC = src/fold.c src/date.c src/pick.c

build/test_feeds: tests/test_feeds.c $(HOST_SRC) src/fold.h src/date.h src/pick.h
	@mkdir -p build
	cc -std=c99 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -O1 -g \
	    -fsanitize=address,undefined -o $@ tests/test_feeds.c $(HOST_SRC)

build/vectors.txt: tools/mkvectors.py tools/feeds.py $(wildcard tests/data/feeds/*.xml)
	@mkdir -p build
	python3 -I tools/mkvectors.py $@

build/test_unlz: tests/test_unlz.c src/msdos/unlz.c src/msdos/unlz.h
	@mkdir -p build
	cc -std=c99 -Wall -Wextra -O1 -g -fsanitize=address,undefined -o $@ \
	    tests/test_unlz.c src/msdos/unlz.c

build/unlz_vectors.bin: tests/mkunlzvec.py $(wildcard src/msdos/*/gen/mast.c)
	@mkdir -p build
	python3 -I tests/mkunlzvec.py $@

test: build/test_feeds build/vectors.txt build/test_unlz build/unlz_vectors.bin
	build/test_feeds build/vectors.txt
	build/test_unlz build/unlz_vectors.bin

feeds:
	python3 -I tools/mkfeeds.py $(if $(FEED_BASE),--base $(FEED_BASE))

mast:
	python3 -I tools/mkmast.py
	python3 -I tools/cocomast.py
	python3 -I tools/adamfont.py
	python3 -I tools/tmsmast.py
	python3 -I tools/dosmast.py
	python3 -I tools/a2font.py
	python3 -I tools/a2mast.py
