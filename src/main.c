/*
 * main.c -- the RSS ticker.
 *
 * It visits the feeds (gen/feeds.c) in turn, one every VISIT_SECS. A visit
 * opens the feed and reads every item's date: an item is new when it is
 * dated after the newest one the last visit saw (pick.c), as not every feed
 * lists its newest first. The new ones (the newest FIRST_SHOW on a feed's
 * first visit, at most QUEUE_MAX later) are fetched, then typed out oldest
 * first at modem speed, under the feed's own masthead and in its colours: a
 * chime, the title, the author (or the time, where the feed names none) and
 * a snippet of the body. Each row scrolls in before it is typed. Between
 * posts the cursor blinks.
 *
 * On the 800 (SCAN_STOP) every query is a 256-byte SIO frame at 19,200
 * baud, so a visit to a feed that lists its newest first (F_SORTED) stops
 * reading dates once they are old.
 *
 * Never send the same query twice in a row: the FujiNet's parser steps to
 * the next match on a repeat. Every query here names its item.
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "feed.h"
#include "fold.h"
#include "date.h"
#include "pick.h"
#include "plat.h"
#include "gen/feeds.h"

#ifndef VISIT_SECS
#define VISIT_SECS      20
#endif
#define BACKOFF_MAX     8       /* cycles a failing feed sits out, at most */
#define FIRST_SHOW      3
#define QUEUE_MAX       PICK_MAX
#define SCAN_MAX        120     /* the Guardian lists 112; GN 100 */
#define TITLE_ROWS      3
#define BODY_MAX        140
#define BODY_ROWS       9
#define CHAR_FRAMES     2       /* 30 characters a second: 300 baud */

typedef struct {
    uint32_t key;
    uint32_t when;
    char     title[TITLE_ROWS * WRAP_W + 1];
    char     who[WRAP_W + 1];
    char     body[BODY_MAX + 1];
} item_t;

static item_t   queue[QUEUE_MAX];
static uint8_t  queued;
static uint8_t  cfg_failed;
static char     rows[BODY_ROWS][WRAP_W + 1];
static char     scratch[48];

static void check_quit(void)
{
    if (!plat_quit_key())
        return;
    feed_close();
    plat_config();
    cfg_failed = 1;
}

static void wait_frames(uint16_t n)
{
    uint16_t start = plat_frames();

    while ((uint16_t) (plat_frames() - start) < n)
        check_quit();
}

static void type_row(const char *s, uint8_t colour)
{
    scr_newline();
    scr_busy();
    while (*s) {
        wait_frames(CHAR_FRAMES);
        scr_putc(*s, colour);
        if (*s != ' ')
            snd_tick();
        ++s;
    }
}

static void type_text(const char *s, uint8_t colour, uint8_t max)
{
    uint8_t n = wrap(s, rows, max);
    uint8_t i;

    for (i = 0; i < n; ++i)
        type_row(rows[i], colour);
}

/* A blank row, with the cursor blinking on it. */
static void pause_row(void)
{
    scr_newline();
    scr_idle();
}

/* "<what> (ERR n)" in the poster colour, then a blank row. */
static void type_error(const char *what, uint8_t err)
{
    strcpy(scratch, what);
    strcat(scratch, " (ERR ");
    utoa(err, scratch + strlen(scratch), 10);
    strcat(scratch, ")");
    type_text(scratch, C_WHO, 3);
    pause_row();
}

#ifdef TICKER_SELFTEST
/* The portable code's arithmetic on the target (CMOC does byte op byte in
   8 bits, and the host tests can't see that): fixed cases, typed as OK or
   BAD, then a count. */
