/*
 * feed.c -- see feed.h. Adapted from fujinet-atariage-ticker's src/feed.c.
 *
 * One N: channel holds the open feed. Each value is asked for with an XPath
 * query and read back in full: the FujiNet appends every query result to the
 * channel's receive buffer, so anything left unread would come back at the
 * front of the next query's answer. Queries are always indexed (item[n],
 * 1-based): repeating the same query steps to the next match, and a
 * different one starts over.
 *
 * A body is cut at the ticker's snippet length. If more than DRAIN_MAX bytes
 * are still waiting then, the channel is closed instead of drained; the
 * caller opens the feed again for the next item.
 */

#include <stdlib.h>
#include <string.h>

#include "feed.h"
#include "fold.h"
#include "date.h"
#include "gen/feeds.h"

#define END_OF_FILE 136

uint8_t  net_err;
char     feed_link[LINK_KEEP + 1];

static uint8_t  is_open;
static uint8_t  flags;          /* the open feed's F_* */

uint8_t feed_is_open(void)
{
    return is_open;
}

#ifdef TICKER_FAKE_DATA
/* Canned items for layout and timing tests: no FujiNet needed. Every open
   of a feed finds one more item than the last. Control characters are
   written in hex: cc65 turns '\n' into the Atari's $9B. */
static uint8_t  cur;
static uint8_t  newest[FEED_COUNT];

static const char *const fake_title[] = {
    "Scientists find a 5200 controller that still centres",
    "Markets steady as investors weigh the week ahead",
    "Number 1, you have the bridge.",
    "Why the smallest computers still matter",
    "Possible new &#039;Intel&#039; on the funding for the Phoenix location.....",
};
static const char *const fake_body[] = {
    "<p>It had not been looked at in years.  Instead, a one-stop "
    "tool turned up that was easy to find.</p>\x0a\x0a<p>Worth a look sometime.</p>",
    "This specific one? That is 6 years too long.",
    "Number 1, you have the bridge.",
    "Note that everything said here comes from the lens of playing the 8-bit "
    "version back in the day and in the last few years in emulation "
    "(including the 5200 version).",
    "https://example.com/articles/high-tech-hotel\x0a\x0a\x09Here\xe2\x80\x99s "
    "another article",
};
static const char *const fake_author[] = {
    "Jane Example", "", "Kevin H. Example and A. Very Long Co-Author List",
    "", "Zo\xc3\xab Example",
};
#define FAKE_N  (sizeof(fake_title) / sizeof(fake_title[0]))

static uint16_t seq(uint8_t n)
{
    return (uint16_t) (cur * 37 + newest[cur] - n);
}

uint8_t feed_open(uint8_t f)
{
    cur = f;
    flags = feed_flags[f];
    newest[f] = newest[f] ? newest[f] + 1 : 10;
    is_open = 1;
    return FE_OK;
}

void feed_close(void)
{
    is_open = 0;
}

uint8_t feed_date(uint8_t n, uint32_t *when, uint8_t *err)
{
    *err = FE_OK;
    if (n >= 25 || n > newest[cur])
        return 0;
    /* 2026-12-04 12:00 UTC, a minute an item */
    *when = 849700800UL + (uint32_t) (newest[cur] - n) * 60;
    return 1;
}

uint8_t feed_key(uint8_t n, uint32_t *key, uint8_t *err)
{
    *err = FE_OK;
    *key = (uint32_t) cur << 16 | seq(n);
    strcpy(feed_link, "https://www.example.com/story");
    return 1;
}

static void fake(const char *src, char *dst, uint8_t max, uint8_t mode)
{
    fold_begin(dst, max, mode);
    fold_put(src, (uint16_t) strlen(src));
    if (fold_end())
        ellipsize(dst, max);
}

uint8_t feed_title(uint8_t n, char *dst, uint8_t max)
{
    fake(fake_title[seq(n) % FAKE_N], dst, max, FOLD_ENT);
    return FE_OK;
}

uint8_t feed_author(uint8_t n, char *dst, uint8_t max)
{
    fake(fake_author[seq(n) % FAKE_N], dst, max, FOLD_ENT);
    return FE_OK;
}

uint8_t feed_body(uint8_t n, char *dst, uint8_t max)
{
    fake(fake_body[seq(n) % FAKE_N], dst, max, FOLD_HTML);
    return FE_OK;
}

#else /* TICKER_FAKE_DATA */

#include <fujinet-network.h>
#include <fujinet-bus.h>

#define UNIT        1
#define DEVSPEC     "N1:"
#define IOBUF       256         /* NET_OPEN's URL; queries; answers */
#define DRAIN_MAX   8192

/* The parser ends every answer with its line ending, set here to $FF: a
   byte UTF-8 never uses. The sinks drop it. (Left alone it is $9B on the
   cart and CR LF on fujinet-pc.) */
#define LINE_END    0xFF

typedef void (*sink_t)(const char *buf, uint16_t len);

static char     iobuf[IOBUF];   /* the URL, then queries and their answers */

