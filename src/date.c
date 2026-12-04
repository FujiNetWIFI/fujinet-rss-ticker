/*
 * date.c -- see date.h.
 *
 * Everything is static: on the 6502, cc65's locals live on a software stack
 * and cost far more than globals.
 */

#include <string.h>

#include "date.h"

/* CMOC multiplies a byte by a small constant in 8 bits, and says nothing:
   widen first there (cc65's text is left as it was). */
#ifdef _CMOC_VERSION_
#define W16(x)      ((uint16_t) (x))
#else
#define W16(x)      (x)
#endif

static const char *p;
static uint16_t    year;
static uint8_t     mon, day, hh, mm, ss;
static int16_t     off;             /* the zone, minutes east of UTC */

/* Days before each month, in a common year. */
static const uint16_t mdays[12] = {
    0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334
};

static const char months[] = "janfebmaraprmayjunjulaugsepoctnovdec";

/* US zones RFC 822 names, and their offsets in hours west. */
static const char zones[] = "estedtcstcdtmstmdtpstpdt";
static const uint8_t zone_west[] = { 5, 4, 6, 5, 7, 6, 8, 7 };

static uint8_t is_digit(char c)
{
    return c >= '0' && c <= '9';
}

static void skip_space(void)
{
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ',')
        ++p;
}

/* Up to max digits at p; 0xFFFF if there are none. */
static uint16_t number(uint8_t max)
{
    uint16_t v = 0;
    uint8_t  n = 0;

    while (n < max && is_digit(*p)) {
        v = v * 10 + (uint8_t) (*p++ - '0');
        ++n;
    }
    return n ? v : 0xFFFF;
}

static char lower(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char) (c | 0x20) : c;
}

/* "hh:mm[:ss[.fff]]" */
static uint8_t hms(void)
{
    uint16_t v;

    v = number(2);
    if (v > 23 || *p != ':')
        return 0;
    hh = (uint8_t) v;
    ++p;
    v = number(2);
    if (v > 59)
        return 0;
    mm = (uint8_t) v;
    ss = 0;
    if (*p == ':') {
        ++p;
        v = number(2);
        if (v > 60)
            return 0;
        ss = (uint8_t) v;
        if (*p == '.' || *p == ',') {
            ++p;
            while (is_digit(*p))
                ++p;
        }
    }
    return 1;
}

/* "Z", "+hhmm", "-hh:mm", "GMT", "EST"...; nothing means UTC. */
static uint8_t zone(void)
{
    uint16_t h, m;
    char     sign;
    uint8_t  i;
    char     z[3];

    off = 0;
    skip_space();
    sign = *p;
    if (sign == '+' || sign == '-') {
        ++p;
        h = number(2);
        if (h > 23)
            return 0;
        if (*p == ':')
            ++p;
        m = number(2);
        if (m == 0xFFFF)
            m = 0;
        if (m > 59)
            return 0;
        off = (int16_t) (h * 60 + m);
        if (sign == '-')
            off = -off;
        return 1;
    }
    if (!*p || lower(*p) == 'z' || lower(*p) == 'g' || lower(*p) == 'u')
        return 1;                       /* Z, GMT, UT, UTC */
    z[0] = lower(p[0]);
    z[1] = p[0] ? lower(p[1]) : 0;
    z[2] = p[0] && p[1] ? lower(p[2]) : 0;
    for (i = 0; i < 8; ++i)
        if (!memcmp(z, zones + i * 3, 3)) {
            off = -(int16_t) (W16(zone_west[i]) * 60);
            return 1;
        }
    return 1;                           /* unknown: take it as UTC */
}

static uint8_t rfc822(void)
{
    uint16_t v;
    uint8_t  i;
    char     m[3];

    /* the day's name, if any */
    while (*p && !is_digit(*p))
        ++p;
    v = number(2);
    if (v < 1 || v > 31)
        return 0;
    day = (uint8_t) v;
    skip_space();
    if (*p == '-')
        ++p;
    if (!p[0] || !p[1] || !p[2])
        return 0;
    m[0] = lower(p[0]);
    m[1] = lower(p[1]);
    m[2] = lower(p[2]);
    for (i = 0; i < 12; ++i)
        if (!memcmp(m, months + i * 3, 3))
            break;
    if (i == 12)
        return 0;
    mon = i + 1;
    while (*p && *p != ' ' && *p != '-')
        ++p;
    skip_space();
    if (*p == '-')
        ++p;
    v = number(4);
    if (v == 0xFFFF)
        return 0;
    year = v < 100 ? v + 2000 : v;
    skip_space();
    if (!hms())
        return 0;
    return zone();
}

static uint8_t iso8601(void)
{
    uint16_t v;

    year = number(4);
    if (*p++ != '-')
        return 0;
    v = number(2);
    if (v < 1 || v > 12 || *p++ != '-')
        return 0;
    mon = (uint8_t) v;
    v = number(2);
    if (v < 1 || v > 31)
        return 0;
    day = (uint8_t) v;
    if (*p != 'T' && *p != 't' && *p != ' ')
        return 0;
    ++p;
    if (!hms())
        return 0;
    return zone();
}

uint32_t date_parse(const char *s)
{
    uint16_t days;
    uint32_t t;
    uint8_t  ok;

    p = s;
    skip_space();
    if (is_digit(p[0]) && is_digit(p[1]) && is_digit(p[2]) && is_digit(p[3]) &&
        p[4] == '-')
        ok = iso8601();
    else
        ok = rfc822();
    if (!ok || year < 2000 || year > 2135)
        return 0;

    /* days since 2000-01-01; 2000 was a leap year, and every 4th after it
       until 2100 */
    year -= 2000;
    days = year * 365 + (year + 3) / 4 - (year > 100 ? 1 : 0);
    days += mdays[mon - 1] + day - 1;
    if (mon > 2 && (year & 3) == 0 && year != 100)
        ++days;
    t = (uint32_t) days * 86400UL + (uint32_t) hh * 3600UL +
        (uint16_t) (W16(mm) * 60) + ss;
    t -= (int32_t) off * 60;
#ifdef _CMOC_VERSION_
    return t ? t : 1UL;         /* CMOC can't emit a long ? : int */
#else
    return t ? t : 1;
#endif
}

void date_hhmm(uint32_t when, char *out)
{
    uint16_t mins;

    out[0] = 0;
    if (!when)
        return;
    mins = (uint16_t) ((when % 86400UL) / 60);
    out[0] = (char) ('0' + mins / 600);
    out[1] = (char) ('0' + mins / 60 % 10);
    out[2] = ':';
    out[3] = (char) ('0' + mins % 60 / 10);
    out[4] = (char) ('0' + mins % 10);
    strcpy(out + 5, " UTC");
}