static const char *const st_date[] = {
    "Thu, 03 Dec 2026 05:00:00 -0000", "Fri, 04 Dec 2026 11:21:45 -0500",
    "Fri, 04 Dec 2026 15:32:43 GMT", "Fri, 04 Dec 2026 10:32 EST",
    "2026-12-04T11:00:12-05:00", "2026-12-03T15:47:14.123Z",
    "2024-02-29T12:00:00+00:00", "2101-03-01T00:00:00Z", "not a date",
};
static const uint32_t st_want[] = {
    849589200UL, 849716505UL, 849713563UL, 849713520UL, 849715212UL,
    849628034UL, 762523200UL, 3192393600UL, 0,
};
static const char st_hhmm[] = "05:00 UTC";
static uint8_t st_bad;

static void st_check(const char *what, uint8_t ok)
{
    strcpy(scratch, what);
    strcat(scratch, ok ? " OK" : " BAD");
    if (!ok)
        ++st_bad;
    type_row(scratch, ok ? C_BODY : C_WHO);
}

static void st_fold(const char *what, const char *in, uint8_t mode, const char *want)
{
    char out[40];

    fold_begin(out, sizeof(out) - 1, mode);
    fold_put(in, (uint16_t) strlen(in));
    fold_end();
    st_check(what, !strcmp(out, want));
}

int main(void)
{
    uint8_t  i, n;
    uint32_t w;
    uint16_t h;
    char     t[40];

    scr_init();
    scr_feed(0);
    for (i = 0; i < sizeof(st_want) / sizeof(st_want[0]); ++i) {
        w = date_parse(st_date[i]);
        strcpy(t, "DATE ");
        utoa(i, t + 5, 10);
        st_check(t, w == st_want[i]);
    }
    date_hhmm(st_want[0], t);
    st_check("HHMM", !strcmp(t, st_hhmm));
    st_fold("ENT", "AT&T &amp; &lt;b&gt; &#039;x&#039;", FOLD_ENT, "AT&T & <b> 'x'");
    st_fold("HTML", "<p>One.</p><p>Two <em>three</em>.</p>", FOLD_HTML, "One. Two three.");
    st_fold("IMG", "<img src=\"s\" title=\"Alt &quot;t&quot;\" alt=\"N\"/>", FOLD_IMG,
            "Alt \"t\"");
    st_fold("UTF8", "caf\xc3\xa9 \xe2\x80\x9cq\xe2\x80\x9d!", FOLD_ENT, "cafe \"q\"!");
    strcpy(t, "Stocks fall - again - Reuters");
    cut_source(t);
    st_check("CUT", !strcmp(t, "Stocks fall - again"));
    link_host("https://www.an.dywa.ng/ecc.html", t, 30);
    st_check("HOST", !strcmp(t, "(an.dywa.ng)"));
    n = wrap("One two three four five six seven eight nine ten eleven twelve thirteen "
             "fourteen fifteen sixteen", rows, 3);
    st_check("WRAP", n == 3 && strlen(rows[0]) <= WRAP_W && strlen(rows[2]) <= WRAP_W);
    pick_begin(0, 3);
    pick_add(0, 5);
    pick_add(1, 9);
    pick_add(2, 1);
    pick_add(3, 7);
    pick_add(4, 3);
    st_check("PICK", pick_n == 3 && pick_idx[0] == 1 && pick_idx[1] == 3 &&
                     pick_idx[2] == 0 && pick_newest == 9);
    h = hash_put(HASH_INIT, "https://example.com/a", 21);
    st_check("CRC", h == 0x5A83);
    seen_add(0x12345678UL);
    st_check("SEEN", seen_has(0x12345678UL) && !seen_has(0x12345679UL));
    st_check("WAIT", (uint16_t) (VISIT_SECS * FRAMES_PER_SEC) == 1200);
    strcpy(scratch, "SELFTEST DONE ");
    utoa(st_bad, scratch + strlen(scratch), 10);
    strcat(scratch, " BAD");
    type_row(scratch, C_WHO);
    pause_row();
    for (;;)
        wait_frames(60);
}

