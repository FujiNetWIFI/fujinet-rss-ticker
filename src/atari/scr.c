/*
 * scr.c -- plat.h on the Atari 5200 and 800: ANTIC mode 6 under a feed's
 * masthead (display.s), scrolled, coloured and blinked by the VBI and DLI
 * (vbi.s), POKEY for sound. The two machines differ in their chips'
 * addresses, the ROM font's, the key that leaves (the keypad's * or ESC)
 * and the way back to CONFIG.
 *
 * A mode-6 character is 6 bits of glyph (the font's first 64: space to
 * '_', upper case only) and 2 bits of colour, which pick COLPF0-3: the
 * title, the poster, the body and the cursor. Which colours those are
 * depends on the row: each takes its feed's palette (gen/mast.s) as it
 * scrolls in.
 */

#include <stdint.h>
#include <string.h>

#include <fujinet-network.h>
#ifdef __ATARI5200__
#include <fujinet-atari5200.h>
#else
/* mekkogx passes -DFNLIB_VERSION_FULL="5.1.1"; the lib's own header says
   "v5.1.1", and cc65 refuses the redefinition */
#undef FNLIB_VERSION_FULL
#include <fujinet-fuji.h>
#endif

#include "../plat.h"

#define POKE(a, v)      (*(volatile uint8_t *) (a) = (v))

#ifdef __ATARI5200__
#define CONSOL          0xC01F
#define CHBASE          0xD409
#define AUDF1           0xE800
#define AUDC1           0xE801
#define AUDC2           0xE803
#define AUDCTL          0xE808

/* screen.inc's layout */
#define FONT_RAM        ((uint8_t *) 0x2C00)
#define RING            ((uint8_t *) 0x2E00)
#define BIOS_FONT       ((const uint8_t *) 0xF800)
#else
#define PAL             0xD014  /* GTIA: bits 1-3 clear on a PAL machine */
#define CHBASE          0xD409
#define AUDF1           0xD200
#define AUDC1           0xD201
#define AUDC2           0xD203
#define AUDCTL          0xD208
#define SOUNDR          0x41    /* 0: SIO makes no noise */
#define CH              0x02FC  /* the last key's code, $FF for none */
#define KEY_ESC         0x1C

/* screen.inc's layout */
#define FONT_RAM        ((uint8_t *) 0xAE00)
#define RING            ((uint8_t *) 0xBC80)
#define BIOS_FONT       ((const uint8_t *) 0xE000)  /* the OS's ROM font */

uint8_t frames_per_sec;
#endif
#define COLS            20
#define RING_ROWS       20

#define CURSOR_GLYPH    0x3C    /* '\': a block in the RAM font */
#define CURSOR          (CURSOR_GLYPH | 0xC0)

/* The tick: CONFIG's key click (fujinet-config atari5200/sfx.c), quieter. */
#define TICK_AUDF       26      /* ~1180 Hz */
#define TICK_AUDC       0xA3    /* pure tone, volume 3 */
#define TICK_LOOPS      60      /* about 0.4 ms */

extern volatile uint8_t  scr_top, scroll_req, blink_en, blink_ph, cur_col;
extern volatile uint8_t  mast_req, pend_f, vis_dirty;
extern volatile uint8_t  ring_pal[RING_ROWS];
extern volatile uint16_t frames;
extern const uint8_t     row_lo[], row_hi[];

void dl_init(void);
void dl_show(void);
void vbi_install(void);
void __fastcall__ mast_unpack(uint8_t f);

static uint8_t  cur_feed = 0xFF;        /* the masthead up, or asked for */

static uint8_t *bottom(void)
{
    uint8_t r = scr_top + (RING_ROWS - 2);

    if (r >= RING_ROWS)
        r -= RING_ROWS;
    return (uint8_t *) (row_lo[r] | (row_hi[r] << 8));
}

