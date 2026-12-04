/*
 * fold.c -- see fold.h.
 *
 * Three layers, each a byte-at-a-time state machine so a value can arrive in
 * pieces of any size:
 *
 *   html_byte()  entities decoded; in FOLD_HTML and FOLD_IMG, tags dropped
 *   utf8_byte()  assembles code points
 *   emit()       a code point folded to ASCII, into the caller's buffer
 *
 * All three come from fujinet-atariage-reader's src/text.c, the HTML layer
 * cut down for a snippet: no line breaks, quotes or image markers.
 *
 * Everything is static: on the 6502, cc65's locals live on a software stack
 * and cost far more than globals.
 */

#include <string.h>

#include "fold.h"

static char    *sbuf;
static uint8_t  slen, smax;
static uint8_t  more;           /* text arrived after the buffer filled */
static uint16_t cp;             /* UTF-8 being assembled */
static uint8_t  cp_need;
static uint8_t  cp_wide;        /* beyond the BMP: dropped (emoji) */
static uint8_t  mode;

/* the HTML layer */
#define H_TEXT      0
#define H_TAG       1
#define H_ENT       2
#define H_BANG      3
#define H_COMMENT   4

static uint8_t  hstate;
static char     hname[12];
static uint8_t  hnlen;
static uint8_t  hclose;
static uint8_t  hin_name;
static char     hquote;
static char     aname[8];
static uint8_t  analen;
static uint8_t  a_keep;         /* this attribute's value goes in alt[] */
static char     alt[150];       /* an <img>'s title= (xkcd's alt text) */
static uint8_t  alt_len;
static uint8_t  dashes;
static char     ent[9];
static uint8_t  elen;
static uint8_t  suppress;       /* inside <script> or <style> */

static void out_char(char c)
{
    if (c == ' ' && (slen == 0 || sbuf[slen - 1] == ' '))
        return;
    if (slen < smax)
        sbuf[slen++] = c;
    else if (c != ' ')
        more = 1;
}

static void out_str(const char *s)
{
    while (*s)
        out_char(*s++);
}

/* Latin-1 U+00C0-U+00FF and Latin Extended-A U+0100-U+017F without their
   accents. */
static const char latin1[] =
    "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPs"
    "aaaaaaaceeeeiiiidnooooo/ouuuuypy";
static const char latin_ext_a[] =
    "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGg"
    "GgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlL"
    "lLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSs"
    "SsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";

/* A code point, folded to ASCII. */
static void emit(uint16_t c)
{
    if (c < 0x80) {
        if (c <= ' ') {
            out_char(' ');
            return;
        }
        if (c == 0x7F)
            return;
        out_char((char) c);
        return;
    }
    if (c >= 0xC0 && c <= 0xFF) {
        out_char(latin1[c - 0xC0]);
        return;
    }
    if (c >= 0x100 && c <= 0x17F) {
        out_char(latin_ext_a[c - 0x100]);
        return;
    }
    switch (c) {
    case 0xA0:                          /* no-break space */
    case 0x2002: case 0x2003: case 0x2009: case 0x202F:
        out_char(' ');
        return;
    case 0x200B: case 0x200C: case 0x200D: case 0xFE0F: case 0xFEFF:
        return;                         /* invisible */
    case 0x2022: case 0xB7:
        out_char('*');
        return;
    case 0x2018: case 0x2019: case 0x2032: case 0xB4:
        out_char('\'');
        return;
    case 0x201C: case 0x201D: case 0x2033: case 0xAB: case 0xBB:
        out_char('"');
        return;
    case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014:
    case 0x2015: case 0x2212:
        out_char('-');
        return;
    case 0x2026:
        out_str("...");
        return;
    case 0xA9:
        out_str("(c)");
        return;
    case 0xAE:
        out_str("(r)");
        return;
    case 0x2122:
        out_str("(tm)");
        return;
    case 0xB0:
        out_str(" deg");
        return;
    case 0xBD:
        out_str("1/2");
        return;
    case 0xD7:
        out_char('x');
        return;
    case 0x2192:
        out_str("->");
        return;
    case 0x2190:
        out_str("<-");
        return;
    }
    out_char('?');
}

