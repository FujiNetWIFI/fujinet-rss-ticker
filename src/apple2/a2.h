/*
 * a2.h -- what src/apple2's files share. The screen is HGR page 1,
 * 280 x 192: the feed's masthead on lines 0-39 (tools/a2mast.py), then 19
 * rows of 20 text cells, each 2 bytes (14 dots) by 8 lines
 * (tools/a2font.py). Text is white (the body) or one of the four artifact
 * hues (the headline, the byline, the cursor), on black.
 */
#ifndef A2_H
#define A2_H

#include <stdint.h>

#define COLS        20
#define ROWS        19
#define TOP         40          /* the first text line */
#define G_CURSOR    95          /* a2_font's DEL: the cursor block */

/* hues: tools/hgr.py's numbers */
#define HUE_BLACK   0
#define HUE_WHITE   1
#define HUE_VIOLET  2
#define HUE_GREEN   3
#define HUE_BLUE    4
#define HUE_ORANGE  5

/* hgr.s */
extern uint8_t hg_row, hg_col, hg_ch, hg_hue;
void hg_init(void);             /* page 1 cleared and shown, full screen */
void hg_text(void);             /* the 40-column text page */
void hg_cell(void);             /* glyph hg_ch at hg_row, hg_col in hg_hue
                                   (HUE_BLACK: a blank cell) */
void hg_scroll(void);           /* rows 1-18 up a row (row 18 kept) */
void __fastcall__ hg_blank(uint8_t row);
void __fastcall__ hg_mast(uint8_t f);   /* feed f's masthead */

/* clock.s */
#define CLK_IIE     0           /* the //e: the VBL flag, polled */
#define CLK_IIGS    1           /* the IIgs: the same, the other way up */
#define CLK_IIC     2           /* the //c: the flag latches */
#define CLK_MOCK    3           /* a Mockingboard's 6522: cycles counted */
#define CLK_SPIN    4           /* the II+: a quarter frame spun a call */
extern uint16_t frame_count;
extern uint8_t  clk_mode;
void __fastcall__ clk_init(uint8_t mode);
void frame_tick(void);          /* the jiffies since the last call counted */
uint8_t mb_detect(void);        /* a Mockingboard's page ($C1-$C7), or 0 */
void __fastcall__ snd_tone(uint8_t delay, uint8_t n);
                                /* n speaker clicks, delay x 14 cycles apart */

/* gen: the font; the mastheads and the rows' hues */
extern const uint8_t a2_font[96 * 8];
extern const uint8_t a2_card[][3];      /* headline, byline, cursor */

/* plat.c */
void plat_init(void);           /* (scr_init) the machine and its clock */

/* scr.c */
void scr_blink(void);           /* plat_frames: the cursor's blink */

#endif /* A2_H */
