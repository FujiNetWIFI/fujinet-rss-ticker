/*
 * date.h -- feed dates to a number that orders them.
 *
 * RSS 2.0 dates are RFC 822 ("Fri, 04 Dec 2026 15:32:43 GMT", "+0000",
 * "-0500", "EST"...); Atom's are ISO 8601 ("2026-12-04T11:00:12-05:00",
 * "...Z", fractions of a second). Both become seconds since 2000-01-01 UTC.
 *
 * Portable: the same file builds on the host (tests) and with cc65.
 */

#ifndef DATE_H
#define DATE_H

#include <stdint.h>

/* Seconds since 2000-01-01 00:00 UTC; 0 when s isn't a date. */
uint32_t date_parse(const char *s);

/* "HH:MM UTC" into out (10 bytes); "" for 0. */
void     date_hhmm(uint32_t when, char *out);

#endif /* DATE_H */