static void utf8_byte(uint8_t c)
{
    if (c < 0x80) {
        cp_need = 0;
        emit(c);
        return;
    }
    if ((c & 0xC0) == 0x80) {
        if (!cp_need)
            return;                     /* stray continuation */
        cp = (cp << 6) | (c & 0x3F);
        if (--cp_need == 0 && !cp_wide)
            emit(cp);
        return;
    }
    cp_wide = 0;
    if ((c & 0xE0) == 0xC0) {
        cp = c & 0x1F;
        cp_need = 1;
    } else if ((c & 0xF0) == 0xE0) {
        cp = c & 0x0F;
        cp_need = 2;
    } else {
        cp = 0;
        cp_wide = 1;
        cp_need = 3;
    }
}

static uint8_t is_name(const char *n)
{
    return strcmp(hname, n) == 0;
}

static void html_byte(char c);

/* A tag ended. Block-level tags are a space between words; inline ones
   (<a>, <em>...) are nothing. */
static void html_tag(void)
{
    uint8_t i;

    if (mode == FOLD_IMG) {
        if (is_name("img") && alt_len) {
            suppress = 0;
            out_char(' ');
            for (i = 0; i < alt_len; ++i)
                html_byte(alt[i]);      /* its own entities */
            hstate = H_TEXT;
            suppress = 1;
        }
        return;
    }
    if (is_name("script") || is_name("style")) {
        suppress = !hclose;
        return;
    }
    if (is_name("p") || is_name("br") || is_name("div") || is_name("li") ||
        is_name("ul") || is_name("ol") || is_name("blockquote") ||
        is_name("pre") || is_name("tr") || is_name("td") || is_name("th") ||
        is_name("table") || is_name("hr") || is_name("figure") ||
        is_name("figcaption") ||
        (hname[0] == 'h' && hname[1] >= '1' && hname[1] <= '6' && !hname[2]))
        out_char(' ');
}

/* An attribute's name ended with '=': is its value worth keeping? */
static void attr_name(void)
{
    aname[analen] = 0;
    a_keep = mode == FOLD_IMG && !strcmp(aname, "title");
    if (a_keep)
        alt_len = 0;
}

static void ent_decode(void)
{
    uint16_t v;
    uint8_t  i;
    char     c;

    ent[elen] = 0;
    if (ent[0] == '#') {
        v = 0;
        if (ent[1] == 'x' || ent[1] == 'X') {
            for (i = 2; i < elen; ++i) {
                c = ent[i];
                v <<= 4;
                if (c >= '0' && c <= '9')
                    v += c - '0';
                else if ((c | 0x20) >= 'a' && (c | 0x20) <= 'f')
                    v += (c | 0x20) - 'a' + 10;
            }
        } else
            for (i = 1; i < elen; ++i)
                v = v * 10 + (uint8_t) (ent[i] - '0');
        emit(v);
        return;
    }
    if (!strcmp(ent, "amp"))
        emit('&');
    else if (!strcmp(ent, "lt"))
        emit('<');
    else if (!strcmp(ent, "gt"))
        emit('>');
    else if (!strcmp(ent, "quot"))
        emit('"');
    else if (!strcmp(ent, "apos"))
        emit('\'');
    else if (!strcmp(ent, "nbsp"))
        emit(' ');
    else if (!strcmp(ent, "hellip"))
        emit(0x2026);
    else if (!strcmp(ent, "mdash") || !strcmp(ent, "ndash"))
        emit('-');
    else if (!strcmp(ent, "lsquo") || !strcmp(ent, "rsquo"))
        emit('\'');
    else if (!strcmp(ent, "ldquo") || !strcmp(ent, "rdquo"))
        emit('"');
    else if (!strcmp(ent, "bull"))
        emit(0x2022);
    else if (!strcmp(ent, "copy"))
        emit(0xA9);
    else if (!strcmp(ent, "reg"))
        emit(0xAE);
    else if (!strcmp(ent, "trade"))
        emit(0x2122);
    else if (!strcmp(ent, "times"))
        emit(0xD7);
    else
        emit('?');
}

