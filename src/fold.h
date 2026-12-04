/*
 * fold.h -- feed values to screen text.
 *
 * The FujiNet parses the feed, so a value arrives here in pieces of any
 * size. fold_* decodes HTML entities (and drops tags, for bodies), collapses
 * whitespace and folds UTF-8 to ASCII into a caller's buffer. The rest cut
 * the results to the ticker's 20 columns.
 *
 * Portable: the same file builds on the host (tests/test_fold.c) and with
 * cc65.
 */

#ifndef FOLD_H
#define FOLD_H

#include <stdint.h>

#ifndef WRAP_W
#define WRAP_W      20          /* screen columns (the CoCo's 32: -DWRAP_W) */
#endif

/* What a value holds. Feeds put entities everywhere, sometimes encoded
   twice (Al Jazeera's "&#039;" arrives as text after the XML's own
   decoding), so every mode but FOLD_PLAIN decodes them. */
#define FOLD_PLAIN  0           /* text */
#define FOLD_ENT    1           /* text with entities: titles, names */
#define FOLD_HTML   2           /* HTML: tags dropped, the block ones as spaces */
#define FOLD_IMG    3           /* HTML of which only <img title="..."> counts:
                                   xkcd's alt text */

/* A value folded into dst, at most max characters. fold_end() NUL
   terminates it and says whether text was dropped past max. */
void    fold_begin(char *dst, uint8_t max, uint8_t mode);
void    fold_put(const char *buf, uint16_t len);
uint8_t fold_end(void);
uint8_t fold_full(void);        /* dst holds max characters already */

/* Cut s back to a word boundary so "..." fits within max, then add it. */
void    ellipsize(char *s, uint8_t max);

/* Word-wrap s into rows of WRAP_W characters, at most max rows. A word
   longer than a row is split. If s does not fit, the last row ends "...".
   Returns the number of rows. */
uint8_t wrap(const char *s, char rows[][WRAP_W + 1], uint8_t max);

/* "https://www.an.dywa.ng/x.html" -> "(an.dywa.ng)"; "" if there is none. */
void    link_host(const char *link, char *out, uint8_t max);

/* "Headline - Reuters" -> "Headline": Google News's titles. */
void    cut_source(char *title);

/* A link's CRC-16, fed in pieces. Line-ending bytes are skipped. */
#define HASH_INIT   0xFFFFu
uint16_t hash_put(uint16_t h, const char *buf, uint16_t len);

#endif /* FOLD_H */
