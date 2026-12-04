PRODUCT = rss-ticker

# The newest posts of 21 news, tech and other feeds, in turn, as a ticker,
# through a FujiNet.
#
#   make atari5200    r2r/atari5200/rss-ticker.bin, a 32K cart image (host)
#   defoogi make atari
#                     r2r/atari/rss-ticker.com (an XEX) and a bootable .atr
#   make test         src/fold.c, date.c, pick.c on the host, over every
#                     saved feed in tests/data/feeds
#   make feeds        regenerate src/gen/feeds.c (tools/feeds.py)
#   make mast         regenerate the mastheads (Pillow, rsvg-convert)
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
PLATFORMS = atari5200 atari

# SRC_DIRS may use the literal %PLATFORM% token.
SRC_DIRS = src src/gen src/%PLATFORM% src/%PLATFORM%/gen

ifeq ($(PLATFORM),atari)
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

include mekkogx/toplevel-rules.mk

.PHONY: test feeds mast

# the feed table, before every build (mkfeeds.py leaves an unchanged file
# alone, so nothing rebuilds for nothing)
$(R2R_DIR)/atari5200/$(MEKKO_TARGET) $(R2R_DIR)/atari/$(MEKKO_TARGET): feeds

HOST_SRC = src/fold.c src/date.c src/pick.c

build/test_feeds: tests/test_feeds.c $(HOST_SRC) src/fold.h src/date.h src/pick.h
	@mkdir -p build
	cc -std=c99 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -O1 -g \
	    -fsanitize=address,undefined -o $@ tests/test_feeds.c $(HOST_SRC)

build/vectors.txt: tools/mkvectors.py tools/feeds.py $(wildcard tests/data/feeds/*.xml)
	@mkdir -p build
	python3 -I tools/mkvectors.py $@

test: build/test_feeds build/vectors.txt
	build/test_feeds build/vectors.txt

feeds:
	python3 -I tools/mkfeeds.py $(if $(FEED_BASE),--base $(FEED_BASE))

mast:
	python3 -I tools/mkmast.py
