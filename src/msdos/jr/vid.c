/*
 * vid.c -- TICKERJR.EXE's screen: the PCjr's and Tandy 1000's mode 9,
 * 320 x 200 in the 16 RGBI colours, two pixels a byte (the left one in the
 * top nibble), 160 bytes a line, line y at (y & 3) * 2000h + (y >> 2) * 160.
 *
 * On the PCjr the mode takes 32K of the first 128K, at the top (96K-128K on
 * a 128K PCjr), which DOS hands out to programs. The mode is set without
 * clearing the screen, and if those 32K hold anything live (us, or what an
 * interrupt vector points at: the FujiNet ISA card's ROM keeps its vectors'
 * code in 2K it takes from the top of memory, 110K-112K there), the ticker
 * says so and leaves the PC to TICKER, whose mode 4 takes only the page the
 * BIOS keeps for the screen.
 *
 * The PCjr's screen is drawn at its own address (the page times 16K), not
 * through B800: 86Box maps only 16K at B800 in the 32K modes. The Tandy's
 * is at B800.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <dos.h>
#include <i86.h>

#include "../msdos.h"

#define LINE_BYTES  160

static uint16_t scr = 0xB800;   /* the screen's segment */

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

/* Does an interrupt vector point into paragraphs lo..lo+800h? (00h-7Fh:
   the CPU's, the IRQs', the BIOS's and DOS's; and F5h, the FujiNet.) */
static uint8_t vector_in(uint16_t lo)
{
    const uint16_t __far *ivt = MK_FP(0, 0);
    uint16_t v, para;

    for (v = 0; v <= 0xF5; ++v) {
        if (v == 0x80)
            v = 0xF5;
        para = ivt[v * 2 + 1] + (ivt[v * 2] >> 4);
        if (para >= lo && para - lo < 0x800)
            return 1;
    }
    return 0;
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
        plat_mem[2] = scr = (uint16_t) page * 0x400;
        if (plat_mem[0] < scr + 0x800 && plat_mem[1] > scr)
            plat_to_cga(THIS_PROG ": not enough memory for the PCjr's 16-colour "
                        "screen: running " CGA_PROG ".");
        if (vector_in(scr))
            plat_to_cga(THIS_PROG ": the PCjr's 16-colour screen would overwrite "
                        "a resident program (the FujiNet card's ROM?): running "
                        CGA_PROG ".");
    }
    _fmemset(MK_FP(scr, 0), 0, 0x8000);
}

void vid_mast(uint8_t f)
{
    unlz_lines(dos_mast[f], MK_FP(scr, 0), 2, LINE_BYTES);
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
        p = MK_FP(scr, line_at(y + k) + col * 4);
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
        _fmemset(MK_FP(scr, line_at(y + k)), bg * 0x11, LINE_BYTES);
}

void vid_scroll(void)
{
    uint16_t bank;

    for (bank = 0; bank < 0x8000; bank += 0x2000)
        _fmemmove(MK_FP(scr, bank + TOP / 4 * LINE_BYTES),
                  MK_FP(scr, bank + (TOP + 8) / 4 * LINE_BYTES),
                  (50 - (TOP + 8) / 4) * LINE_BYTES);
}

void vid_blink(uint8_t row, uint8_t col, uint8_t ink, uint8_t bg)
{
    uint16_t y = TOP + (uint16_t) row * 8;
    uint8_t x = ink ^ bg, k;

    blink_seg = scr;
    blink_w = 4;
    for (k = 0; k < 7; ++k)
        blink_off[k] = line_at(y + k) + col * 4;
    blink_pat[0] = blink_pat[1] = blink_pat[2] = (uint8_t) (x * 0x11);   /* (the cursor's 0xFE) */
    blink_pat[3] = (uint8_t) (x << 4);
}
