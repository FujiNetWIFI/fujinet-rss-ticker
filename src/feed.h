/*
 * feed.h -- one RSS 2.0 or Atom feed at a time, parsed by the FujiNet.
 *
 * The FujiNet fetches the feed and parses it with its XML channel mode
 * (NET_SET_PARSER 3). The ticker then asks for one value at a time with an
 * XPath query: each item's date, to find the new ones, then their key,
 * title, author and body.
 *
 * Items are numbered from 0 in feed order, which is not always newest
 * first (BBC, the Guardian and Google News aren't).
 */

#ifndef FEED_H
#define FEED_H

#include <stdint.h>

/* What the calls return. */
#define FE_OK       0
#define FE_NET      1           /* the open failed: net_err says why */
#define FE_PARSE    2           /* not parsed: not XML (a Cloudflare page?) */
#define FE_IO       3           /* a query or read failed */
#define FE_OLD      4           /* the FujiNet has no XML parser */
#define FE_HTTP     5           /* the site said no: net_err is one of these */

#define ERR_HTTP_LO     212
#define ERR_BLOCKED     212     /* 401-403: Cloudflare's challenge */
#define ERR_REFUSED     214     /* most other 4xx, 429 among them */
#define ERR_SERVER      215     /* 5xx */
#define ERR_HTTP_HI     215

#define LINK_KEEP   100         /* enough of a link to find its host */

extern uint8_t  net_err;        /* the FujiNet's error for FE_NET / FE_IO */
extern char     feed_link[LINK_KEEP + 1];   /* the last key's link or id */

uint8_t feed_open(uint8_t f);   /* f indexes feeds.h's tables */
void    feed_close(void);
uint8_t feed_is_open(void);

/* Item n's date, in seconds since 2000 UTC (0 if it has none that parses).
   Returns 0 when there is no item n, or on error (*err says which). */
uint8_t feed_date(uint8_t n, uint32_t *when, uint8_t *err);

/* Item n's key: the CRC-16 and length of its link (RSS) or id (Atom), whose
   start is left in feed_link. Returns 0 as feed_date does. */
uint8_t feed_key(uint8_t n, uint32_t *key, uint8_t *err);

/* Item n's title or author, folded into dst, cut with "..." */
uint8_t feed_title(uint8_t n, char *dst, uint8_t max);
uint8_t feed_author(uint8_t n, char *dst, uint8_t max);

/* Item n's body, folded into dst and cut at max with "...". A long body
   may leave the feed closed (feed_is_open() then says so): reading the rest
   only to throw it away would take longer than opening it again. */
uint8_t feed_body(uint8_t n, char *dst, uint8_t max);

#endif /* FEED_H */
