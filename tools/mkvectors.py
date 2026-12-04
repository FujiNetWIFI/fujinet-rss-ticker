#!/usr/bin/env python3
"""mkvectors.py -- test vectors for tests/test_feeds.c from the saved feeds.

  mkvectors.py OUT

For each feed in tools/feeds.py, tests/data/feeds/<id>.xml is parsed, and
each item's values are written as the FujiNet's XML parser (lib/fnxml) would
answer them: an element's text is all its descendant text joined, entities
and CDATA already decoded. Each line is hex, so any byte gets through:

  F <id> <F_* flags>
  I <expected seconds since 2000 UTC> <date> <key> <title> <author> <body>

The expected date comes from Python's own parsers, for date.c to match.
"""

import os
import sys
import xml.etree.ElementTree as ET
from datetime import datetime, timezone
from email.utils import parsedate_to_datetime

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from feeds import FEEDS  # noqa: E402

EPOCH = datetime(2000, 1, 1, tzinfo=timezone.utc)
FLAGS = {"gn": 2, "hn": 4, "xkcd": 8}


def local(tag):
    return tag.rsplit("}", 1)[-1]


def child(e, name):
    for c in e:
        if local(c.tag) == name:
            return c
    return None


def text(e):
    return "".join(e.itertext()) if e is not None else ""


def expected(s):
    s = s.strip()
    if not s:
        return 0
    try:
        if len(s) > 4 and s[4] == "-":
            dt = datetime.fromisoformat(s.replace("Z", "+00:00"))
        else:
            dt = parsedate_to_datetime(s)
        if dt.tzinfo is None:
            dt = dt.replace(tzinfo=timezone.utc)
        return int((dt - EPOCH).total_seconds())
    except (ValueError, TypeError):
        return 0


def hx(s):
    return s.encode("utf-8").hex() or "-"


def main():
    out = open(sys.argv[1], "w")
    for fd in FEEDS:
        root = ET.parse(os.path.join(ROOT, "tests", "data", "feeds", fd["id"] + ".xml")).getroot()
        flags = (1 if fd["kind"] == "atom" else 0) | sum(FLAGS[q] for q in fd["quirks"])
        out.write("F %s %d\n" % (fd["id"], flags))
        if fd["kind"] == "atom":
            items = [e for e in root if local(e.tag) == "entry"]
        else:
            items = [e for e in child(root, "channel") if local(e.tag) == "item"]
        for it in items:
            if fd["kind"] == "atom":
                date = text(child(it, "published")) or text(child(it, "updated"))
                key = text(child(it, "id"))
                a = child(it, "author")
                author = text(child(a, "name")) if a is not None else ""
                body = text(child(it, "summary")) or text(child(it, "content"))
            else:
                date = text(child(it, "pubDate"))
                key = text(child(it, "link"))
                author = text(child(it, "creator"))
                body = text(child(it, "description"))
            out.write("I %d %s %s %s %s %s\n" % (expected(date), hx(date), hx(key),
                                                 hx(text(child(it, "title"))),
                                                 hx(author), hx(body)))
    out.close()


if __name__ == "__main__":
    main()
