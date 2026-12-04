/*
 * pick.c -- see pick.h.
 */

#include "pick.h"

uint8_t  pick_n;
uint8_t  pick_idx[PICK_MAX];
uint32_t pick_newest;

uint32_t pick_when[PICK_MAX];
static uint32_t mark;
static uint8_t  max;

static uint32_t seen[SEEN_MAX];
static uint8_t  seen_next;

void pick_begin(uint32_t m, uint8_t mx)
{
    mark = m;
    max = mx > PICK_MAX ? PICK_MAX : mx;
    pick_n = 0;
    pick_newest = m;
}

void pick_add(uint8_t n, uint32_t when)
{
    uint8_t i;

    if (when > pick_newest)
        pick_newest = when;
    if (!when || when <= mark)
        return;
    /* insertion into the newest-first list; ties keep feed order */
    i = pick_n;
    if (i == max) {
        if (when <= pick_when[i - 1])
            return;
        --i;
    } else
        ++pick_n;
    while (i && pick_when[i - 1] < when) {
        pick_when[i] = pick_when[i - 1];
        pick_idx[i] = pick_idx[i - 1];
        --i;
    }
    pick_when[i] = when;
    pick_idx[i] = n;
}

uint8_t seen_has(uint32_t key)
{
    uint8_t i;

    for (i = 0; i < SEEN_MAX; ++i)
        if (seen[i] == key)
            return 1;
    return 0;
}

void seen_add(uint32_t key)
{
    seen[seen_next] = key;
    seen_next = (uint8_t) ((seen_next + 1) % SEEN_MAX);
}
