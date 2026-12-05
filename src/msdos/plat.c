/*
 * plat.c -- an IBM PC, XT, AT, PCjr or compatible: start-up, the 60 Hz
 * clock, the key that leaves, and leaving. FujiBarrage's src/msdos/plat.c,
 * cut down.
 *
 * The clock is the PIT's channel 0 sped up from 18.2 to 60 Hz (timer.asm):
 * it counts the frames, blinks the cursor and plays the sound, and passes
 * a tick on to the BIOS every 65536 counts, so the time of day and the
 * floppy motor still work. (A VGA refreshes at 70 Hz: the ticker's frames
 * are the PIT's.)
 *
 * The FujiNet is INT F5h: FUJINET.SYS (a serial FujiNet) or the ISA card's
 * option ROM. Without either, the vector may point anywhere (on the PCjr
 * it is left over from BASIC), so it is pointed at a stub that fails every
 * call: the ticker then says it has no connection rather than crash.
 *
 * ESC: with the ISA card's ROM, the FujiNet's boot mode goes to CONFIG and
 * the PC warm-starts, so the card boots CONFIG (as on the other machines);
 * with FUJINET.SYS (no ROM to boot it), back to DOS.
 *
 * Each program first checks it is on its machine. TICKVGA without a VGA or
 * MCGA, and TICKERJR on anything but a PCjr or Tandy 1000, type TICKER at
 * DOS's prompt and end (the CGA build runs on all of them).
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <dos.h>
#include <i86.h>
#include <conio.h>
#include <bios.h>

#undef FNLIB_VERSION_FULL       /* mekkogx's -D, which fujinet-version.h redefines */
#include <fujinet-fuji.h>

#include "../plat.h"
#include "msdos.h"

#define PIT_60HZ    19886u      /* 1193182 / 60 */
#define KEY_ESC     0x1B

volatile uint16_t frame_count;
uint16_t bios_acc, pit_tick = PIT_60HZ;
void (__interrupt __far *old_int8)(void);   /* (timer.asm chains to it) */
volatile uint8_t blink_en, blink_ph, blink_cnt;
uint16_t blink_seg, blink_off[8];
uint8_t  blink_w, blink_pat[8];
const uint8_t *volatile snd_ptr;
volatile uint8_t snd_wait;

uint8_t  plat_pal, plat_vga;
uint16_t plat_mem[4];

void __far timer_isr(void);     /* timer.asm */
void timer_setup(void);

static void (__interrupt __far *old_int1b)(void);
static void (__interrupt __far *old_int23)(void);
static void (__interrupt __far *old_int24)(void);
static void (__interrupt __far *old_intf5)(void);
static uint8_t old_mode, hooked, no_fn;

static void __interrupt __far no_break(void)
{
}

/* DOS's critical error (INT 24h): fail the call, rather than "Abort,
   Retry, Ignore?" over the screen. */
static void __interrupt __far crit_err(union INTPACK r)
{
    r.h.al = 3;
}

/* Every FujiNet call fails: AL 'E' (fujinet-lib's error). */
static void __interrupt __far no_fujinet(union INTPACK r)
{
    r.w.ax = 'E';
    r.w.dx = 0;
}

/* The ISA card's option ROM answers INT F5h: "FUJIROM" at 000Bh in its
   segment (fujinet-config's system_isa_rom_present). */
static uint8_t isa_rom(void)
{
    static const char name[] = "FUJIROM";
    uint16_t seg = FP_SEG(_dos_getvect(0xF5));

    return seg && _fmemcmp(MK_FP(seg, 0x0B), name, 7) == 0;
}

/* FUJINET.SYS's header is at the start of INT F5's segment: a block device
   (attribute 2002h, 6020h or 6002h by release), its own entry points, 1-26
   units. Loaded high, the segment can be past A000h. */
