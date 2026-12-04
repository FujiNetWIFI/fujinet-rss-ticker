/*
 * test_feeds.c -- src/fold.c, src/date.c and src/pick.c on the host, over
 * every saved feed.
 *
 *   build/test_feeds build/vectors.txt      checks; exit 1 on a failure
 *   build/test_feeds -v build/vectors.txt   also prints each item as the
 *                                           ticker would type it
 *
 * build/vectors.txt comes from tools/mkvectors.py: each item's values as
 * the FujiNet's parser answers them. Each is fed to fold in small pieces,
 * as it arrives over the bus.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/fold.h"
#include "../src/date.h"
#include "../src/pick.h"

#define F_ATOM  1
#define F_GN    2
#define F_HN    4
#define F_XKCD  8

#define TITLE_ROWS  3
#define BODY_MAX    140
#define BODY_ROWS   9
#define ITEMS_MAX   200

static int fails;
static int verbose;

#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
    printf(__VA_ARGS__); printf("\n"); } } while (0)

/* fold over s, 7 bytes at a time, ending in the parser's $FF. */
static unsigned folded(const char *s, char *dst, unsigned max, uint8_t mode)
{
    size_t len = strlen(s), off;

    fold_begin(dst, (uint8_t) max, mode);
    for (off = 0; off < len; off += 7)
        fold_put(s + off, (uint16_t) (len - off < 7 ? len - off : 7));
    fold_put("\xff", 1);
    return fold_end();
}

static char *unhex(const char *h)
{
    size_t n = strlen(h) / 2, i;
    char  *s = malloc(n + 1);

    if (h[0] == '-')
        n = 0;
    for (i = 0; i < n; ++i) {
        unsigned v;
        sscanf(h + 2 * i, "%2x", &v);
        s[i] = (char) v;
    }
    s[n] = 0;
    return s;
}

static int screen_ok(const char *s)
{
    for (; *s; ++s)
        if ((unsigned char) *s < ' ' || (unsigned char) *s > '~')
            return 0;
    return 1;
}

/* No entity or tag the ticker should have turned into text. */
static int clean(const char *s, int html)
{
    const char *p;

    for (p = s; (p = strchr(p, '&')) != NULL; ++p)
        if (p[1] == '#' || !strncmp(p, "&amp;", 5) || !strncmp(p, "&quot;", 6) ||
            !strncmp(p, "&lt;", 4) || !strncmp(p, "&gt;", 4) || !strncmp(p, "&nbsp;", 6))
            return 0;
    /* "<string>" may be text (CSS-Tricks writes &lt;string&gt;); these
       would be tags left behind */
    if (html && (strstr(s, "</") || strstr(s, "<p") || strstr(s, "<a ") ||
                 strstr(s, "<img") || strstr(s, "<br") || strstr(s, "<div")))
        return 0;
    return 1;
}

static void type_out(const char *s, unsigned max_rows, const char *tag)
{
    char     rows[BODY_ROWS][WRAP_W + 1];
    unsigned n = wrap(s, rows, (uint8_t) max_rows), i;

    for (i = 0; i < n; ++i) {
        CHECK(strlen(rows[i]) <= WRAP_W, "row too long: %s", rows[i]);
        if (verbose)
            printf("   %s |%-20s|\n", tag, rows[i]);
    }
}

/* ---- one feed's items ---------------------------------------------------- */

static char     feed_id[32];
static int      flags;
static unsigned items;
static uint32_t when[ITEMS_MAX];
static unsigned checked_items, html_bodies;

