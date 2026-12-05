/*
 * scr.c -- plat.h's screen on the Apple II, over hgr.s: a2.h has the
 * layout.
 *
 * Rows scroll a whole row at a time (hg_scroll moves the text up 8 lines),
 * as on the PC and the Adam. The body is white; the headline, the byline
 * and the cursor are the feed's hues (gen/mast.c's a2_card), which a row
 * keeps as it scrolls up.
 *
 * Nothing interrupts the ticker, so the cursor blinks from plat_frames
 * (scr_blink): it blinks while the ticker waits, and holds still while it
 * talks to the FujiNet.
 */
#include <stdint.h>
#include <string.h>

#include "../plat.h"
#include "a2.h"

#define BOTTOM      (ROWS - 1)  /* the row being typed */
#define NO_FEED     0xFF
#define BLINK_FRAMES 20

/* The text, as the rig (emu/apple2) reads it: each row's characters and
   their hues; tk_rowc each row's kind (C_TITLE, C_WHO, C_BODY, 3 a pause
   row, $FF blank), tk_rowf its feed. */
char     tk_text[ROWS][COLS];
uint8_t  tk_hue[ROWS][COLS];
uint8_t  tk_rowc[ROWS];
uint8_t  tk_rowf[ROWS];
uint16_t tk_rows;               /* rows scrolled in */
uint16_t tk_chimes, tk_ticks;
uint8_t  tk_feed = NO_FEED;     /* the masthead shown */
uint8_t  tk_upd;                /* odd while a row or a character goes in */

static uint8_t cur_col;
static uint8_t cur_on;          /* the cursor is drawn at cur_at */
static uint8_t cur_at;
static uint8_t blink_en;
static uint8_t blink_ph;        /* the blinking cursor is showing */
static uint16_t blink_at;       /* frame_count at the last change */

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

static void cell(uint8_t col, uint8_t g, uint8_t hue)
{
    hg_row = BOTTOM;
    hg_col = col;
    hg_ch = g;
    hg_hue = hue;
    hg_cell();
}

/* The cursor's cell as the shadow has it. */
static void cell_shadow(uint8_t col)
{
    cell(col, glyph(tk_text[BOTTOM][col]), tk_hue[BOTTOM][col]);
}

static void cursor_off(void)
{
    blink_en = 0;
    if (!cur_on)
        return;
    cur_on = 0;
    cell_shadow(cur_at);
}

/* The cursor at cur_col, steady (blink 0) or blinking. */
static void cursor_on(uint8_t blink)
{
    cursor_off();
    if (cur_col >= COLS)
        return;
    cur_at = cur_col;
    cur_on = 1;
    cell(cur_at, G_CURSOR, a2_card[feed_or_0()][2]);
    if (blink) {
        blink_en = 1;
        blink_ph = 1;
        blink_at = frame_count;
    }
}

void scr_blink(void)
{
    if (!blink_en || (uint16_t) (frame_count - blink_at) < BLINK_FRAMES)
        return;
    blink_at = frame_count;
    blink_ph ^= 1;
    if (blink_ph)
        cell(cur_at, G_CURSOR, a2_card[feed_or_0()][2]);
    else
        cell_shadow(cur_at);
}

static void blank_shadow(uint8_t row)
{
    memset(tk_text[row], ' ', COLS);
    memset(tk_hue[row], HUE_BLACK, COLS);
    tk_rowc[row] = 0xFF;
    tk_rowf[row] = tk_feed;
}

void scr_init(void)
{
    uint8_t i;

    plat_init();
    hg_init();
    for (i = 0; i < ROWS; ++i)
        blank_shadow(i);
}

void scr_feed(uint8_t f)
{
    if (f == tk_feed)
        return;
    cursor_off();
    tk_feed = f;
    hg_mast(f);
}

void scr_newline(void)
{
    ++tk_upd;
    cursor_off();
    memmove(tk_text[0], tk_text[1], BOTTOM * COLS);
    memmove(tk_hue[0], tk_hue[1], BOTTOM * COLS);
    memmove(tk_rowc, tk_rowc + 1, BOTTOM);
    memmove(tk_rowf, tk_rowf + 1, BOTTOM);
    hg_scroll();
    hg_blank(BOTTOM);
    blank_shadow(BOTTOM);
    ++tk_rows;
    cur_col = 0;
    ++tk_upd;
}

void scr_putc(char ch, uint8_t colour)
{
    uint8_t hue;

    if (cur_col >= COLS)
        return;
    ++tk_upd;
    cursor_off();
    hue = colour == C_BODY ? HUE_WHITE : a2_card[feed_or_0()][colour];
    tk_text[BOTTOM][cur_col] = ch;
    tk_hue[BOTTOM][cur_col] = hue;
    tk_rowc[BOTTOM] = colour;
    cell(cur_col, glyph(ch), hue);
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