static uint8_t fujinet_sys(void)
{
    void __far *v = _dos_getvect(0xF5);
    uint16_t seg = FP_SEG(v);
    uint8_t units;

    if (!v || seg < 0x60)
        return 0;
    units = *(uint8_t __far *) MK_FP(seg, 10);
    return (*(uint16_t __far *) MK_FP(seg, 4) & 0xA000) == 0x2000
        && *(uint16_t __far *) MK_FP(seg, 6) && *(uint16_t __far *) MK_FP(seg, 8)
        && units && units <= 26;
}

static void pit(uint16_t divisor)
{
    _disable();
    outp(0x43, 0x36);           /* channel 0, lo/hi, mode 3 */
    outp(0x40, divisor & 0xFF);
    outp(0x40, divisor >> 8);
    _enable();
}

/* EGA or VGA: INT 10h AH=12h BL=10h returns BL changed. */
static uint8_t ega_or_vga(void)
{
    union REGS r;

    r.h.ah = 0x12;
    r.h.bl = 0x10;
    int86(0x10, &r, &r);
    return r.h.bl != 0x10;
}

/* A VGA or MCGA BIOS answers INT 10h AX=1A00h with AL 1Ah and the active
   display in BL: 07h/08h a VGA, 0Bh/0Ch an MCGA. */
static uint8_t vga_or_mcga(void)
{
    union REGS r;

    r.w.ax = 0x1A00;
    int86(0x10, &r, &r);
    return r.h.al == 0x1A && (r.h.bl == 0x07 || r.h.bl == 0x08 ||
                              r.h.bl == 0x0B || r.h.bl == 0x0C);
}

static uint8_t pcjr(void)
{
    return *(uint8_t __far *) MK_FP(0xF000, 0xFFFE) == 0xFD;
}

/* A Tandy 1000: F000:C000 holds 21h and FFFF:000E FFh. */
static uint8_t tandy(void)
{
    return *(uint8_t __far *) MK_FP(0xF000, 0xC000) == 0x21
        && *(uint8_t __far *) MK_FP(0xFFFF, 0x000E) == 0xFF;
}

/* Put keys in the BIOS's keyboard buffer (0040:001A head, 001C tail,
   001E..003D the buffer), as if typed: COMMAND.COM reads them once we end
   (FujiBarrage's lobby.c). */
void type_in(const char *k)
{
    uint16_t __far *head = MK_FP(0x40, 0x1A);
    uint16_t __far *tail = MK_FP(0x40, 0x1C);
    uint16_t t, n;

    _disable();
    *head = *tail = 0x1E;
    for (t = 0x1E; *k; ++k) {
        n = t + 2 >= 0x3E ? 0x1E : t + 2;
        if (n == *head)
            break;
        *(uint16_t __far *) MK_FP(0x40, t) = (uint8_t) *k | (*k == '\r' ? 0x1C00 : 0);
        t = n;
    }
    *tail = t;
    _enable();
}

static void hand_over(const char *prog)
{
    static char line[12];

    strcpy(line, prog);
    strcat(line, "\r");
    type_in(line);
    exit(0);
}

/* Is this the program for this machine? (Not: the CGA build takes over.) */
static void check_machine(void)
{
    union REGS r;

    plat_vga = vga_or_mcga();
#if defined(DOS_VGA)
    if (!plat_vga)
        hand_over(CGA_PROG);
#elif defined(DOS_JR)
    if (!pcjr() && !tandy())
        hand_over(CGA_PROG);
#endif
    int86(0x11, &r, &r);        /* the equipment word: 30h a monochrome card */
    if ((r.w.ax & 0x30) == 0x30 && !plat_vga) {
        puts(THIS_PROG ": the RSS ticker needs a colour graphics card "
             "(CGA, EGA, VGA, MCGA, PCjr or Tandy 1000).");
        exit(1);
    }
}

/* What of the stack isn't in use yet gets a pattern, so the rig can tell
   how much was ever used (emu/dos/ticker.lua: STACKLOW up to the first
   byte that isn't A5h). */
extern unsigned _STACKLOW;

