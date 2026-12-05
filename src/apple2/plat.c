/*
 * plat.c -- plat.h's machine on the Apple II: the clock (clock.s), ESC,
 * the speaker, and the way back to the FujiNet's CONFIG.
 */
#include <stdint.h>
#include <apple2.h>
#undef FNLIB_VERSION_FULL      /* (mekkogx's -D clashes with the lib's "v5.1.1") */
#include <fujinet-fuji.h>

#include "../plat.h"
#include "a2.h"

#define KBD     (*(volatile uint8_t *) 0xC000)
#define KBDSTRB (*(volatile uint8_t *) 0xC010)
#define KEY_ESC 0x1B

extern uint16_t tk_chimes, tk_ticks;    /* scr.c: the rig counts them */

/* The clock's source: a Mockingboard's timer when there is one (exact),
   else the machine's VBL flag, else (a II+) a spin. */
void plat_init(void)
{
    uint8_t t = get_ostype();
    uint8_t mode;

    if (mb_detect())
        mode = CLK_MOCK;
    else if (t >= APPLE_IIGS)
        mode = CLK_IIGS;
    else if (t >= APPLE_IIC)
        mode = CLK_IIC;
    else if (t >= APPLE_IIE)
        mode = CLK_IIE;
    else
        mode = CLK_SPIN;
#ifdef FORCE_CLK                        /* (a test build: that clock) */
    mode = FORCE_CLK;
#endif
    clk_init(mode);
}

uint16_t plat_frames(void)
{
    frame_tick();
    scr_blink();
    return frame_count;
}

/* Any key is taken; only ESC counts. */
uint8_t plat_quit_key(void)
{
    uint8_t k = KBD;

    if (!(k & 0x80))
        return 0;
    KBDSTRB = 0;
    return (k & 0x7F) == KEY_ESC;
}

/* Back to CONFIG: the FujiNet boots it at the next cold start (ROM in, the
   power-up byte spoiled, the reset vector). Returns only if the FujiNet
   didn't answer. */
void plat_config(void)
{
    if (!fuji_set_boot_mode(FUJI_BOOT_MODE_CONFIG))
        return;
    hg_text();
    __asm__("bit $C082");
    __asm__("dec $03F4");
    __asm__("jmp ($FFFC)");
}

/* a character typed: a click of under half a millisecond */
void snd_tick(void)
{
    ++tk_ticks;
    snd_tone(4, 4);
}

/* a new post: 880 Hz for 0.1 s, then 1320 Hz for a sixth of a second, as
   the other ports */
void snd_chime(void)
{
    ++tk_chimes;
    snd_tone(40, 178);
    snd_tone(27, 218);
    snd_tone(27, 218);
}
