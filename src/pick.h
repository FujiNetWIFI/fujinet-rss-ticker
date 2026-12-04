/*
 * pick.h -- which items of a feed are new.
 *
 * Not every feed lists its newest item first (BBC, the Guardian and Google
 * News don't), so an item is new when it is dated after the newest one seen
 * on the feed's last visit: its watermark. Of those, a visit keeps the
 * newest few.
 *
 * Some feeds re-date a story they update. The keys (link CRCs) of the posts
 * shown last are kept in a ring, so such a story isn't shown twice.
 *
 * Portable: the same file builds on the host (tests) and with cc65.
 */

#ifndef PICK_H
#define PICK_H

#include <stdint.h>

#define PICK_MAX    4
#define SEEN_MAX    128

extern uint8_t  pick_n;                 /* how many were kept */
extern uint8_t  pick_idx[PICK_MAX];     /* their item numbers, newest first */
extern uint32_t pick_when[PICK_MAX];    /* and their dates */
extern uint32_t pick_newest;            /* the newest date this visit saw */

/* A visit: keep at most max items dated after mark. */
void    pick_begin(uint32_t mark, uint8_t max);
void    pick_add(uint8_t n, uint32_t when);

uint8_t seen_has(uint32_t key);
void    seen_add(uint32_t key);

#endif /* PICK_H */