static void item(char **v)
{
    long      expect = atol(v[0]);
    char     *date = unhex(v[1]), *key = unhex(v[2]), *title = unhex(v[3]);
    char     *author = unhex(v[4]), *body = unhex(v[5]);
    char      t[TITLE_ROWS * WRAP_W + 1], who[WRAP_W + 1], b[BODY_MAX + 1];
    uint8_t   mode;
    uint32_t  w = date_parse(date);

    CHECK(expect != 0, "%s: Python can't parse the date \"%s\"", feed_id, date);
    CHECK(w == (uint32_t) expect, "%s: date \"%s\" = %lu, want %ld", feed_id, date,
          (unsigned long) w, expect);
    if (items < ITEMS_MAX)
        when[items] = w;
    ++items;

    if (folded(title, t, sizeof t - 1, FOLD_ENT))
        ellipsize(t, sizeof t - 1);
    if (flags & F_GN) {
        cut_source(t);
        CHECK(!strstr(t, " - Reuters") && !strstr(t, " - Bloomberg") &&
              !strstr(t, " - WSJ") && !strstr(t, " - Lifehacker"),
              "%s: source not cut: %s", feed_id, t);
    }
    CHECK(t[0] && screen_ok(t) && clean(t, 0), "%s: title \"%s\"", feed_id, t);

    if (folded(author, who, WRAP_W, FOLD_ENT))
        ellipsize(who, WRAP_W);
    CHECK(screen_ok(who) && clean(who, 0), "%s: author \"%s\"", feed_id, who);
    if (!who[0])
        date_hhmm(w, who);

    b[0] = 0;
    if (flags & F_HN) {
        link_host(key, b, BODY_MAX);
        CHECK(b[0] == '(', "%s: no host in %s", feed_id, key);
    } else if (!(flags & F_GN)) {
        mode = (flags & F_XKCD) ? FOLD_IMG : FOLD_HTML;
        if (folded(body, b, BODY_MAX, mode))
            ellipsize(b, BODY_MAX);
        if (strchr(body, '<'))
            ++html_bodies;
        if (flags & F_XKCD)
            CHECK(!strstr(body, "title=\"") || b[0], "%s: no alt text", feed_id);
    }
    CHECK(strlen(b) <= BODY_MAX && screen_ok(b) && clean(b, 1), "%s: body \"%s\"",
          feed_id, b);

    if (verbose) {
        printf("%s #%u\n", feed_id, items);
        type_out(t, TITLE_ROWS, "T");
        type_out(who, 1, "W");
        if (b[0] && strcmp(b, t))
            type_out(b, BODY_ROWS, "B");
    }
    ++checked_items;
    free(date); free(key); free(title); free(author); free(body);
}

/* The visits a ticker would make to this feed. */
static void picks(void)
{
    unsigned n = items < ITEMS_MAX ? items : ITEMS_MAX, i, j, newer;
    uint32_t mark, top[3] = { 0, 0, 0 };

    if (!n)
        return;
    /* the first visit keeps the 3 newest */
    pick_begin(0, 3);
    for (i = 0; i < n; ++i)
        pick_add((uint8_t) i, when[i]);
    for (i = 0; i < n; ++i)
        for (j = 0; j < 3; ++j)
            if (when[i] > top[j]) {
                memmove(top + j + 1, top + j, (2 - j) * sizeof top[0]);
                top[j] = when[i];
                break;
            }
    CHECK(pick_n == (n < 3 ? n : 3), "%s: first visit kept %u", feed_id, pick_n);
    for (j = 0; j < pick_n; ++j)
        CHECK(when[pick_idx[j]] == top[j], "%s: pick %u is item %u (%lu), want %lu",
              feed_id, j, pick_idx[j], (unsigned long) when[pick_idx[j]],
              (unsigned long) top[j]);
    mark = pick_newest;

    /* nothing new: nothing kept */
    pick_begin(mark, 4);
    for (i = 0; i < n; ++i)
        pick_add((uint8_t) i, when[i]);
    CHECK(pick_n == 0, "%s: second visit kept %u", feed_id, pick_n);

    /* two new items, anywhere in the list */
    pick_begin(mark, 4);
    newer = n * 3 / 4;
    for (i = 0; i < n; ++i)
        pick_add((uint8_t) i, i == newer ? mark + 60 : i == 0 ? mark + 120 : when[i]);
    CHECK(pick_n == (newer ? 2 : 1) && pick_idx[0] == 0 && (!newer || pick_idx[1] == newer),
          "%s: new items at 0 and %u: kept %u (%u, %u)", feed_id, newer, pick_n,
          pick_idx[0], pick_idx[1]);
}

static void end_feed(void)
{
    if (!feed_id[0])
        return;
    CHECK(items > 0, "%s: no items", feed_id);
    picks();
    if (verbose)
        printf("== %s: %u items\n", feed_id, items);
}

/* ---- fixed cases --------------------------------------------------------- */