void scr_init(void)
{
#ifdef __ATARI5200__
    POKE(CONSOL, 0x04);         /* the controllers' pots on */
#else
    frames_per_sec = (*(volatile uint8_t *) PAL & 0x0E) ? 60 : 50;
    POKE(SOUNDR, 0);
#endif
    POKE(AUDCTL, 0);
    POKE(AUDC1, 0);
    POKE(AUDC2, 0);
    memcpy(FONT_RAM, BIOS_FONT, 512);
    memset(FONT_RAM + CURSOR_GLYPH * 8, 0xFF, 8);
    memset(RING, 0, RING_ROWS * COLS);
    vbi_install();
    dl_init();
    POKE(CHBASE, (uint16_t) FONT_RAM >> 8);
    dl_show();
}

void scr_feed(uint8_t f)
{
    if (f == cur_feed)
        return;
    while (mast_req)
        ;                       /* the last swap: its buffer is still up */
    mast_unpack(f);             /* into the buffer not on screen */
#ifndef __ATARI5200__
    POKE(AUDCTL, 0);            /* SIO leaves its own there */
#endif
    pend_f = f;
    mast_req = 1;
    cur_feed = f;
}

void scr_newline(void)
{
    uint8_t *row = bottom();
    uint8_t  in = scr_top + (RING_ROWS - 1);

    blink_en = 0;
    if (cur_col < COLS)
        row[cur_col] = 0;       /* the cursor goes with the row */
    if (in >= RING_ROWS)
        in -= RING_ROWS;
    ring_pal[in] = cur_feed;    /* the row coming in has this feed's colours */
    vis_dirty = 1;
    scroll_req = 1;
    while (scroll_req)
        ;
    cur_col = 0;
}

void scr_putc(char c, uint8_t colour)
{
    uint8_t *row = bottom();
    uint8_t  ch = (uint8_t) c;

    if (cur_col >= COLS)
        return;
    if (ch >= 'a' && ch <= 'z')
        ch -= 'a' - 'A';
    else if (ch == '{')
        ch = '(';
    else if (ch == '}')
        ch = ')';
    else if (ch == '`')
        ch = '\'';
    else if (ch == '~')
        ch = '-';
    else if (ch == '|')
        ch = '!';
    else if (ch == '\\')
        ch = '/';
    else if (ch < ' ' || ch > '_')
        ch = '?';
    row[cur_col++] = (uint8_t) ((ch - ' ') | (colour << 6));
    if (cur_col < COLS)
        row[cur_col] = CURSOR;
}

void scr_busy(void)
{
    blink_en = 0;
    if (cur_col < COLS)
        bottom()[cur_col] = CURSOR;
}

void scr_idle(void)
{
    scr_busy();
    blink_ph = 1;
    blink_en = 1;
}

void snd_tick(void)
{
    uint8_t i;

    POKE(AUDF1, TICK_AUDF);
    POKE(AUDC1, TICK_AUDC);
    for (i = 0; i < TICK_LOOPS; ++i)
        ;
    POKE(AUDC1, 0);
}

uint16_t plat_frames(void)
{
    uint16_t f;

    do
        f = frames;
    while (f != frames);
    return f;
}

#ifdef __ATARI5200__
uint8_t plat_quit_key(void)
{
    uint8_t k = fuji_a5200_key;

    if (!k)
        return 0;
    fuji_a5200_key = 0;
    return k == FUJI_A5200_KEY_STAR;
}

void plat_config(void)
{
    fuji_a5200_config();
}
#else
/* ESC: the keyboard's code ($1C), from the OS's keyboard IRQ. */
uint8_t plat_quit_key(void)
{
    uint8_t k = *(volatile uint8_t *) CH;

    if (k == 0xFF)
        return 0;
    *(volatile uint8_t *) CH = 0xFF;
    return (k & 0x3F) == KEY_ESC;
}

/* CONFIG boots again on a cold start once the FujiNet is told to. Not with
   fuji_set_boot_config(1): the firmware's fujiDevice (2026-12) ignores
   "on" and only acts on "off". Setting the boot mode sets the flag too. */
void plat_config(void)
{
    fuji_set_boot_mode(FUJI_BOOT_MODE_CONFIG);
    asm("jmp $E477");           /* COLDSV */
}
#endif
