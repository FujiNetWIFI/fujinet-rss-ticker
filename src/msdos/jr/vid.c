/*
 * vid.c -- TICKERJR.EXE's screen: the PCjr's and Tandy 1000's mode 9,
 * 320 x 200 in the 16 RGBI colours, two pixels a byte (the left one in the
 * top nibble), 160 bytes a line, line y at B800:(y & 3) * 2000h +
 * (y >> 2) * 160.
 *
 * The mode takes 32K of the PCjr's first 128K, at the top (96K-128K on a
 * 128K PCjr), which DOS hands out to programs: the mode is set without
 * clearing the screen, and if our memory overlaps the video's, the ticker
 * says so and ends rather than run over itself.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <dos.h>
#include <i86.h>

#include "../msdos.h"

#define SCREEN      0xB800
#define LINE_BYTES  160

static uint8_t tab[4];          /* two font bits -> two pixels, in t_ink on t_bg */
static uint8_t t_ink = 0xFF, t_bg = 0xFF;

static uint16_t line_at(uint16_t y)
{
    return ((y & 3) << 13) + (y >> 2) * LINE_BYTES;
}

static void make_tab(uint8_t ink, uint8_t bg)
{
    tab[0] = (uint8_t) (bg << 4 | bg);
    tab[1] = (uint8_t) (bg << 4 | ink);
    tab[2] = (uint8_t) (ink << 4 | bg);
    tab[3] = (uint8_t) (ink << 4 | ink);
    t_ink = ink;
    t_bg = bg;
}

void vid_init(void)
{
    union REGS r;
    uint8_t page;

    r.w.ax = 0x0089;            /* 320 x 200, 16 colours; not cleared yet */
    int86(0x10, &r, &r);
    if (plat_pal == PAL_PCJR) {
        /* the CRT page the BIOS chose (0040:008A, the page register's
           image: bits 0-2), in 16K pages: a 32K mode's two from there */
        page = *(uint8_t __far *) MK_FP(0x40, 0x8A) & 7;
        plat_mem[2] = (uint16_t) page * 0x400;
        if (plat_mem[0] < plat_mem[2] + 0x800 && plat_mem[1] > plat_mem[2])
            plat_fail(THIS_PROG ": not enough memory for the PCjr's 16-colour "
                      "screen (a 128K PCjr with less loaded at start-up, or TICKER).");
    }
    _fmemset(MK_FP(SCREEN, 0), 0, 0x8000);
}

void vid_mast(uint8_t f)
{
    unlz_lines(dos_mast[f], MK_FP(SCREEN, 0), 2, LINE_BYTES);
}

void vid_cell(uint8_t row, uint8_t col, uint8_t g, uint8_t ink, uint8_t bg)
{
    const uint8_t *font = dos_font + (uint16_t) g * 8;
    uint16_t y = TOP + (uint16_t) row * 8;
    uint8_t __far *p;
    uint8_t k, b;

    if (ink != t_ink || bg != t_bg)
        make_tab(ink, bg);
    for (k = 0; k < 8; ++k) {
        p = MK_FP(SCREEN, line_at(y + k) + col * 4);
        b = font[k];
        p[0] = tab[b >> 6];
        p[1] = tab[b >> 4 & 3];
        p[2] = tab[b >> 2 & 3];
        p[3] = tab[b & 3];
    }
}

void vid_fill_row(uint8_t row, uint8_t bg)
{
    uint16_t y = TOP + (uint16_t) row * 8;
    uint8_t k;

    for (k = 0; k < 8; ++k)
        _fmemset(MK_FP(SCREEN, line_at(y + k)), bg * 0x11, LINE_BYTES);
}

void vid_scroll(void)
{
    uint16_t bank;

    for (bank = 0; bank < 0x8000; bank += 0x2000)
        _fmemmove(MK_FP(SCREEN, bank + TOP / 4 * LINE_BYTES),
                  MK_FP(SCREEN, bank + (TOP + 8) / 4 * LINE_BYTES),
                  (50 - (TOP + 8) / 4) * LINE_BYTES);
}

void vid_blink(uint8_t row, uint8_t col, uint8_t ink, uint8_t bg)
{
    uint16_t y = TOP + (uint16_t) row * 8;
    uint8_t x = ink ^ bg, k;

    blink_seg = SCREEN;
    blink_w = 4;
    for (k = 0; k < 7; ++k)
        blink_off[k] = line_at(y + k) + col * 4;
    blink_pat[0] = blink_pat[1] = blink_pat[2] = (uint8_t) (x * 0x11);   /* (the cursor's 0xFE) */
    blink_pat[3] = (uint8_t) (x << 4);
}
