/*
 * scr.c -- plat.h on the Coleco Adam: the TMS9918A in Graphics II.
 *
 *   rows 0-4    the feed's masthead: a 256 x 40 picture, two colours to
 *               each 8-pixel run (gen/mast.c, from tools/tmsmast.py)
 *   rows 5-23   the posts, 32 columns in the Adam's own font (bold), each row in
 *               the colours of its feed's card (bg; title, author or time,
 *               body; the cursor), which it keeps as it scrolls up
 *
 * Graphics II gives each third of the screen (8 rows) its own 256
 * characters, each with its own 8 pattern bytes and 8 colour bytes. Text is
 * drawn through a cache a third: a character is a glyph in a colour, made
 * once in a free slot of the third, and shared by every cell that shows
 * it. A new row scrolls in by writing the name table that isn't shown, then
 * showing it at the next frame (R2): the rows that move into another third
 * take that third's slots, made before the switch in slots nobody shows, so
 * nothing on the screen changes until it all does. A slot let go stays
 * unused until after the switch, as the old name table still shows it.
 *
 * The cursor's blink is the NMI's (vdp.asm), so it blinks on while the
 * ticker waits on AdamNet. ESCAPE (the keyboard, read through EOS in the
 * background) goes back to CONFIG.
 */

#include <stdint.h>
#include <string.h>

#include <eos.h>
#undef FNLIB_VERSION_FULL       /* mekkogx's -D, which fujinet-version.h redefines */
#include <fujinet-fuji.h>

#include "../plat.h"
#include "../gen/feeds.h"
#include "adam.h"

#define COLS            32
#define TOP             5               /* the first text row */
#define TEXT_ROWS       19
#define BOTTOM          (TEXT_ROWS - 1) /* the row being typed (a text row) */
#define MAST_SLOTS      160             /* third 0's first 160: the masthead */
#define MAST_BYTES      (MAST_SLOTS * 8)

#define NONE            0xFF            /* no slot (slot 255 is never used) */
#define BUCKETS         64
#define G_SPACE         0
#define G_CURSOR        96              /* after ASCII ' '-DEL */
#define BLACK           1
#define KEY_ESCAPE      0x1B

/* each feed's card: bg, title, who, body, cursor (TMS colours) */
#define CARD_BG         0
#define CARD_CURSOR     4
extern const uint8_t adam_card[FEED_COUNT][5];
extern const uint8_t *const adam_mast[FEED_COUNT];    /* LZ: patterns, colours */
extern uint8_t font_8x8_coleco_adam_system[];          /* ' '-DEL, 8 bytes each */

/* The Adam's font is 5 pixels wide in 8: made bold (a pixel more to the
   right of each), it reads better on a TV and fills the row more. */
static uint8_t bold[96 * 8];
static const uint8_t cursor_pat[8] = {
    0xFC, 0xFC, 0xFC, 0xFC, 0xFC, 0xFC, 0xFC, 0x00,    /* a bold glyph's box */
};

/* The text, as the rig (emu/adam/screen.py) reads it too: each row's glyphs
   (G_* or ASCII - 32), colours (ink << 4 | bg), and the slot each cell shows
   in its row's third. tk_rowc is each row's kind (C_TITLE, C_WHO, C_BODY,
   3 a pause row, $FF blank), tk_rowf its feed. */
uint8_t  tk_text[TEXT_ROWS][COLS];
uint8_t  tk_col[TEXT_ROWS][COLS];
static uint8_t sh_s[TEXT_ROWS][COLS];
uint8_t  tk_rowc[TEXT_ROWS];
uint8_t  tk_rowf[TEXT_ROWS];
uint16_t tk_rows;               /* rows scrolled in */
uint16_t tk_chimes, tk_ticks;
uint16_t tk_front;              /* the name table shown */
uint16_t tk_reclaimed;          /* slots taken from rows still shown (a glitch) */
uint8_t  tk_upd;                /* odd while a new row or a character goes in:
                                   the rig's dump then doesn't match the shadow */

static uint8_t cur_feed = 0xFF;
static uint8_t cur_col;
static uint8_t cur_slot = NONE; /* the cursor's slot in third 2, held */
static uint8_t cur_at;          /* the column it shows at */

/* ---- the glyph cache: a (glyph, colour) pair to a slot, a third ---------- */