static void html_byte(char c)
{
    uint8_t i;

    switch (hstate) {
    case H_TEXT:
        if (c == '<' && mode >= FOLD_HTML) {
            hstate = H_TAG;
            hnlen = 0;
            hname[0] = 0;
            hclose = 0;
            hin_name = 1;
            hquote = 0;
            analen = 0;
            a_keep = 0;
            alt_len = 0;
            return;
        }
        if (c == '&') {
            hstate = H_ENT;
            elen = 0;
            return;
        }
        if (!suppress)
            utf8_byte((uint8_t) c);
        return;

    case H_TAG:
        if (hquote) {
            if (c == hquote) {
                hquote = 0;
                a_keep = 0;
                analen = 0;
            } else if (a_keep && alt_len < sizeof(alt))
                alt[alt_len++] = c;
            return;
        }
        if (c == '>') {
            hstate = H_TEXT;
            html_tag();
            return;
        }
        if (hin_name) {
            if (c == '/' && hnlen == 0) {
                hclose = 1;
                return;
            }
            if (c == '!' && hnlen == 0 && !hclose) {
                hstate = H_BANG;
                dashes = 0;
                return;
            }
            if (hnlen == 0 && !hclose && !((c | 0x20) >= 'a' && (c | 0x20) <= 'z')) {
                /* "1 < 2": not a tag after all */
                hstate = H_TEXT;
                if (!suppress)
                    utf8_byte('<');
                html_byte(c);
                return;
            }
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9')) {
                if (hnlen < sizeof(hname) - 1) {
                    hname[hnlen++] = (char) (c | 0x20);
                    hname[hnlen] = 0;
                }
                return;
            }
            hin_name = 0;
        }
        if (c == '"' || c == '\'') {
            hquote = c;
            return;
        }
        if (c == '=') {
            attr_name();
            return;
        }
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '/') {
            analen = 0;
            a_keep = 0;
            return;
        }
        if (analen < sizeof(aname) - 1)
            aname[analen++] = (char) (c | 0x20);
        return;

    case H_BANG:
        if (c == '-') {
            if (++dashes == 2) {
                hstate = H_COMMENT;
                dashes = 0;
            }
            return;
        }
        hstate = c == '>' ? H_TEXT : H_TAG;     /* <!DOCTYPE ...>, CDATA */
        hin_name = 0;
        return;

    case H_COMMENT:
        if (c == '-')
            ++dashes;
        else if (c == '>' && dashes >= 2)
            hstate = H_TEXT;
        else
            dashes = 0;
        return;

    case H_ENT:
        if (c == ';') {
            hstate = H_TEXT;
            if (!suppress)
                ent_decode();
            return;
        }
        if (elen < sizeof(ent) - 1 &&
            ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
             (c >= '0' && c <= '9') || c == '#')) {
            ent[elen++] = c;
            return;
        }
        /* not an entity after all: a bare '&' */
        hstate = H_TEXT;
        if (!suppress) {
            emit('&');
            for (i = 0; i < elen; ++i)
                emit((uint8_t) ent[i]);
        }
        html_byte(c);
        return;
    }
}

void fold_begin(char *dst, uint8_t max, uint8_t m)
{
    sbuf = dst;
    smax = max;
    slen = 0;
    more = 0;
    cp_need = 0;
    mode = m;
    hstate = H_TEXT;
    suppress = m == FOLD_IMG;
}

void fold_put(const char *buf, uint16_t len)
{
    uint8_t c;

    while (len--) {
        c = (uint8_t) *buf++;
        if (c == 0xFF)                  /* the parser's line ending */
            continue;
        if (mode == FOLD_PLAIN)
            utf8_byte(c);
        else
            html_byte((char) c);
    }
}

uint8_t fold_end(void)
{
    uint8_t i;

    if (hstate == H_ENT && !suppress) {     /* a bare '&' at the very end */
        emit('&');
        for (i = 0; i < elen; ++i)
            emit((uint8_t) ent[i]);
    }
    hstate = H_TEXT;
    while (slen && sbuf[slen - 1] == ' ')
        --slen;
    sbuf[slen] = 0;
    return more;
}

