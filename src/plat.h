/*
 * plat.h -- what main.c needs from a platform: a screen of WRAP_W-column
 * rows that scroll up from the bottom, typing on the bottom row, a cursor,
 * two sounds, the frame clock and the key that leaves.
 */

#ifndef PLAT_H
#define PLAT_H

#include <stdint.h>

/* Text colours */
#define C_TITLE     0
#define C_WHO       1
#define C_BODY      2

void     scr_init(void);

/* Feed f's masthead and colours, for the rows that follow. Rows already
   on the screen keep theirs. */
void     scr_feed(uint8_t f);

/* Scroll a blank row in at the bottom; returns once it is in. The cursor
   moves to its first column. */
void     scr_newline(void);

/* c at the cursor on the bottom row, which then moves on. */
void     scr_putc(char c, uint8_t colour);

/* The cursor: steady while typing, blinking while waiting. */
void     scr_busy(void);
void     scr_idle(void);

void     snd_tick(void);        /* a character typed */
void     snd_chime(void);       /* a new post */

uint16_t plat_frames(void);     /* FRAMES_PER_SEC a second */
#ifdef __ATARI__
extern uint8_t frames_per_sec;  /* 50 on a PAL 800, else 60 */
#define  FRAMES_PER_SEC frames_per_sec
#else
#define  FRAMES_PER_SEC 60
#endif

/* Has the key that leaves been pressed since the last call? (The 5200's
   keypad *; the 800's ESC; the CoCo's BREAK; the Adam's ESCAPE.) */
uint8_t  plat_quit_key(void);

/* Back to the FujiNet's CONFIG. Returns only if that failed. */
void     plat_config(void);

#endif /* PLAT_H */
