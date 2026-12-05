/*
 * scr.c -- plat.h on the PC, over each build's screen (vid.c) and sound
 * (snd.c): msdos.h has the layout.
 *
 * Rows scroll a whole row at a time (vid_scroll moves the screen's text
 * up 8 lines), as on the Adam. Each row is drawn in its feed's card
 * colours (gen/mast.c's dos_card, in the build's own colours: CGA palette
 * pens, RGBI colours, DAC entries), which it keeps as it scrolls up; on the
 * CGA, every row on the screen changes with each feed's palette.
 *
 * The cursor blinks from the timer (timer.asm: an XOR of its cell), so it
 * blinks on while the ticker waits on the FujiNet; it is only blinking on
 * a blank row, so the XOR flips its cell between the cursor and the blank.
 */
#include <stdint.h>
#include <string.h>
#include <i86.h>

#include "../plat.h"
#include "msdos.h"

#define BOTTOM      (ROWS - 1)  /* the row being typed */
#define NO_FEED     0xFF

/* The text, as the rig (emu/dos) reads it: each row's characters, its
   cells' ink, its background; tk_rowc each row's kind (C_TITLE, C_WHO,
   C_BODY, 3 a pause row, $FF blank), tk_rowf its feed. */
char     tk_text[ROWS][COLS];
uint8_t  tk_ink[ROWS][COLS];
uint8_t  tk_bg[ROWS];
uint8_t  tk_rowc[ROWS];
uint8_t  tk_rowf[ROWS];
uint16_t tk_rows;               /* rows scrolled in */
uint16_t tk_chimes, tk_ticks;
uint8_t  tk_feed = NO_FEED;     /* the masthead shown */
uint8_t  tk_upd;                /* odd while a row or a character goes in */
/* the rig finds DGROUP by these (whatever segment DOS loaded us at) */
const uint8_t tk_hook[4] = { 0x3C, 0xC3, 0x5A, 0xA5 };

static uint8_t cur_col;
static uint8_t cur_on;          /* the cursor is drawn at cur_at */
static uint8_t cur_at;

static uint8_t feed_or_0(void)
{
    return tk_feed == NO_FEED ? 0 : tk_feed;
}

/* ASCII to a glyph: the font has ' ' to '~'; anything else is '?'. */
static uint8_t glyph(char ch)
{
    if ((uint8_t) ch < ' ' || (uint8_t) ch > '~')
        ch = '?';
    return (uint8_t) (ch - ' ');
}

/* Take the cursor off: its cell shows what the shadow holds again. */
static void cursor_off(void)
{
    _disable();
    blink_en = 0;
    _enable();
    if (!cur_on)
        return;
    cur_on = 0;
    vid_cell(BOTTOM, cur_at, glyph(tk_text[BOTTOM][cur_at]), tk_ink[BOTTOM][cur_at],
             tk_bg[BOTTOM]);
}

/* The cursor at cur_col, steady (blink 0) or blinking. */
static void cursor_on(uint8_t blink)
{
    uint8_t ink = dos_card[feed_or_0()][CARD_CURSOR];

    cursor_off();
    if (cur_col >= COLS)
        return;
    cur_at = cur_col;
    cur_on = 1;
    vid_cell(BOTTOM, cur_at, G_CURSOR, ink, tk_bg[BOTTOM]);
    if (blink) {
        vid_blink(BOTTOM, cur_at, ink, tk_bg[BOTTOM]);
        blink_ph = 1;
        blink_cnt = BLINK_FRAMES;
        _disable();
        blink_en = 1;
        _enable();
    }
}

/* Row `row' to blanks in background bg. */
static void blank_row(uint8_t row, uint8_t bg)
{
    memset(tk_text[row], ' ', COLS);
    memset(tk_ink[row], bg, COLS);
    tk_bg[row] = bg;
    tk_rowc[row] = 0xFF;
    tk_rowf[row] = tk_feed;
    vid_fill_row(row, bg);
}

#ifdef TICKER_STATS
/* The speed, for a real PC's (emu/dos/86box.sh): at the start, frames for
   60 row moves, 21 mastheads, 800 cells; then, typing, the characters that
   came later than 2 frames after the one before. A:\STATS.TXT, written at
   the start and again after 100 rows. */