static uint8_t key_g[3][256], key_c[3][256], gen[3][256], hnext[3][256];
static uint16_t ref[3][256];    /* 16 bits: 8 blank rows share one slot */
static uint8_t head[3][BUCKETS];
static uint8_t fresh[3];        /* the next slot never used */
static uint8_t hand[3];         /* where the search for an idle slot goes on */
static uint8_t cur_gen;         /* name tables shown so far, mod 256 */

static uint8_t bucket(uint8_t g, uint8_t c)
{
    return (uint8_t) ((g ^ (c << 1) ^ (c >> 3)) & (BUCKETS - 1));
}

static void cache_init(void)
{
    memset(head, NONE, sizeof(head));
    memset(ref, 0, sizeof(ref));
    fresh[0] = MAST_SLOTS;
    fresh[1] = 0;
    fresh[2] = 0;
    hand[0] = MAST_SLOTS;
    hand[1] = 0;
    hand[2] = 0;
}

/* An unused slot: one never used, else one nobody refers to and the shown
   name table doesn't show (let go before the last switch), else (never
   seen: it takes every cell of a third having its own) one let go since. */
static uint8_t idle_slot(uint8_t t)
{
    uint8_t lo = t ? 0 : MAST_SLOTS;
    uint8_t n = (uint8_t) (NONE - lo);
    uint8_t s, i, pass, p, *chain;

    if (fresh[t] < NONE)
        return fresh[t]++;
    s = hand[t];
    for (pass = 0; pass < 2; ++pass) {
        for (i = 0; i < n; ++i) {
            /* (sccz80 calls `++s >= NONE' always false, a uint8_t's
               range being 0-255) */
            if (s >= NONE - 1)
                s = lo;
            else
                ++s;
            if (!ref[t][s] && (pass || gen[t][s] != cur_gen)) {
                hand[t] = s;
                if (pass)
                    ++tk_reclaimed;
                /* out of its old pair's chain */
                chain = &head[t][bucket(key_g[t][s], key_c[t][s])];
                for (p = *chain; p != s; p = hnext[t][p])
                    chain = &hnext[t][p];
                *chain = hnext[t][s];
                return s;
            }
        }
    }
    return lo;                  /* all 255 shown at once: can't happen */
}

/* The slot showing glyph g in colour c in third t, held once more. */
static uint8_t get(uint8_t t, uint8_t g, uint8_t c)
{
    uint8_t b, s;
    uint16_t at;

    if (g == G_SPACE)
        c &= 0x0F;              /* a blank is its background */
    b = bucket(g, c);
    for (s = head[t][b]; s != NONE; s = hnext[t][s])
        if (key_g[t][s] == g && key_c[t][s] == c) {
            ++ref[t][s];
            return s;
        }
    s = idle_slot(t);
    key_g[t][s] = g;
    key_c[t][s] = c;
    ref[t][s] = 1;
    hnext[t][s] = head[t][b];
    head[t][b] = s;
    at = (uint16_t) t * VR_THIRD + (uint16_t) s * 8;
    va_addr = VR_PAT + at;
    va_src = g == G_CURSOR ? cursor_pat : bold + (uint16_t) g * 8;
    va_len = 8;
    va_write();
    va_addr = VR_COL + at;
    va_val = c;
    va_fill();
    return s;
}

static void let_go(uint8_t t, uint8_t s)
{
    if (ref[t][s] && !--ref[t][s])
        gen[t][s] = cur_gen;
}

/* ---- the screen ----------------------------------------------------------- */

static uint8_t third(uint8_t row)
{
    return (uint8_t) ((row + TOP) >> 3);
}

static uint16_t name_at(uint16_t table, uint8_t row, uint8_t col)
{
    return table + (uint16_t) (row + TOP) * COLS + col;
}

static void name_put(uint8_t row, uint8_t col, uint8_t s)
{
    va_addr = name_at(tk_front, row, col);
    va_src = &s;
    va_len = 1;
    va_write();
}

static void reg(uint8_t r, uint8_t v)
{
    va_addr = r;
    va_val = v;
    vdp_reg();
}

static uint8_t bg_now(void)
{
    return cur_feed == 0xFF ? BLACK : adam_card[cur_feed][CARD_BG];
}

/* Take the cursor off the screen: its cell shows what's under it again. */
static void cursor_off(void)
{
    tk_blink_en = 0;
    if (cur_slot == NONE)
        return;
    name_put(BOTTOM, cur_at, sh_s[BOTTOM][cur_at]);
    let_go(2, cur_slot);
    cur_slot = NONE;
}

