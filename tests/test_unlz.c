/*
 * test_unlz.c -- src/msdos/unlz.c on the host, against Python's unpacking
 * of the same streams (tests/mkunlzvec.py). Every stream must unpack to the
 * same bytes (unlz_lines: the same screen, nothing else touched) and end
 * where Python's does.
 *
 *   build/test_unlz build/unlz_vectors.bin
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/msdos/unlz.h"

static uint32_t u32(const uint8_t *p)
{
    return p[0] | (uint32_t) p[1] << 8 | (uint32_t) p[2] << 16 | (uint32_t) p[3] << 24;
}

int main(int argc, char **argv)
{
    FILE *f;
    uint8_t head[12], *packed, *want, *got;
    uint32_t plen, rlen;
    unsigned n = 0, bad = 0;
    const uint8_t *end;

    if (argc != 2 || !(f = fopen(argv[1], "rb"))) {
        fprintf(stderr, "usage: test_unlz VECTORS\n");
        return 2;
    }
    while (fread(head, 1, 12, f) == 12) {
        plen = u32(head + 4);
        rlen = u32(head + 8);
        packed = malloc(plen);
        want = malloc(rlen + 1);
        got = malloc(rlen + 64);
        if (fread(packed, 1, plen, f) != plen || fread(want, 1, rlen, f) != rlen) {
            fprintf(stderr, "short vector file\n");
            return 2;
        }
        memset(got, 0xEE, rlen + 64);
        if (head[0])
            end = unlz_lines(packed, got, head[1], (uint16_t) (head[2] | head[3] << 8));
        else
            end = unlz(packed, got, head[1]);
        if ((uint32_t) (end - packed) != plen || memcmp(got, want, rlen) ||
            (!head[0] && got[rlen] != 0xEE)) {
            ++bad;
            fprintf(stderr, "vector %u: wrong (kind %u, %u, %u packed, %u bytes)\n", n, head[0],
                    head[1], (unsigned) plen, (unsigned) rlen);
        }
        ++n;
        free(packed);
        free(want);
        free(got);
    }
    printf("unlz: %u vectors, %u wrong\n", n, bad);
    return bad != 0;
}
