/*
 * vid.c -- TICKER.EXE's screen: CGA mode 4, 320 x 200 in four colours,
 * four pixels a byte (the leftmost in the top bits), the even lines at
 * B800:0000 and the odd at B800:2000, 80 bytes a line.
 *
 * The four colours are each feed's (gen/mast.c's cga_look: the background,
 * the palette and its intensity, picked by tools/dosmast.py): its masthead
 * sets them, and every row on the screen shows in them. Colours are set
 * through the BIOS only: INT 10h AH=0Bh on a CGA; on an EGA, VGA, PCjr or
 * Tandy the palette registers by AH=10h (AH=0Bh would put the CGA's
 * palette 1 back in registers 1-3 there).
 */
#include <stdint.h>
#include <string.h>
#include <dos.h>
#include <i86.h>

#include "../msdos.h"

#define SCREEN      0xB800
#define LINE_BYTES  80

extern const uint8_t cga_look[][2];     /* bg | intensity << 4, palette */

/* mode 4's foreground sets: [palette * 2 + intensity] -> colours 1-3 */
static const uint8_t sets[4][3] = { { 2, 4, 6 }, { 10, 12, 14 }, { 3, 5, 7 }, { 11, 13, 15 } };

static uint8_t tab[16];         /* a font nibble -> 4 pixels, in t_ink on t_bg */
static uint8_t t_ink = 0xFF, t_bg = 0xFF;

static uint16_t line_at(uint16_t y)
{
    return ((y & 1) << 13) + (y >> 1) * LINE_BYTES;
}

static void make_tab(uint8_t ink, uint8_t bg)
{
    uint8_t n, i, b;

    for (n = 0; n < 16; ++n) {
        b = 0;
        for (i = 0; i < 4; ++i)
            b = (uint8_t) (b << 2 | (n & (8 >> i) ? ink : bg));
        tab[n] = b;
    }
    t_ink = ink;
    t_bg = bg;
}

/* An RGBI colour as the palette registers take it: the PCjr's and the
   Tandy's are RGBI; an EGA's 200-line modes read bit 4 as intensity. */
static uint8_t reg_colour(uint8_t c)
{
    return plat_pal == PAL_EGA ? (uint8_t) ((c & 7) | ((c & 8) << 1)) : c;
}

static void set_reg(uint8_t reg, uint8_t c)
{
    union REGS r;

    r.w.ax = 0x1000;
    r.h.bl = reg;
    r.h.bh = reg_colour(c);
    int86(0x10, &r, &r);
}

static void palette(uint8_t f)
{
    union REGS r;
    uint8_t sel = cga_look[f][0], pal = cga_look[f][1], i;
    const uint8_t *fg = sets[pal * 2 + (sel >> 4 & 1)];

    if (plat_pal == PAL_CGA) {
        r.h.ah = 0x0B;
        r.h.bh = 0;
        r.h.bl = sel;           /* the background (and border), the intensity */
        int86(0x10, &r, &r);
        r.h.ah = 0x0B;
        r.h.bh = 1;
        r.h.bl = pal;
        int86(0x10, &r, &r);
        return;
    }
    set_reg(0, sel & 15);
    for (i = 0; i < 3; ++i)
        set_reg((uint8_t) (i + 1), fg[i]);
    r.w.ax = 0x1001;            /* the border */
    r.h.bh = reg_colour(sel & 15);
    int86(0x10, &r, &r);
}

void vid_init(void)
{
    union REGS r;

    r.w.ax = 0x0004;            /* 320 x 200, 4 colours (cleared) */
    int86(0x10, &r, &r);
}

void vid_mast(uint8_t f)
{
    _fmemset(MK_FP(SCREEN, 0x0000), 0, TOP / 2 * LINE_BYTES);
    _fmemset(MK_FP(SCREEN, 0x2000), 0, TOP / 2 * LINE_BYTES);
    palette(f);
    unlz_lines(dos_mast[f], MK_FP(SCREEN, 0), 1, LINE_BYTES);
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
        p = MK_FP(SCREEN, line_at(y + k) + col * 2);
        b = font[k];
        p[0] = tab[b >> 4];
        p[1] = tab[b & 15];
    }
}

void vid_fill_row(uint8_t row, uint8_t bg)
{
    uint16_t y = TOP + (uint16_t) row * 8;
    uint8_t k;

    for (k = 0; k < 8; ++k)
        _fmemset(MK_FP(SCREEN, line_at(y + k)), bg * 0x55, LINE_BYTES);
}

void vid_scroll(void)
{
    uint16_t bank;

    for (bank = 0; bank < 0x4000; bank += 0x2000)
        _fmemmove(MK_FP(SCREEN, bank + TOP / 2 * LINE_BYTES),
                  MK_FP(SCREEN, bank + (TOP + 8) / 2 * LINE_BYTES),
                  (100 - (TOP + 8) / 2) * LINE_BYTES);
}

void vid_blink(uint8_t row, uint8_t col, uint8_t ink, uint8_t bg)
{
    uint16_t y = TOP + (uint16_t) row * 8;
    uint8_t x = ink ^ bg, k;

    blink_seg = SCREEN;
    blink_w = 2;
    for (k = 0; k < 7; ++k)
        blink_off[k] = line_at(y + k) + col * 2;
    blink_pat[0] = (uint8_t) (x * 0x55);                 /* (the cursor's 0xFE) */
    blink_pat[1] = (uint8_t) (x << 6 | x << 4 | x << 2);
}