#elif defined(TICKER_PROBE)
/* M0: can a FujiNet read every feed? One pass, one open each: the name,
   OK, how many items and how long reading their dates took, and the first
   title; or the error. */
int main(void)
{
    uint8_t  f, n, e;
    uint16_t t0, t1;
    uint32_t when;

    scr_init();
    for (f = 0; f < FEED_COUNT; ++f) {
        scr_feed(f);
        t0 = plat_frames();
        e = feed_open(f);
        t1 = plat_frames();
        if (e) {
            strcpy(scratch, feed_name[f]);
            strcat(scratch, e == FE_HTTP ? " HTTP" : e == FE_PARSE ? " PARSE" :
                            e == FE_OLD ? " OLD FW" : " NET");
            type_error(scratch, net_err);
        } else {
            for (n = 0; n < SCAN_MAX; ++n)
                if (!feed_date(n, &when, &e))
                    break;
            strcpy(scratch, feed_name[f]);
            strcat(scratch, e ? " ERR " : " OK ");
            utoa(n, scratch + strlen(scratch), 10);
            strcat(scratch, " ");
            utoa((t1 - t0) / 6, scratch + strlen(scratch), 10);
            strcat(scratch, "+");
            utoa((uint16_t) (plat_frames() - t1) / 6, scratch + strlen(scratch), 10);
            type_row(scratch, C_WHO);
            if (!e && n) {
                feed_date(0, &when, &e);
                date_hhmm(when, queue[0].who);
                type_row(queue[0].who, C_BODY);
                feed_title(0, queue[0].title, TITLE_ROWS * WRAP_W);    /* (sccz80: no sizeof a member) */
                type_text(queue[0].title, C_TITLE, 1);
            }
            feed_close();
            pause_row();
        }
        wait_frames(VISIT_SECS * FRAMES_PER_SEC);
    }
    type_row("PROBE DONE", C_WHO);
    pause_row();
    for (;;)
        wait_frames(60);
}

#else /* TICKER_PROBE */

static uint32_t mark[FEED_COUNT];       /* the newest date seen; 0: never */
static uint8_t  skip[FEED_COUNT];       /* cycles still to sit out */
static uint8_t  backoff[FEED_COUNT];    /* the last sit-out */
static uint16_t ferr[FEED_COUNT];       /* the error typed last for a feed */
static uint8_t  net_down;               /* the last visit couldn't connect */
static uint8_t  said_old;

static void show(uint8_t f, const item_t *it)
{
    scr_feed(f);
    snd_chime();
    type_text(it->title, C_TITLE, TITLE_ROWS);
    if (it->who[0])
        type_row(it->who, C_WHO);
    if (it->body[0] && strcmp(it->body, it->title))
        type_text(it->body, C_BODY, BODY_ROWS);
    pause_row();
}

/* The item whose key is k, or 0xFF. */
static uint8_t find(uint32_t k)
{
    uint8_t  n, e;
    uint32_t got;

    for (n = 0; n < SCAN_MAX; ++n) {
        if (!feed_key(n, &got, &e))
            break;
        if (got == k)
            return n;
    }
    return 0xFF;
}

