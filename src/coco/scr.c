/*
 * scr.c -- plat.h on the TRS-80 Color Computer (1, 2 and 3): the VDG's
 * 32 x 16 text screen at $0400, as the machine boots, with SG4 semigraphics.
 *
 *   rows 0-3    the feed's masthead: SG4 blocks (gen/mast.c, from
 *               tools/cocomast.py), a 64 x 8 picture in the 8 VDG colours
 *               on black
 *   rows 4-15   the posts, 32 columns: titles and bodies dark on green; the
 *               author or time as an inverse bar (green on black); after
 *               each post a black divider row with a line in the feed's
 *               colour, the cursor blinking at its left
 *
 * Colour comes only from SG4 blocks: a byte with bit 7 set is a 2 x 2 block
 * (bits 3-0: top left, top right, bottom left, bottom right) in colour bits
 * 6-4 (green, yellow, blue, red, buff, cyan, magenta, orange). Text is a
 * byte with bit 7 clear: bit 6 set is the CoCo's usual dark on green, clear
 * is inverse. The cursor is a block in the feed's colour.
 *
 * The VDG has no fine scroll: a new row moves the text rows up one.
 *
 * The clock is the field sync interrupt (PIA0 CB1) at $010C, as in
 * fujinet-fujiblast's src/coco/plat.c. It also latches BREAK and blinks the
 * cursor. DriveWire masks interrupts while it talks to the FujiNet, so
 * frames go uncounted during network calls; the ticker only times its
 * waits between them.
 *
 * Sound is the 6-bit DAC ($FF20 bits 7-2) through the analog mux: a click a
 * character and a two-note chime played by timed loops. Bit 1 of $FF20 is
 * the bit-banger's RS-232 out, which DriveWire uses: every write keeps it.
 */

#include <stdint.h>
#include <string.h>

#include <fujinet-network.h>
#include <fujinet-fuji.h>

#include "../plat.h"
#include "../gen/feeds.h"

#define SCREEN          ((uint8_t *) 0x0400)
#define COLS            32
#define MAST_ROWS       4
#define TOP             MAST_ROWS               /* the first text row */
#define BOTTOM          15                      /* the row being typed */
#define ROW(r)          (SCREEN + (uint16_t) (r) * COLS)

#define GREEN_SPACE     0x60    /* dark on green, a space: the CoCo's CLS */
#define BLACK_SPACE     0x20    /* inverse space: green on black... */
#define SG4             0x80    /* + colour << 4 + the four pixels */
#define SG4_FULL        0x0F
#define SG4_TOP         0x0C    /* the top two pixels: the divider's line */

extern const uint8_t coco_mast[FEED_COUNT][MAST_ROWS * COLS];
extern const uint8_t coco_accent[FEED_COUNT];  /* the feed's SG4 colour, 0-7 */

/* Shared with the IRQ (written in asm below). */
uint16_t tk_frames;
uint8_t  tk_break;              /* BREAK went down since the last look */
uint8_t  tk_blink_en;
uint8_t  tk_blink_ph;
uint8_t *tk_blink_at;           /* where the cursor blinks */
uint8_t  tk_blink_on, tk_blink_off;     /* what it shows, on and off */
uint8_t  tk_chimes;             /* chimes played (the rig counts them) */
uint16_t tk_ticks;

/* For the rig (emu/coco): each text row's kind (C_TITLE, C_WHO, C_BODY, 3
   a divider, $FF blank) and feed, scrolled with the rows: on the screen a
   title and a body look the same. */
#define TEXT_ROWS       (BOTTOM - TOP + 1)
uint8_t  tk_rowc[TEXT_ROWS];
uint8_t  tk_rowf[TEXT_ROWS];
uint16_t tk_rows;               /* rows scrolled in */

static uint8_t cur_feed = 0xFF;
static uint8_t cur_col;
static uint8_t row_kind;        /* the bottom row: 0 text, 1 bar, 2 divider */

/* ---- the IRQ -------------------------------------------------------------- */

interrupt asm void tk_isr(void)
{
    asm {
        lda     $FF03
        bpl     @other
        lda     $FF02           ; clears the field sync flag
        ldd     _tk_frames
        addd    #1
        std     _tk_frames
        ; BREAK: column 2 low, row 6
        lda     #$FB
        sta     $FF02
        lda     $FF00
        bita    #$40
        bne     @nobreak
        lda     #1
        sta     _tk_break
@nobreak
        lda     #$FF
        sta     $FF02
        ; the cursor, every 16 frames
        tst     _tk_blink_en
        beq     @out
        lda     _tk_frames+1
        anda    #15
        bne     @out
        ldx     _tk_blink_at
        lda     _tk_blink_ph
        eora    #1
        sta     _tk_blink_ph
        beq     @off
        lda     _tk_blink_on
        sta     ,x
        bra     @out
@off
        lda     _tk_blink_off
        sta     ,x
        bra     @out
@other
        lda     $FF00           ; the hsync flag (not enabled; clear it anyway)
@out
    }
}

static void irq_init(void)
{
    asm {
        orcc    #$50
        lda     #$7E            ; JMP tk_isr at the RAM vector ($010C)
        sta     $010C
        leax    _tk_isr,pcr
        stx     $010D
        lda     $FF01           ; PIA0 CA1 (hsync) interrupt off
        anda    #$FE
        sta     $FF01
        lda     $FF03           ; CB1 (field sync) on, falling edge
        ora     #$01
        anda    #$FD
        sta     $FF03
        lda     $FF02
        andcc   #$EF            ; IRQ on
    }
}

/* ---- sound ---------------------------------------------------------------- */