/* The cursor at cur_col, steady (blink 0) or blinking. */
static void cursor_on(uint8_t blink)
{
    uint8_t c;

    cursor_off();
    if (cur_col >= COLS)
        return;
    c = (uint8_t) (adam_card[cur_feed == 0xFF ? 0 : cur_feed][CARD_CURSOR] << 4 |
                   (tk_col[BOTTOM][cur_col] & 0x0F));
    cur_slot = get(2, G_CURSOR, c);
    cur_at = cur_col;
    name_put(BOTTOM, cur_at, cur_slot);
    if (blink) {
        tk_blink_at = name_at(tk_front, BOTTOM, cur_at);
        tk_blink_on = cur_slot;
        tk_blink_off = sh_s[BOTTOM][cur_at];
        tk_blink_ph = 1;
        tk_blink_en = 1;
    }
}

/* Row `row' to blanks in background bg, in its third's slots. */
static void blank_row(uint8_t row, uint8_t bg)
{
    uint8_t t = third(row), s, x;

    s = get(t, G_SPACE, bg);
    ref[t][s] += COLS - 1;
    for (x = 0; x < COLS; ++x) {
        tk_text[row][x] = G_SPACE;
        tk_col[row][x] = bg;
        sh_s[row][x] = s;
    }
    tk_rowc[row] = 0xFF;
}

/* Row `row' came from third `from': its cells take slots in its own. */
static void cross(uint8_t row, uint8_t from)
{
    uint8_t t = third(row), x, s;

    for (x = 0; x < COLS; ++x) {
        s = get(t, tk_text[row][x], tk_col[row][x]);
        let_go(from, sh_s[row][x]);
        sh_s[row][x] = s;
    }
}

static uint8_t names[TEXT_ROWS * COLS];

/* The text rows' slots into name table `table'. */
static void names_out(uint16_t table)
{
    memcpy(names, sh_s, sizeof(names));
    va_addr = table + TOP * COLS;
    va_src = names;
    va_len = sizeof(names);
    va_write();
}

void scr_init(void)
{
    uint16_t i;

    /* Booted from CONFIG, the VDP's interrupt can be up already: EOS reads
       the boot block with the SmartWriter ROM paged in, whose NMI handler
       leaves the status unread, and no NMI comes again until it is read. */
    vdp_catch_up();
    reg(1, 0x80);               /* 16K, the display and its interrupt off */
    snd_init();
    reg(0, 0x02);               /* Graphics II */
    reg(2, 0x06);               /* names at 1800h */
    reg(3, 0xFF);               /* colours at 2000h, all three thirds */
    reg(4, 0x03);               /* patterns at 0000h, all three thirds */
    reg(5, 0x36);               /* sprites at 1B00h */
    reg(6, 0x07);
    reg(7, BLACK);              /* the border */
    va_addr = 0;
    va_len = 0x4000;
    va_val = 0;
    va_fill();
    va_addr = VR_SAT;
    va_len = 1;
    va_val = 0xD0;              /* no sprites */
    va_fill();

    for (i = 0; i < sizeof(bold); ++i)
        bold[i] = (uint8_t) (font_8x8_coleco_adam_system[i] | font_8x8_coleco_adam_system[i] >> 1);
    cache_init();
    for (i = 0; i < TEXT_ROWS; ++i)
        blank_row(i, BLACK);
    for (i = 0; i < MAST_SLOTS; ++i)
        names[i] = (uint8_t) i;
    va_src = names;
    va_len = MAST_SLOTS;
    va_addr = VR_NAME_A;
    va_write();
    va_addr = VR_NAME_B;
    va_write();
    names_out(VR_NAME_A);
    names_out(VR_NAME_B);
    tk_front = VR_NAME_A;

    eos_start_read_keyboard();
    reg(1, 0xE0);               /* the display and the frame interrupt on */
}

static uint8_t mast[MAST_BYTES * 2];

void scr_feed(uint8_t f)
{
    uint8_t r;

    if (f == cur_feed)
        return;
    cur_feed = f;
    lz_src = adam_mast[f];
    lz_dst = mast;
    unlz();
    /* a row of characters at a time, its patterns and then its colours */
    va_len = 256;
    for (r = 0; r < MAST_SLOTS / 32; ++r) {
        va_addr = VR_PAT + (uint16_t) r * 256;
        va_src = mast + (uint16_t) r * 256;
        va_write();
        va_addr = VR_COL + (uint16_t) r * 256;
        va_src = mast + MAST_BYTES + (uint16_t) r * 256;
        va_write();
    }
}