static void fixed(void)
{
    static const struct { const char *s; uint32_t want; } dates[] = {
        { "Thu, 03 Dec 2026 05:00:00 -0000", 849589200UL },
        { "Fri, 04 Dec 2026 11:21:45 -0500", 849716505UL },
        { "Fri, 04 Dec 2026 15:32:43 GMT", 849713563UL },
        { "Fri, 04 Dec 2026 10:32 EST", 849713520UL },
        { "4 Dec 2026 15:32:43 Z", 849713563UL },
        { "2026-12-04T11:00:12-05:00", 849715212UL },
        { "2026-12-03T15:47:14.123Z", 849628034UL },
        { "2000-01-01T00:00:00Z", 1 },          /* 0 means "no date" */
        { "2024-02-29T12:00:00+00:00", 762523200UL },
        { "2101-03-01T00:00:00Z", 3192393600UL },
        { "not a date", 0 },
        { "", 0 },
    };
    static const struct { const char *in; uint8_t mode; const char *want; } texts[] = {
        { "AT&T &amp; &lt;b&gt; &#039;x&#039;", FOLD_ENT, "AT&T & <b> 'x'" },
        { "<p>One.</p><p>Two <em>three</em>.</p>", FOLD_HTML, "One. Two three." },
        { "a<br/>b", FOLD_HTML, "a b" },
        { "x<script>var y = 1 < 2;</script>z", FOLD_HTML, "xz" },
        { "<a href=\"u\"><img src=\"s\" title=\"Alt &quot;text&quot; here\" "
          "alt=\"Name\"/></a>", FOLD_IMG, "Alt \"text\" here" },
        { "caf\xc3\xa9 \xe2\x80\x9cq\xe2\x80\x9d \xf0\x9f\x98\x80!", FOLD_ENT, "cafe \"q\" !" },
        { "tail &", FOLD_ENT, "tail &" },
        { "<!-- c --> ok", FOLD_HTML, "ok" },
    };
    char     out[64];
    unsigned i;

    for (i = 0; i < sizeof dates / sizeof dates[0]; ++i)
        CHECK(date_parse(dates[i].s) == dates[i].want, "date \"%s\" = %lu, want %lu",
              dates[i].s, (unsigned long) date_parse(dates[i].s),
              (unsigned long) dates[i].want);
    date_hhmm(849713563UL, out);
    CHECK(!strcmp(out, "15:32 UTC"), "hhmm %s", out);

    for (i = 0; i < sizeof texts / sizeof texts[0]; ++i) {
        folded(texts[i].in, out, sizeof out - 1, texts[i].mode);
        CHECK(!strcmp(out, texts[i].want), "fold \"%s\" -> \"%s\", want \"%s\"",
              texts[i].in, out, texts[i].want);
    }

    strcpy(out, "Stocks fall - again - Reuters");
    cut_source(out);
    CHECK(!strcmp(out, "Stocks fall - again"), "cut_source %s", out);
    link_host("https://www.an.dywa.ng/ecc.html", out, 40);
    CHECK(!strcmp(out, "(an.dywa.ng)"), "link_host %s", out);

    CHECK(!seen_has(0x12345678), "seen empty");
    seen_add(0x12345678);
    CHECK(seen_has(0x12345678), "seen");
    for (i = 0; i < SEEN_MAX; ++i)
        seen_add(i + 1);
    CHECK(!seen_has(0x12345678), "seen ring");
}

int main(int argc, char **argv)
{
    FILE *f;
    char *line = NULL, *tok[8];
    size_t cap = 0;
    int   n;

    if (argc > 1 && !strcmp(argv[1], "-v")) {
        verbose = 1;
        --argc;
        ++argv;
    }
    if (argc < 2 || !(f = fopen(argv[1], "r"))) {
        fprintf(stderr, "usage: test_feeds [-v] vectors.txt\n");
        return 2;
    }
    fixed();
    while (getline(&line, &cap, f) > 0) {
        line[strcspn(line, "\n")] = 0;
        for (n = 0, tok[0] = strtok(line, " "); tok[n] && n < 7; tok[++n] = strtok(NULL, " "))
            ;
        if (n >= 3 && !strcmp(tok[0], "F")) {
            end_feed();
            snprintf(feed_id, sizeof feed_id, "%s", tok[1]);
            flags = atoi(tok[2]);
            items = 0;
        } else if (n == 7 && !strcmp(tok[0], "I"))
            item(tok + 1);
    }
    end_feed();
    free(line);
    fclose(f);
    printf("%u items, %u with HTML bodies: %s (%d failure%s)\n", checked_items, html_bodies,
           fails ? "FAIL" : "ok", fails, fails == 1 ? "" : "s");
    return fails ? 1 : 0;
}