/* Open feed f, queue what's new. */
static uint8_t visit(uint8_t f)
{
    uint8_t  e, n, i, count;
    uint8_t  idx[QUEUE_MAX];
#ifdef SCAN_STOP
    uint8_t  old;
#endif
    uint32_t when, k;
    item_t  *it;

    queued = 0;
    e = feed_open(f);
    if (e)
        return e;

    pick_begin(mark[f], mark[f] ? QUEUE_MAX : FIRST_SHOW);
#ifdef SCAN_STOP
    old = 0;
#endif
    for (n = 0; n < SCAN_MAX; ++n) {
        if (!feed_date(n, &when, &e))
            break;
        pick_add(n, when);
#ifdef SCAN_STOP
        /* newest first: after three old ones in a row (or, on the first
           visit, three past the newest FIRST_SHOW) the rest are older */
        if (feed_flags[f] & F_SORTED) {
            if (mark[f] ? when > mark[f] : n < FIRST_SHOW)
                old = 0;
            else if (++old == 3)
                break;
        }
#endif
    }

    /* their keys, oldest first; any shown already (re-dated) are dropped */
    count = 0;
    for (i = pick_n; !e && i--; ) {
        if (!feed_key(pick_idx[i], &k, &e))
            continue;
        if (seen_has(k))
            continue;
        queue[count].key = k;
        queue[count].when = pick_when[i];
        idx[count++] = pick_idx[i];
    }

    for (i = 0; !e && i < count; ++i) {
        it = &queue[i];
        it->title[0] = 0;
        n = idx[i];
        if (!feed_is_open()) {
            /* a long body closed it: the items may have moved */
            e = feed_open(f);
            if (e)
                break;
            n = find(it->key);
            if (n == 0xFF)
                continue;       /* gone from the feed */
        }
        e = feed_title(n, it->title, sizeof(it->title) - 1);
        if (!e)
            e = feed_author(n, it->who, WRAP_W);
        if (!e && !it->who[0])
            date_hhmm(it->when, it->who);
        if (!e)
            e = feed_body(n, it->body, BODY_MAX);
    }
    feed_close();
    if (e)
        return e;               /* mark stays: the next visit tries again */
    mark[f] = pick_newest;
    queued = count;
    return FE_OK;
}

static void failed(uint8_t f, uint8_t e)
{
    uint16_t code = (uint16_t) e << 8 | net_err;
    uint8_t  was_down = net_down;

    backoff[f] = backoff[f] ? (backoff[f] >= BACKOFF_MAX / 2 ? BACKOFF_MAX : backoff[f] * 2) : 1;
    skip[f] = backoff[f];
    net_down = e == FE_NET;
    if (code == ferr[f])
        return;                 /* said already */
    ferr[f] = code;
    if (e == FE_OLD) {
        if (!said_old) {
            said_old = 1;
            scr_feed(f);
            type_text("FUJINET HAS NO XML PARSER: UPDATE IT", C_WHO, 2);
            pause_row();
        }
        return;
    }
    if (e == FE_NET && was_down)
        return;                 /* no connection at all: said once */
    scr_feed(f);
    if (e == FE_NET) {
        strcpy(scratch, "NO CONNECTION TO ");
        strcat(scratch, feed_name[f]);
    } else {
        strcpy(scratch, feed_name[f]);
        strcat(scratch, e == FE_PARSE ? " UNREADABLE" :
                        e != FE_HTTP ? " READ ERROR" :
                        net_err == ERR_BLOCKED ? " BLOCKED" :
                        net_err == ERR_SERVER ? " IS DOWN" : " REFUSED");
    }
    type_error(scratch, net_err);
}

int main(void)
{
    uint8_t f, e, i, visited;

    scr_init();
    scr_feed(0);
    type_row("CONNECTING...", C_WHO);
    pause_row();

    for (;;) {
        visited = 0;
        for (f = 0; f < FEED_COUNT; ++f) {
            if (skip[f]) {
                --skip[f];
                continue;
            }
            ++visited;
            e = visit(f);
            if (e)
                failed(f, e);
            else {
                backoff[f] = 0;
                ferr[f] = 0;
                net_down = 0;
                for (i = 0; i < queued; ++i) {
                    seen_add(queue[i].key);
                    if (queue[i].title[0])
                        show(f, &queue[i]);
                }
            }
            if (cfg_failed) {
                cfg_failed = 0;
                type_row("CAN'T REACH CONFIG", C_WHO);
                pause_row();
            }
            wait_frames(VISIT_SECS * FRAMES_PER_SEC);
        }
        if (!visited)
            wait_frames(VISIT_SECS * FRAMES_PER_SEC);
    }
}

#endif /* TICKER_PROBE */