uint8_t fold_full(void)
{
    return slen >= smax;
}

void ellipsize(char *s, uint8_t max)
{
    uint8_t n = (uint8_t) strlen(s);
    uint8_t cut;

    if (max < 3)
        return;
    if (n > max - 3)
        n = max - 3;
    /* back to the last space, unless that loses more than half */
    cut = n;
    while (cut && s[cut] && s[cut] != ' ' && s[cut - 1] != ' ')
        --cut;
    if (cut < n / 2)
        cut = n;
    while (cut && strchr(" ,;:-", s[cut - 1]))
        --cut;
    strcpy(s + cut, "...");
}

static char    rowbuf[WRAP_W + 4];

uint8_t wrap(const char *s, char rows[][WRAP_W + 1], uint8_t max)
{
    uint8_t n = 0;
    uint8_t len, brk;

    for (;;) {
        while (*s == ' ')
            ++s;
        if (!*s || n == max)
            break;
        len = (uint8_t) strlen(s) > WRAP_W ? WRAP_W : (uint8_t) strlen(s);
        if (s[len] && s[len] != ' ') {
            /* mid-word: break at the row's last space, if it has one */
            brk = len;
            while (brk && s[brk] != ' ')
                --brk;
            if (brk)
                len = brk;
        }
        memcpy(rows[n], s, len);
        rows[n][len] = 0;
        while (len && rows[n][len - 1] == ' ')
            rows[n][--len] = 0;
        s += len;
        ++n;
    }
    while (*s == ' ')
        ++s;
    if (*s && n) {
        /* more than fits: the last row ends "..." */
        strcpy(rowbuf, rows[n - 1]);
        strcat(rowbuf, " ");
        ellipsize(rowbuf, WRAP_W);
        strcpy(rows[n - 1], rowbuf);
    }
    return n;
}

void link_host(const char *link, char *out, uint8_t max)
{
    const char *p = strstr(link, "://");
    uint8_t     n = 0;

    out[0] = 0;
    if (!p || max < 3)
        return;
    p += 3;
    if (!strncmp(p, "www.", 4))
        p += 4;
    out[n++] = '(';
    while (*p && *p != '/' && *p != ':' && *p != '?' && n < max - 1)
        out[n++] = *p++;
    out[n++] = ')';
    out[n] = 0;
    if (n == 2)
        out[0] = 0;
}

void cut_source(char *title)
{
    char   *p = title;
    char   *last = 0;
    uint8_t n;

    while ((p = strstr(p, " - ")) != 0) {
        last = p;
        p += 3;
    }
    if (!last || last == title)
        return;
    /* "Supernote Manta - Lifehacker - Lifehacker": the source twice */
    n = (uint8_t) strlen(last);         /* " - Lifehacker" */
    *last = 0;                          /* last + 1 is "- Lifehacker" still */
    p = title + strlen(title);
    if (p - title > n && p[-n] == ' ' && !strncmp(p - n + 1, last + 1, n - 1))
        p[-n] = 0;
}

/* CRC-16/CCITT: two links that differ only in a few digits (comment ids)
   always differ here. */
