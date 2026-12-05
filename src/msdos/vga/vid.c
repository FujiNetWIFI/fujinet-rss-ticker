/*
 * vid.c -- TICKVGA.EXE's screen: mode 13h, 320 x 200 in 256 colours, a
 * byte a pixel at A000:0000 (VGA and MCGA alike).
 *
 * The DAC (set through the BIOS: INT 10h AX=1012h, which the MCGA has too)
 * holds the rows' colours from 0 (gen/mast.c's vga_cdac, every feed's
 * card) and two banks of 32 for the mastheads, 192-223 and 224-255. A new
 * masthead's colours go in the bank the shown one doesn't use, then it is
 * drawn over the old one, so no masthead ever shows in another's colours.
 */
#include <stdint.h>
#include <string.h>
#include <dos.h>
#include <i86.h>

#include "../msdos.h"

#define SCREEN      0xA000
#define LINE_BYTES  320
#define BANK_A      192
#define BANK_B      224
#define MAST_COLOURS 32

extern const uint8_t vga_ncard;
extern const uint8_t vga_cdac[];

static uint16_t tab[16][2];     /* a font nibble -> 4 pixels, in t_ink on t_bg */
static uint8_t t_ink, t_bg;
static uint8_t t_ok;
static uint8_t bank;            /* the shown masthead's DAC bank */

static void make_tab(uint8_t ink, uint8_t bg)
{
    uint8_t n, i;
    uint8_t px[4];

    for (n = 0; n < 16; ++n) {
        for (i = 0; i < 4; ++i)
            px[i] = n & (8 >> i) ? ink : bg;
        tab[n][0] = px[0] | (uint16_t) px[1] << 8;
        tab[n][1] = px[2] | (uint16_t) px[3] << 8;
    }
    t_ink = ink;
    t_bg = bg;
    t_ok = 1;
}

/* DAC entries first.. from a far table of 6-bit R, G, B */
static void dac(uint8_t first, uint16_t n, const uint8_t __far *rgb)
{
    union REGS r;
    struct SREGS s;

    segread(&s);
    r.w.ax = 0x1012;
    r.w.bx = first;
    r.w.cx = n;
    r.w.dx = FP_OFF(rgb);
    s.es = FP_SEG(rgb);
    int86x(0x10, &r, &r, &s);
}

void vid_init(void)
{
    union REGS r;

    r.w.ax = 0x0013;            /* 320 x 200, 256 colours (cleared) */
    int86(0x10, &r, &r);
    dac(0, vga_ncard, vga_cdac);
    bank = BANK_B;
}

void vid_mast(uint8_t f)
{
    const uint8_t __far *s = dos_mast[f];

    bank = bank == BANK_A ? BANK_B : BANK_A;
    dac(bank, MAST_COLOURS, s);
    unlz(s + MAST_COLOURS * 3, MK_FP(SCREEN, 0), bank);
}

void vid_cell(uint8_t row, uint8_t col, uint8_t g, uint8_t ink, uint8_t bg)
{
    const uint8_t *font = dos_font + (uint16_t) g * 8;
    uint16_t __far *p = MK_FP(SCREEN, (TOP + (uint16_t) row * 8) * LINE_BYTES + col * 8);
    uint8_t k, b;

    if (!t_ok || ink != t_ink || bg != t_bg)
        make_tab(ink, bg);
    for (k = 0; k < 8; ++k) {
        b = font[k];
        p[0] = tab[b >> 4][0];
        p[1] = tab[b >> 4][1];
        p[2] = tab[b & 15][0];
        p[3] = tab[b & 15][1];
        p += LINE_BYTES / 2;
    }
}

void vid_fill_row(uint8_t row, uint8_t bg)
{
    _fmemset(MK_FP(SCREEN, (TOP + (uint16_t) row * 8) * LINE_BYTES), bg, 8 * LINE_BYTES);
}

void vid_scroll(void)
{
    _fmemmove(MK_FP(SCREEN, TOP * LINE_BYTES), MK_FP(SCREEN, (TOP + 8) * LINE_BYTES),
              (200 - TOP - 8) * LINE_BYTES);
}

void vid_blink(uint8_t row, uint8_t col, uint8_t ink, uint8_t bg)
{
    uint16_t at = (TOP + (uint16_t) row * 8) * LINE_BYTES + col * 8;
    uint8_t x = ink ^ bg, k;

    blink_seg = SCREEN;
    blink_w = 8;
    for (k = 0; k < 7; ++k)
        blink_off[k] = at + k * LINE_BYTES;
    for (k = 0; k < 7; ++k)
        blink_pat[k] = x;       /* (the cursor's 0xFE) */
    blink_pat[7] = 0;
}
