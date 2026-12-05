/*
 * snd.c -- TICKER's and TICKVGA's sound: the PC speaker. The tick is a
 * click (the speaker's cone moved and let back, some 20 I/O reads apart:
 * about the same time on any PC); the chime is two notes of the PIT's
 * channel 2, 880 Hz then 1320 Hz, played by the timer (timer.asm). The
 * speaker has no volume: the notes are short.
 */
#include <stdint.h>
#include <conio.h>
#include <i86.h>

#include "../msdos.h"

#define PIT_HZ      1193182UL
#define D1          (uint16_t) (PIT_HZ / 880)
#define D2          (uint16_t) (PIT_HZ / 1320)

static const uint8_t chime[] = {
    SND_OUT, 0x43, 0xB6,        /* channel 2, lo/hi, a square wave */
    SND_OUT, 0x42, D1 & 0xFF, SND_OUT, 0x42, D1 >> 8,
    SND_SPK, 3, 6,              /* on, 6 frames */
    SND_OUT, 0x42, D2 & 0xFF, SND_OUT, 0x42, D2 >> 8, 10,
    SND_SPK, 0, SND_END,
};

void snd_init(void)
{
    outp(0x61, inp(0x61) & 0xFC);
}

void snd_off(void)
{
    _disable();
    snd_ptr = 0;
    outp(0x61, inp(0x61) & 0xFC);
    _enable();
}

void snd_click(void)
{
    uint8_t v, i;

    _disable();
    if (!snd_ptr) {
        v = (uint8_t) (inp(0x61) & 0xFC);
        outp(0x61, v | 2);
        for (i = 0; i < 20; ++i)
            inp(0x61);
        outp(0x61, v);
    }
    _enable();
}

void snd_tune(void)
{
    _disable();
    snd_ptr = chime;
    snd_wait = 1;
    _enable();
}