static void snd_init(void)
{
    asm {
        lda     $FF01           ; the analog mux: SEL1 = SEL2 = 0, the DAC
        anda    #$F7
        sta     $FF01
        lda     $FF03
        anda    #$F7
        sta     $FF03
        lda     $FF23           ; PIA1 CB2: sound on
        ora     #$08
        sta     $FF23
    }
}

/* A square wave: n half-periods of d loop turns (about 8 cycles a turn at
   0.89 MHz) at a DAC level; bit 1 (RS-232 out) is kept. */
static void tone(uint16_t n, uint16_t d, uint8_t level)
{
    asm {
        lda     $FF20
        anda    #$02
        sta     @keep+1         ; (self-modified: the TX bit to keep)
        ldy     :n
@half
        lda     $FF20
        eora    :level          ; flip between level and 0
        anda    #$FC
@keep
        ora     #0
        sta     $FF20
        ldx     :d
@wait
        leax    -1,x
        bne     @wait
        leay    -1,y
        bne     @half
        lda     $FF20           ; back to 0, the TX bit kept
        anda    #$02
        sta     $FF20
    }
}

void snd_tick(void)
{
    tone(2, 14, 0x60);
    ++tk_ticks;
}

/* Two notes, about 890 and 1330 Hz, 0.12 s and 0.2 s. */
void snd_chime(void)
{
    tone(214, 60, 0xA0);
    tone(530, 39, 0x80);
    ++tk_chimes;
}

/* ---- the screen ----------------------------------------------------------- */

static uint8_t cursor(void)
{
    return (uint8_t) (SG4 | (coco_accent[cur_feed == 0xFF ? 0 : cur_feed] << 4) | SG4_FULL);
}

static void blink_off(void)
{
    tk_blink_en = 0;
    if (cur_col < COLS)
        ROW(BOTTOM)[cur_col] = tk_blink_off;
}

void scr_init(void)
{
    uint8_t i;

    memset(SCREEN, SG4, MAST_ROWS * COLS);
    for (i = TOP; i <= BOTTOM; ++i)
        memset(ROW(i), GREEN_SPACE, COLS);
    memset(tk_rowc, 0xFF, TEXT_ROWS);
    snd_init();
    irq_init();
}

void scr_feed(uint8_t f)
{
    if (f == cur_feed)
        return;
    cur_feed = f;
    memcpy(SCREEN, coco_mast[f], MAST_ROWS * COLS);
}

void scr_newline(void)
{
    blink_off();
    memmove(ROW(TOP), ROW(TOP + 1), (uint16_t) (BOTTOM - TOP) * COLS);
    memset(ROW(BOTTOM), GREEN_SPACE, COLS);
    memmove(tk_rowc, tk_rowc + 1, TEXT_ROWS - 1);
    memmove(tk_rowf, tk_rowf + 1, TEXT_ROWS - 1);
    tk_rowc[TEXT_ROWS - 1] = 0xFF;
    tk_rowf[TEXT_ROWS - 1] = cur_feed;
    ++tk_rows;
    row_kind = 0;
    cur_col = 0;
    tk_blink_off = GREEN_SPACE;
}

/* ASCII to the VDG: '@'-'_' as they are, ' '-'?' + $40 (dark on green);
   clear bit 6 for inverse. Lower case folds to upper. */
static uint8_t vdg(uint8_t ch)
{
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
    else if (ch < ' ' || ch > '_')
        ch = '?';
    return ch < '@' ? (uint8_t) (ch + 0x40) : ch;
}

void scr_putc(char c, uint8_t colour)
{
    uint8_t *row = ROW(BOTTOM);
    uint8_t  v;

    if (cur_col >= COLS)
        return;
    if (colour == C_WHO && cur_col == 0 && row_kind == 0) {
        memset(row, BLACK_SPACE, COLS);         /* the bar */
        row_kind = 1;
        tk_blink_off = BLACK_SPACE;
    }
    v = vdg((uint8_t) c);
    if (row_kind == 1)
        v &= 0xBF;                              /* inverse */
    row[cur_col++] = v;
    if (cur_col < COLS)
        row[cur_col] = cursor();
    tk_rowc[TEXT_ROWS - 1] = colour;
}

void scr_busy(void)
{
    blink_off();
    if (cur_col < COLS)
        ROW(BOTTOM)[cur_col] = cursor();
}

/* A blank row after a post: the divider, a line in the feed's colour with
   the cursor blinking at its left. (pause_row: a newline, then this.) */
void scr_idle(void)
{
    uint8_t *row = ROW(BOTTOM);
    uint8_t  line;

    blink_off();
    if (cur_col == 0 && row_kind == 0) {
        line = (uint8_t) (SG4 | (coco_accent[cur_feed == 0xFF ? 0 : cur_feed] << 4) | SG4_TOP);
        memset(row, line, COLS);
        row_kind = 2;
        tk_blink_off = line;
        tk_rowc[TEXT_ROWS - 1] = 3;
    }
    if (cur_col >= COLS)
        return;
    tk_blink_at = row + cur_col;
    tk_blink_on = cursor();
    tk_blink_ph = 1;
    *tk_blink_at = tk_blink_on;
    tk_blink_en = 1;
}

uint16_t plat_frames(void)
{
    return tk_frames;           /* one ldd: whole */
}

uint8_t plat_quit_key(void)
{
    if (!tk_break)
        return 0;
    tk_break = 0;
    return 1;
}

/* Back to CONFIG: the FujiNet boots it at the next cold start. (Not
   fuji_set_boot_config(1): the firmware's fujiDevice ignores "on".) */
void plat_config(void)
{
    fuji_set_boot_mode(FUJI_BOOT_MODE_CONFIG);
    asm {
        orcc    #$50
        clr     $0071           ; a cold start
        jmp     [$FFFE]
    }
}