static void stack_fill(void)
{
    uint8_t here;
    uint8_t *p = (uint8_t *) _STACKLOW;

    while (p < &here - 64)
        *p++ = 0xA5;
}

void plat_init(void)
{
    union REGS r;
    uint16_t mcb = _psp - 1;

    stack_fill();
    check_machine();
    plat_pal = pcjr() ? PAL_PCJR : tandy() ? PAL_TANDY : ega_or_vga() ? PAL_EGA : PAL_CGA;
    plat_mem[0] = _psp;
    plat_mem[1] = _psp + *(uint16_t __far *) MK_FP(mcb, 3);
    r.h.ah = 0x0F;
    int86(0x10, &r, &r);
    old_mode = r.h.al;
    vid_init();                 /* (TICKERJR may hand over here: no room for mode 9) */

    old_int8 = _dos_getvect(0x08);
    old_int1b = _dos_getvect(0x1B);
    old_int23 = _dos_getvect(0x23);
    old_int24 = _dos_getvect(0x24);
    if (!isa_rom() && !fujinet_sys()) {
        no_fn = 1;
        old_intf5 = _dos_getvect(0xF5);
        _dos_setvect(0xF5, no_fujinet);
    }
    _dos_setvect(0x1B, no_break);
    _dos_setvect(0x23, no_break);
    _dos_setvect(0x24, crit_err);
    hooked = 1;
    snd_init();
    _disable();
    timer_setup();
    _dos_setvect(0x08, (void (__interrupt __far *)()) timer_isr);
    pit(PIT_60HZ);
    {
        union REGS q;

        q.h.ah = 0x48;          /* (fails: says how much is left) */
        q.w.bx = 0xFFFF;
        intdos(&q, &q);
        plat_mem[3] = q.w.bx;
    }
}

void plat_restore(void)
{
    union REGS r;

    if (!hooked)
        return;
    hooked = 0;
    blink_en = 0;
    snd_off();
    pit(0);
    _dos_setvect(0x08, old_int8);
    _dos_setvect(0x1B, old_int1b);
    _dos_setvect(0x23, old_int23);
    _dos_setvect(0x24, old_int24);
    if (no_fn)
        _dos_setvect(0xF5, old_intf5);
    r.h.ah = 0;
    r.h.al = old_mode;
    int86(0x10, &r, &r);
}

/* The text mode we came from: back to it. */
static void old_screen(void)
{
    union REGS r;

    if (hooked)
        plat_restore();
    else {
        r.h.ah = 0;
        r.h.al = old_mode;
        int86(0x10, &r, &r);
    }
}

/* Say why we can't go on, in the text mode we came from, and end. */
void plat_fail(const char *why)
{
    old_screen();
    puts(why);
    exit(1);
}

/* Say why, and leave it to the CGA build. */
void plat_to_cga(const char *why)
{
    old_screen();
    puts(why);
    hand_over(CGA_PROG);
}

uint16_t plat_frames(void)
{
    return frame_count;         /* one MOV: whole */
}

/* ESC, through the BIOS: once a frame is plenty. */
uint8_t plat_quit_key(void)
{
    static uint16_t last;

    if (frame_count == last)
        return 0;
    last = frame_count;
    if (!_bios_keybrd(_KEYBRD_READY))
        return 0;
    return (uint8_t) _bios_keybrd(_KEYBRD_READ) == KEY_ESC;
}

void warm_start(void);
#pragma aux warm_start = \
    "mov ax, 40h" \
    "mov es, ax" \
    "mov word ptr es:[72h], 1234h" \
    0xEA 0x00 0x00 0xFF 0xFF \
    aborts;

/* Back to CONFIG through the card's ROM, else back to DOS. (Not
   fuji_set_boot_config(1): the firmware's fujiDevice ignores "on".) */
void plat_config(void)
{
    if (isa_rom() && !no_fn) {
        fuji_set_boot_mode(FUJI_BOOT_MODE_CONFIG);
        plat_restore();
        warm_start();
    }
    plat_restore();
    exit(0);
}
