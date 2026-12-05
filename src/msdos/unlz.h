/*
 * unlz.h -- mkmast's LZ, unpacked (unlz.c). Each byte copied as it is gets
 * add (the VGA's DAC bank). Returns where the stream ends (its 0 passed).
 */
#ifndef UNLZ_H
#define UNLZ_H

#include <stdint.h>

#ifndef __WATCOMC__
#define __far                   /* (the host's test) */
#endif

const uint8_t __far *unlz(const uint8_t __far *src, uint8_t __far *dst, uint8_t add);

/* Whole lines in order onto a banked screen (CGA: 1, 80; PCjr mode 9: 2,
   160). */
const uint8_t __far *unlz_lines(const uint8_t __far *src, uint8_t __far *screen,
                                uint8_t log2_banks, uint16_t width);

#endif /* UNLZ_H */
