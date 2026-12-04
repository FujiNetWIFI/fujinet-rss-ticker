/*
 * adam.h -- the Coleco Adam's few routines in assembler (vdp.asm): the
 * TMS9918A's writers, the frame clock and the sound, as fujinet-fujiblast's
 * src/adam has them. Arguments are variables, not the stack (sccz80 and
 * zsdcc pass them differently).
 *
 * The VDP's interrupt is the Z80's NMI and can't be masked. Reading the
 * VDP's status acknowledges it, but also resets the VDP's address latch, so
 * the NMI must not land between the two bytes of an address or inside a
 * burst of data: while the ticker is at the VDP (vdp_busy) the NMI leaves
 * the status alone and says so in vdp_pend, and the unlock takes the frame
 * then (vdp_catch_up).
 *
 * In Graphics II the CPU may touch the VDP only every 8 us while the screen
 * is drawn (29 T-states): va_write and va_fill are slower than that.
 */

#ifndef ADAM_H
#define ADAM_H

#include <stdint.h>

/* VRAM, Graphics II: three thirds, each with its own 256 patterns and
   colours (8 bytes a character); two name tables, shown in turn */
#define VR_PAT      0x0000
#define VR_NAME_A   0x1800
#define VR_SAT      0x1B00
#define VR_NAME_B   0x1C00
#define VR_COL      0x2000
#define VR_THIRD    0x0800

extern uint16_t va_addr, va_len;
extern const uint8_t *va_src;
extern uint8_t  va_val;
void va_write(void);            /* va_len bytes from va_src to VRAM va_addr */
void va_fill(void);             /* va_len bytes of va_val to VRAM va_addr */
void vdp_reg(void);             /* VDP register va_addr = va_val */
void vdp_catch_up(void);        /* take a frame the NMI held back */

extern uint8_t  vdp_busy, vdp_pend;
extern volatile uint16_t frame_count;  /* the NMI's: 60 a second */

/* The cursor's blink, stepped by the NMI every 16 frames: the name-table
   byte at tk_blink_at shows tk_blink_on and tk_blink_off in turn. */
extern uint8_t  tk_blink_en, tk_blink_ph, tk_blink_on, tk_blink_off;
extern uint16_t tk_blink_at;

/* Sound, stepped by the NMI: a tick (a frame of noise) and the chime. */
extern uint8_t  snd_tick_n, snd_chime_i;
void snd_init(void);            /* silence; with the NMI off */
void adam_reboot(void);         /* silence, then the Adam's cold start */

/* lz.asm: tools/mkmast.py's LZ77 code, from lz_src to lz_dst */
extern const uint8_t *lz_src;
extern uint8_t *lz_dst;
void unlz(void);

#endif /* ADAM_H */