#include <dos.h>
#include <stdio.h>

static uint16_t st_scroll, st_mast, st_cell, st_chars, st_late, st_worst, st_last, st_rows;

static uint16_t st_since(uint16_t t0)
{
    return (uint16_t) (frame_count - t0);
}

static void st_write(void)
{
    static char buf[200];
    int fd;
    unsigned n;

    sprintf(buf, "60 SCROLLS %u FRAMES\r\n21 MASTHEADS %u FRAMES\r\n800 CELLS %u FRAMES\r\n"
            "ROWS %u CHARS %u LATE %u WORST %u FRAMES\r\n",
            st_scroll, st_mast, st_cell, tk_rows, st_chars, st_late, st_worst);
    if (_dos_creat("A:\\STATS.TXT", _A_NORMAL, &fd) == 0) {
        _dos_write(fd, buf, (unsigned) strlen(buf), &n);
        _dos_close(fd);
    }
}

static void st_bench(void)
{
    uint16_t t0, i;

    t0 = frame_count;
    for (i = 0; i < 60; ++i)
        vid_scroll();
    st_scroll = st_since(t0);
    t0 = frame_count;
    for (i = 0; i < 21; ++i)
        vid_mast((uint8_t) i);
    st_mast = st_since(t0);
    t0 = frame_count;
    for (i = 0; i < 800; ++i)
        vid_cell((uint8_t) (i / COLS % ROWS), (uint8_t) (i % COLS), (uint8_t) (i % 95), 1, 0);
    st_cell = st_since(t0);
    st_write();
    tk_feed = 20;
}
#endif

void scr_init(void)
{
    uint8_t i;

    plat_init();
    for (i = 0; i < ROWS; ++i)
        blank_row(i, 0);
#ifdef TICKER_STATS
    st_bench();
    for (i = 0; i < ROWS; ++i)
        blank_row(i, 0);
#endif
}

void scr_feed(uint8_t f)
{
    if (f == tk_feed)
        return;
    cursor_off();
    tk_feed = f;
    vid_mast(f);
}

void scr_newline(void)
{
    ++tk_upd;
    cursor_off();
    memmove(tk_text[0], tk_text[1], BOTTOM * COLS);
    memmove(tk_ink[0], tk_ink[1], BOTTOM * COLS);
    memmove(tk_bg, tk_bg + 1, BOTTOM);
    memmove(tk_rowc, tk_rowc + 1, BOTTOM);
    memmove(tk_rowf, tk_rowf + 1, BOTTOM);
    vid_scroll();
    blank_row(BOTTOM, dos_card[feed_or_0()][CARD_BG]);
    ++tk_rows;
    cur_col = 0;
    ++tk_upd;
#ifdef TICKER_STATS
    if (tk_rows == 100)
        st_write();
#endif
}

void scr_putc(char ch, uint8_t colour)
{
    uint8_t ink;

    if (cur_col >= COLS)
        return;
    ++tk_upd;
    cursor_off();
    ink = dos_card[feed_or_0()][1 + colour];
    tk_text[BOTTOM][cur_col] = ch;
    tk_ink[BOTTOM][cur_col] = ink;
    tk_rowc[BOTTOM] = colour;
    vid_cell(BOTTOM, cur_col, glyph(ch), ink, tk_bg[BOTTOM]);
#ifdef TICKER_STATS
    if (cur_col) {
        uint16_t d = st_since(st_last);

        ++st_chars;
        if (d > 2)
            ++st_late;
        if (d > st_worst)
            st_worst = d;
    }
    st_last = frame_count;
#endif
    ++cur_col;
    cursor_on(0);
    ++tk_upd;
}

void scr_busy(void)
{
    cursor_on(0);
}

/* A blank row after a post: the cursor blinks at its left. */
void scr_idle(void)
{
    if (cur_col == 0 && tk_rowc[BOTTOM] == 0xFF)
        tk_rowc[BOTTOM] = 3;
    cursor_on(1);
}

void snd_tick(void)
{
    ++tk_ticks;
    snd_click();
}

void snd_chime(void)
{
    ++tk_chimes;
    snd_tune();
}