/* SIO sends a query as a fixed 256-byte frame. FujiBus (the 5200 cart's
   bus) sends what it is given, and its firmware (rs232Network, as of
   2026-12) takes every byte as the query, NULs too: a padded query then
   matches nothing. AdamNet sends what it is given too, at 62.5 kbit/s:
   the padding would cost 30 ms a query. So does the PC's FujiBus (INT
   F5h: FUJINET.SYS, the ISA card), as the 5200's, and SmartPort (the
   Apple II), whose firmware cuts a query at its first NUL. */
#if defined(__ATARI5200__) || defined(__ADAM__) || defined(__MSDOS__) || defined(__APPLE2__)
#define QUERY_LEN   strlen(iobuf)
#else
#define QUERY_LEN   IOBUF
#endif
#ifdef __APPLE2__
/* fujinet-lib 5.1.1 sends a CONTROL before each SmartPort STATUS: two bus
   transactions, each holding the machine, where the STATUS alone does
   (FujiBlast's src/apple2/nstrans.c). Its SmartPort side is exported, but
   not in its headers; the STATUS answers as NetworkStatus is laid out. */
extern uint8_t sp_network, sp_nw_unit, sp_payload[];
int8_t sp_status_nw(uint8_t dest, uint8_t statcode);

static uint8_t poll_status(void)
{
    sp_nw_unit = UNIT;
    if (sp_status_nw(sp_network, 'S'))
        return 1;
    memcpy(&nw_status, sp_payload, sizeof(nw_status));
    return 0;
}
#else
#define poll_status()   network_unit_status(UNIT, &nw_status)
#endif

static uint8_t  q_err;
static uint16_t link_hash;
static uint8_t  link_total;     /* its length, mod 256, line ending aside */
static uint8_t  link_len;
static char     raw[40];        /* a date, as sent */
static uint8_t  raw_len;

/* Send the query in iobuf and hand its value to sink, in pieces. Returns
   how many bytes came back: 0 when nothing matched. q_err on failure. With
   full, a value still more than DRAIN_MAX long once *full is set closes
   the channel instead of being read to the end. */
static uint16_t ask(sink_t sink, const uint8_t *full)
{
    uint16_t total = 0;
    uint16_t n;

    q_err = FE_OK;
    if (!NETCALL_D(NETCMD_QUERY, UNIT, iobuf, QUERY_LEN)) {
        q_err = FE_IO;
        return 0;
    }
    for (;;) {
        if (poll_status()) {
            q_err = FE_IO;
            break;
        }
        n = nw_status.avail;
        if (!n)
            break;
        if (full && *full && n > DRAIN_MAX) {
            feed_close();
            break;
        }
        if (n > IOBUF)
            n = IOBUF;
        n = (uint16_t) network_bus_read(FUJI_DEVICEID_NETWORK + UNIT - 1, iobuf, n);
        if (!n) {
            q_err = FE_IO;
            break;
        }
        sink(iobuf, n);
        total += n;
    }
    if (q_err)
        net_err = nw_status.errcode;
    return total;
}

static void link_put(const char *buf, uint16_t len)
{
    uint16_t i;

    link_hash = hash_put(link_hash, buf, len);
    for (i = 0; i < len; ++i)
        if ((uint8_t) buf[i] > ' ' && (uint8_t) buf[i] != LINE_END)
            ++link_total;
    while (len-- && link_len < LINK_KEEP) {
        if ((uint8_t) *buf > ' ' && (uint8_t) *buf != LINE_END)
            feed_link[link_len++] = *buf;
        ++buf;
    }
}

static void raw_put(const char *buf, uint16_t len)
{
    while (len--) {
        if ((uint8_t) *buf != LINE_END && *buf != '\r' && *buf != '\n' &&
            raw_len < sizeof(raw) - 1)
            raw[raw_len++] = *buf;
        ++buf;
    }
}

static void fold_sink(const char *buf, uint16_t len)
{
    fold_put(buf, len);
}

static void query(const char *path)
{
    memset(iobuf, 0, IOBUF);
    strcpy(iobuf, path);
}

uint8_t feed_open(uint8_t f)
{
    char t[8];

    feed_close();
    flags = feed_flags[f];
    query(feed_url[f]);
    if (network_open(iobuf, OPEN_MODE_HTTP_GET, 0) != FN_ERR_OK) {
        /* the FujiNet's own error; 0 when it does not answer at all */
        net_err = network_unit_status(UNIT, &nw_status) ? 0 : nw_status.errcode;
        return FE_NET;
    }
    if (network_set_parser(DEVSPEC, PARSER_XML) != FN_ERR_OK) {
        network_close(DEVSPEC);
        return FE_OLD;
    }
    /* The first STATUS runs the request; its error is the HTTP status,
       mapped: 401-403 (Cloudflare's challenge) is 212, 429 and most other
       4xx 214, 5xx 215. */
    if (network_unit_status(UNIT, &nw_status)) {
        net_err = 0;
        network_close(DEVSPEC);
        return FE_NET;
    }
    if (nw_status.errcode >= 128 && nw_status.errcode != END_OF_FILE) {
        net_err = nw_status.errcode;
        network_close(DEVSPEC);
        return net_err >= ERR_HTTP_LO && net_err <= ERR_HTTP_HI ? FE_HTTP : FE_NET;
    }
    /* A failed PARSE can be retried by the bus and "succeed" on what the
       first attempt left unread, so a parse only counts once the channel
       has a title. A Cloudflare challenge page fails here too. */
    if (!NETCALL(NETCMD_PARSE, UNIT)) {
        net_err = network_unit_status(UNIT, &nw_status) ? 0 : nw_status.errcode;
        network_close(DEVSPEC);
        return FE_PARSE;
    }
#ifndef TICKER_NO_EOL
    network_set_line_ending(DEVSPEC, LINE_END);
#endif
    query(flags & F_ATOM ? "/feed/title" : "/rss/channel/title");
    fold_begin(t, sizeof(t) - 1, FOLD_PLAIN);
    if (!ask(fold_sink, 0) || q_err) {
        fold_end();
        network_close(DEVSPEC);
        net_err = 0;
        return q_err ? q_err : FE_PARSE;
    }
    fold_end();
    is_open = 1;
    return FE_OK;
}