static const uint16_t crc_table[256] = {
    0x0000, 0x1021, 0x2042, 0x3063, 0x4084, 0x50A5, 0x60C6, 0x70E7,
    0x8108, 0x9129, 0xA14A, 0xB16B, 0xC18C, 0xD1AD, 0xE1CE, 0xF1EF,
    0x1231, 0x0210, 0x3273, 0x2252, 0x52B5, 0x4294, 0x72F7, 0x62D6,
    0x9339, 0x8318, 0xB37B, 0xA35A, 0xD3BD, 0xC39C, 0xF3FF, 0xE3DE,
    0x2462, 0x3443, 0x0420, 0x1401, 0x64E6, 0x74C7, 0x44A4, 0x5485,
    0xA56A, 0xB54B, 0x8528, 0x9509, 0xE5EE, 0xF5CF, 0xC5AC, 0xD58D,
    0x3653, 0x2672, 0x1611, 0x0630, 0x76D7, 0x66F6, 0x5695, 0x46B4,
    0xB75B, 0xA77A, 0x9719, 0x8738, 0xF7DF, 0xE7FE, 0xD79D, 0xC7BC,
    0x48C4, 0x58E5, 0x6886, 0x78A7, 0x0840, 0x1861, 0x2802, 0x3823,
    0xC9CC, 0xD9ED, 0xE98E, 0xF9AF, 0x8948, 0x9969, 0xA90A, 0xB92B,
    0x5AF5, 0x4AD4, 0x7AB7, 0x6A96, 0x1A71, 0x0A50, 0x3A33, 0x2A12,
    0xDBFD, 0xCBDC, 0xFBBF, 0xEB9E, 0x9B79, 0x8B58, 0xBB3B, 0xAB1A,
    0x6CA6, 0x7C87, 0x4CE4, 0x5CC5, 0x2C22, 0x3C03, 0x0C60, 0x1C41,
    0xEDAE, 0xFD8F, 0xCDEC, 0xDDCD, 0xAD2A, 0xBD0B, 0x8D68, 0x9D49,
    0x7E97, 0x6EB6, 0x5ED5, 0x4EF4, 0x3E13, 0x2E32, 0x1E51, 0x0E70,
    0xFF9F, 0xEFBE, 0xDFDD, 0xCFFC, 0xBF1B, 0xAF3A, 0x9F59, 0x8F78,
    0x9188, 0x81A9, 0xB1CA, 0xA1EB, 0xD10C, 0xC12D, 0xF14E, 0xE16F,
    0x1080, 0x00A1, 0x30C2, 0x20E3, 0x5004, 0x4025, 0x7046, 0x6067,
    0x83B9, 0x9398, 0xA3FB, 0xB3DA, 0xC33D, 0xD31C, 0xE37F, 0xF35E,
    0x02B1, 0x1290, 0x22F3, 0x32D2, 0x4235, 0x5214, 0x6277, 0x7256,
    0xB5EA, 0xA5CB, 0x95A8, 0x8589, 0xF56E, 0xE54F, 0xD52C, 0xC50D,
    0x34E2, 0x24C3, 0x14A0, 0x0481, 0x7466, 0x6447, 0x5424, 0x4405,
    0xA7DB, 0xB7FA, 0x8799, 0x97B8, 0xE75F, 0xF77E, 0xC71D, 0xD73C,
    0x26D3, 0x36F2, 0x0691, 0x16B0, 0x6657, 0x7676, 0x4615, 0x5634,
    0xD94C, 0xC96D, 0xF90E, 0xE92F, 0x99C8, 0x89E9, 0xB98A, 0xA9AB,
    0x5844, 0x4865, 0x7806, 0x6827, 0x18C0, 0x08E1, 0x3882, 0x28A3,
    0xCB7D, 0xDB5C, 0xEB3F, 0xFB1E, 0x8BF9, 0x9BD8, 0xABBB, 0xBB9A,
    0x4A75, 0x5A54, 0x6A37, 0x7A16, 0x0AF1, 0x1AD0, 0x2AB3, 0x3A92,
    0xFD2E, 0xED0F, 0xDD6C, 0xCD4D, 0xBDAA, 0xAD8B, 0x9DE8, 0x8DC9,
    0x7C26, 0x6C07, 0x5C64, 0x4C45, 0x3CA2, 0x2C83, 0x1CE0, 0x0CC1,
    0xEF1F, 0xFF3E, 0xCF5D, 0xDF7C, 0xAF9B, 0xBFBA, 0x8FD9, 0x9FF8,
    0x6E17, 0x7E36, 0x4E55, 0x5E74, 0x2E93, 0x3EB2, 0x0ED1, 0x1EF0,
};

uint16_t hash_put(uint16_t h, const char *buf, uint16_t len)
{
    uint8_t c;

    while (len--) {
        c = (uint8_t) *buf++;
        if (c == 0xFF || c == '\r' || c == '\n')
            continue;                   /* line endings, whichever */
        h = (uint16_t) (h << 8) ^ crc_table[(uint8_t) (h >> 8) ^ c];
    }
    return h;
}
