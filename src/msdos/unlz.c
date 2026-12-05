/*
 * unlz.c -- mkmast's LZ (tools/mkmast.py): 0 ends it; 1-127, that many
 * bytes as they are; 128-255, (c - 125) bytes copied from what was unpacked
 * already, the next two bytes (low first) back. Straight to the screen:
 * a copy reads what it wrote there. Builds on the host too
 * (tests/test_unlz.c, with __far defined away).
 *
 * unlz_lines: a stream of whole lines, top to bottom, onto a screen whose
 * line y is at ((y & (banks - 1)) << 13) + (y >> log2 banks) * width (CGA:
 * 2 banks, 80 bytes; the PCjr's mode 9: 4 banks, 160 bytes). Packed in
 * that order, a line sits next to the one above it, which the banks'
 * order would part: the PCjr's mastheads pack 30% smaller.
 */
#include <stdint.h>

#include "unlz.h"

/* n bytes forward, a byte at a time (an LZ copy may overlap what it
   writes): rep movsb on the PC; Watcom's C kept both far pointers in
   memory, some 80 cycles a byte on an 8088. */
#ifdef __WATCOMC__
void fcopy(uint8_t __far *d, const uint8_t __far *s, uint16_t n);
#pragma aux fcopy = \
    "push ds" \
    "mov ds, dx" \
    "rep movsb" \
    "pop ds" \
    parm [es di] [dx si] [cx] \
    modify [di si cx];
#else
static void fcopy(uint8_t *d, const uint8_t *s, uint16_t n)
{
    while (n--)
        *d++ = *s++;
}
#endif

const uint8_t __far *unlz(const uint8_t __far *s, uint8_t __far *d, uint8_t add)
{
    uint8_t c;
    uint16_t off;
    const uint8_t __far *p;

    while ((c = *s++) != 0) {
        if (c < 128) {
            do
                *d++ = (uint8_t) (*s++ + add);
            while (--c);
        } else {
            off = (uint16_t) (s[0] | (uint16_t) s[1] << 8);
            s += 2;
            p = d - off;
            c = (uint8_t) (c - 125);
            fcopy(d, p, c);
            d += c;
        }
    }
    return s;
}

/* A place on the screen: its line, its column, its address. */
typedef struct {
    uint16_t y, x;
    uint8_t __far *p;
} spot_t;

static uint8_t  l_mask, l_shift;
static uint16_t l_width;
static uint8_t __far *l_screen;

static void spot_line(spot_t *sp)
{
    sp->p = l_screen + ((sp->y & l_mask) << 13) + (sp->y >> l_shift) * l_width + sp->x;
}

static void spot_set(spot_t *sp, uint16_t pos)
{
    sp->y = pos / l_width;
    sp->x = pos - sp->y * l_width;
    spot_line(sp);
}

/* n bytes on, n no more than the rest of the line */
static void spot_skip(spot_t *sp, uint16_t n)
{
    sp->x += n;
    if (sp->x < l_width) {
        sp->p += n;
        return;
    }
    sp->x = 0;
    ++sp->y;
    spot_line(sp);
}

/* Whole runs at a time: a literal or a copy goes in pieces that each stay
   within a line (the source's and the destination's), each piece one
   fcopy. */
const uint8_t __far *unlz_lines(const uint8_t __far *s, uint8_t __far *screen,
                                uint8_t log2_banks, uint16_t width)
{
    uint16_t c, n, pos = 0;
    spot_t dst, src;

    l_mask = (uint8_t) ((1 << log2_banks) - 1);
    l_shift = log2_banks;
    l_width = width;
    l_screen = screen;
    spot_set(&dst, 0);
    while ((c = *s++) != 0) {
        if (c < 128) {
            pos += c;
            while (c) {
                n = width - dst.x;
                if (n > c)
                    n = c;
                c -= n;
                fcopy(dst.p, s, n);
                s += n;
                spot_skip(&dst, n);
            }
        } else {
            spot_set(&src, pos - (uint16_t) (s[0] | (uint16_t) s[1] << 8));
            s += 2;
            c -= 125;
            pos += c;
            while (c) {
                n = width - dst.x;
                if (n > width - src.x)
                    n = width - src.x;
                if (n > c)
                    n = c;
                c -= n;
                fcopy(dst.p, src.p, n);
                spot_skip(&dst, n);
                spot_skip(&src, n);
            }
        }
    }
    return s;
}
