/*
 * msdos.h -- what src/msdos's files share. One disk, three programs
 * (the Makefile's PRODUCTS), each a screen (src/msdos/<build>/vid.c) and a
 * sound (snd.c) over the rest of src/msdos:
 *
 *   TICKER.EXE     DOS_CGA  CGA mode 4, 4 colours: each feed's palette
 *   TICKERJR.EXE   DOS_JR   PCjr / Tandy 1000 mode 9, 16 colours, SN76496
 *   TICKVGA.EXE    DOS_VGA  VGA / MCGA mode 13h, 256 colours
 *
 * All three: 320 x 200, a 320 x 40 masthead (lines 0-39) over 20 rows of
 * 40 columns, 8 x 8 (lines 40-199).
 */
#ifndef MSDOS_H
#define MSDOS_H

#include <stdint.h>

#define COLS        40
#define ROWS        20
#define TOP         40          /* the first text line */
#define G_CURSOR    96          /* dos_font's glyph after ' '-DEL */

#if defined(DOS_VGA)
#define THIS_PROG   "TICKVGA"
#elif defined(DOS_JR)
#define THIS_PROG   "TICKERJR"
#else
#define THIS_PROG   "TICKER"
#endif
#define CGA_PROG    "TICKER"

/* plat.c: the machine */
enum { PAL_CGA, PAL_EGA, PAL_PCJR, PAL_TANDY };
extern uint8_t  plat_pal;       /* PAL_*: a CGA's palette by INT 10h AH=0Bh,
                                   the others' registers by AH=10h */
extern uint8_t  plat_vga;       /* a VGA or MCGA BIOS (INT 10h AX=1A00h) */
extern uint16_t plat_mem[4];    /* (the rig) our PSP, our block's end, the
                                   video's segment, paragraphs free after us */
void     plat_init(void);       /* (scr_init) everything hooked */
void     plat_restore(void);    /* everything back as DOS had it */
void     plat_fail(const char *why);    /* the old mode, why, the end */
void     plat_to_cga(const char *why);  /* the old mode, why, TICKER typed */
void     type_in(const char *k);    /* keys into the BIOS's buffer */

/* timer.asm: the PIT at 60 Hz */
extern volatile uint16_t frame_count;
/* the cursor's blink, from the timer: the cell's 7 lines (8 offsets in
   blink_seg) XORed with blink_pat's blink_w bytes every BLINK_FRAMES */
#define BLINK_FRAMES 20
extern volatile uint8_t blink_en, blink_ph, blink_cnt;
extern uint16_t blink_seg, blink_off[8];
extern uint8_t  blink_w, blink_pat[8];
void     blink_xor(void);
/* a sound program the timer plays, a step a frame (snd.c): 0 ends it;
   1-63 waits that many frames; 40h port value: out; 41h v: port 61h's
   bits 0-1 to v (the speaker's gate and data), the rest kept */
extern const uint8_t *volatile snd_ptr;
extern volatile uint8_t snd_wait;
#define SND_END     0x00
#define SND_OUT     0x40
#define SND_SPK     0x41

/* each build's vid.c */
void     vid_init(void);        /* the mode */
void     vid_mast(uint8_t f);   /* feed f's masthead (and its colours) */
void     vid_cell(uint8_t row, uint8_t col, uint8_t g, uint8_t ink, uint8_t bg);
void     vid_fill_row(uint8_t row, uint8_t bg);
void     vid_scroll(void);      /* rows 1-19 up a row (the bottom one stays) */
void     vid_blink(uint8_t row, uint8_t col, uint8_t ink, uint8_t bg);
                                /* blink_* for the cursor there */

/* each build's snd.c */
void     snd_init(void);
void     snd_off(void);
void     snd_click(void);       /* a character typed */
void     snd_tune(void);        /* a new post */

/* gen: the font; the masthead's feeds */
extern const uint8_t dos_font[97 * 8];
extern const uint8_t __far *const dos_mast[];
extern const uint8_t dos_card[][5];     /* bg, title, who, body, cursor */
#define CARD_BG     0
#define CARD_CURSOR 4

#include "unlz.h"

#endif /* MSDOS_H */