void scr_newline(void)
{
    uint16_t back = tk_front == VR_NAME_A ? VR_NAME_B : VR_NAME_A;
    uint16_t f;
    uint8_t  x;

    ++tk_upd;
    cursor_off();
    for (x = 0; x < COLS; ++x)
        let_go(0, sh_s[0][x]);
    memmove(tk_text[0], tk_text[1], BOTTOM * COLS);
    memmove(tk_col[0], tk_col[1], BOTTOM * COLS);
    memmove(sh_s[0], sh_s[1], BOTTOM * COLS);
    memmove(tk_rowc, tk_rowc + 1, BOTTOM);
    memmove(tk_rowf, tk_rowf + 1, BOTTOM);
    cross(8 - TOP - 1, 1);      /* screen row 8 is 7 now: third 1 to 0 */
    cross(16 - TOP - 1, 2);     /* 16 is 15: third 2 to 1 */
    blank_row(BOTTOM, bg_now());
    tk_rowf[BOTTOM] = cur_feed;
    names_out(back);

    /* show it in the frame's blank */
    f = frame_count;
    while (frame_count == f)
        ;
    reg(2, back == VR_NAME_A ? 0x06 : 0x07);
    tk_front = back;
    ++cur_gen;
    ++tk_rows;
    cur_col = 0;
    ++tk_upd;
}

/* ASCII to a glyph: the font has ' ' to DEL; anything else is '?'. */
static uint8_t glyph(uint8_t ch)
{
    if (ch < ' ' || ch > '~')
        ch = '?';
    return (uint8_t) (ch - ' ');
}

void scr_putc(char ch, uint8_t colour)
{
    uint8_t g, c, s;

    if (cur_col >= COLS)
        return;
    ++tk_upd;
    cursor_off();
    g = glyph((uint8_t) ch);
    c = (uint8_t) (adam_card[cur_feed][1 + colour] << 4 | (tk_col[BOTTOM][cur_col] & 0x0F));
    s = get(2, g, c);
    let_go(2, sh_s[BOTTOM][cur_col]);
    sh_s[BOTTOM][cur_col] = s;
    tk_text[BOTTOM][cur_col] = g;
    tk_col[BOTTOM][cur_col] = c;
    name_put(BOTTOM, cur_col, s);
    tk_rowc[BOTTOM] = colour;
    ++cur_col;
    cursor_on(0);
    ++tk_upd;
}

void scr_busy(void)
{
    cursor_on(0);
}

/* A blank row after a post: the cursor blinks at its left. */
void scr_idle(void)
{
    if (cur_col == 0 && tk_rowc[BOTTOM] == 0xFF)
        tk_rowc[BOTTOM] = 3;
    cursor_on(1);
}

void snd_tick(void)
{
    snd_tick_n = 1;
    ++tk_ticks;
}

void snd_chime(void)
{
    snd_chime_i = 0;
    ++tk_chimes;
}

uint16_t plat_frames(void)
{
    return frame_count;         /* one LD HL,(nn): whole */
}

/* ESCAPE: EOS reads the keyboard in the background; a read that finished
   (anything but 0 or 1) is asked for again. Once a frame is plenty. */
uint8_t plat_quit_key(void)
{
    static uint16_t last;
    uint8_t k;

    if (frame_count == last)
        return 0;
    last = frame_count;
    k = eos_end_read_keyboard();
    if (k <= 1)
        return 0;
    eos_start_read_keyboard();
    return k == KEY_ESCAPE;
}

/* Back to CONFIG: the FujiNet boots it at the cold start. (Not
   fuji_set_boot_config(1): the firmware's fujiDevice ignores "on".) The
   start is EOS's own (eos_init: OS7 and RAM paged in, AdamNet polled, the
   boot block read), as CONFIG boots a disk; a jump to 0 in the SmartWriter
   ROM hung in adamcore, after wiping some of the VRAM. */
void plat_config(void)
{
    fuji_set_boot_mode(FUJI_BOOT_MODE_CONFIG);
    snd_init();
    reg(1, 0x80);               /* the display and its interrupt off */
    eos_init();
    adam_reboot();              /* (it doesn't come back) */
}