void feed_close(void)
{
    if (is_open)
        network_close(DEVSPEC);
    is_open = 0;
}

/* "/rss/channel/item[n+1]/field" or "/feed/entry[n+1]/field" into iobuf. */
static void build(uint8_t n, const char *field)
{
    query(flags & F_ATOM ? "/feed/entry[" : "/rss/channel/item[");
    utoa(n + 1, iobuf + strlen(iobuf), 10);
    strcat(iobuf, "]/");
    strcat(iobuf, field);
}

uint8_t feed_date(uint8_t n, uint32_t *when, uint8_t *err)
{
    uint16_t got;

    *err = is_open ? FE_OK : FE_IO;
    if (*err)
        return 0;
    raw_len = 0;
    build(n, flags & F_ATOM ? "published" : "pubDate");
    got = ask(raw_put, 0);
    if (!got && !q_err && (flags & F_ATOM)) {
        build(n, "updated");
        got = ask(raw_put, 0);
    }
    if (q_err) {
        *err = q_err;
        return 0;
    }
    if (!got)
        return 0;
    raw[raw_len] = 0;
    *when = date_parse(raw);
    return 1;
}

uint8_t feed_key(uint8_t n, uint32_t *key, uint8_t *err)
{
    uint16_t got;

    *err = is_open ? FE_OK : FE_IO;
    if (*err)
        return 0;
    build(n, flags & F_ATOM ? "id" : "link");
    link_hash = HASH_INIT;
    link_total = 0;
    link_len = 0;
    got = ask(link_put, 0);
    feed_link[link_len] = 0;
    if (q_err) {
        *err = q_err;
        return 0;
    }
    if (!got)
        return 0;
    *key = (uint32_t) link_total << 16 | link_hash;
    return 1;
}

static uint8_t field(uint8_t n, const char *name, char *dst, uint8_t max,
                     uint8_t mode)
{
    if (!is_open)
        return FE_IO;
    build(n, name);
    fold_begin(dst, max, mode);
    ask(fold_sink, 0);
    if (fold_end())
        ellipsize(dst, max);
    return q_err;
}

uint8_t feed_title(uint8_t n, char *dst, uint8_t max)
{
    uint8_t e = field(n, "title", dst, max, FOLD_ENT);

    if (!e && (flags & F_GN))
        cut_source(dst);
    return e;
}

uint8_t feed_author(uint8_t n, char *dst, uint8_t max)
{
    return field(n, flags & F_ATOM ? "author/name" : "creator", dst, max,
                 FOLD_ENT);
}

static uint8_t body_full;      /* the snippet is full: drain the rest */
static uint8_t body_more;      /* and something was dropped */

static void body_put(const char *buf, uint16_t len)
{
    if (!body_full) {
        fold_put(buf, len);
        body_full = fold_full();
        return;
    }
    while (len--) {
        if ((uint8_t) *buf > ' ' && (uint8_t) *buf != LINE_END)
            body_more = 1;
        ++buf;
    }
}

static uint16_t body_ask(uint8_t n, const char *name, char *dst, uint8_t max)
{
    build(n, name);
    body_full = 0;
    body_more = 0;
    fold_begin(dst, max, flags & F_XKCD ? FOLD_IMG : FOLD_HTML);
    return ask(body_put, &body_full);
}

uint8_t feed_body(uint8_t n, char *dst, uint8_t max)
{
    uint8_t cut;

    dst[0] = 0;
    if (!is_open)
        return FE_IO;
    if (flags & F_GN)
        return FE_OK;           /* the description only repeats the title */
    if (flags & F_HN) {
        uint32_t k;

        feed_key(n, &k, &cut);
        link_host(feed_link, dst, max);
        return cut;
    }
    if (flags & F_ATOM) {
        if (!body_ask(n, "summary", dst, max) && !q_err) {
            fold_end();
            body_ask(n, "content", dst, max);
        }
    } else
        body_ask(n, "description", dst, max);
    cut = fold_end();
    if (cut || body_more || !is_open)
        ellipsize(dst, max);
    return q_err;
}

#endif /* TICKER_FAKE_DATA */
