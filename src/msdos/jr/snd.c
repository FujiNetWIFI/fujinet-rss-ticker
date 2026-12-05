/*
 * snd.c -- TICKERJR's sound: the PCjr's and Tandy 1000's SN76496 at port
 * C0h, as the Adam's (src/adam/vdp.asm): the tick is 0.4 ms of white noise,
 * quiet; the chime two square-wave notes on tone 1 that fade, a step a
 * frame from the timer (timer.asm). The PCjr's audio multiplexer (port 61h
 * bits 5-6) is set to the chip while the ticker runs.
 */
#include <stdint.h>
#include <conio.h>
#include <i86.h>

#include "../msdos.h"

#define PSG         0xC0
#define TICK_ATT    7           /* the tick's attenuation, 2 dB a step */
/* periods: 3579545 / 32 / Hz */
#define P1          127         /* 880 Hz */
#define P2          85          /* 1320 Hz */
#define TONE(p)     SND_OUT, PSG, 0x80 | ((p) & 0x0F), SND_OUT, PSG, ((p) >> 4) & 0x3F
#define ATT(a)      SND_OUT, PSG, 0x90 | (a), 1

/* about 880 Hz for 0.12 s, then 1320 Hz for 0.2 s, fading */
static const uint8_t chime[] = {
    TONE(P1), ATT(1), ATT(2), ATT(3), ATT(4), ATT(5), ATT(6), ATT(8),
    TONE(P2), ATT(1), ATT(2), ATT(2), ATT(3), ATT(3), ATT(4), ATT(5), ATT(6), ATT(7),
    ATT(8), ATT(10), ATT(12),
    SND_OUT, PSG, 0x9F, SND_END,
};

static uint8_t old61;

static void quiet(void)
{
    outp(PSG, 0x9F);
    outp(PSG, 0xBF);
    outp(PSG, 0xDF);
    outp(PSG, 0xFF);
}

void snd_init(void)
{
    quiet();
    outp(PSG, 0xE4);            /* white noise, the fastest rate */
    if (plat_pal == PAL_PCJR) {
        old61 = (uint8_t) inp(0x61);
        outp(0x61, (old61 & 0x9C) | 0x60);  /* the 76496 to the speaker */
    }
}

void snd_off(void)
{
    _disable();
    snd_ptr = 0;
    quiet();
    if (plat_pal == PAL_PCJR)
        outp(0x61, (inp(0x61) & 0x9C) | (old61 & 0x60));
    _enable();
}

void snd_click(void)
{
    uint16_t i;

    outp(PSG, 0xF0 | TICK_ATT);
    for (i = 0; i < 160; ++i)   /* about 0.4 ms of I/O reads at 4.77 MHz */
        inp(0x61);
    outp(PSG, 0xFF);
}

void snd_tune(void)
{
    _disable();
    snd_ptr = chime;
    snd_wait = 1;
    _enable();
}
