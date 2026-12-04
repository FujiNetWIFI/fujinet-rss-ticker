#!/usr/bin/env python3
"""fakefeed.py -- a stand-in for the 21 feeds, for the MAME rig.

Serves tests/data/feeds/<id>.xml at /<id> (build the ticker with
`make feeds FEED_BASE=http://127.0.0.1:8099/`). New posts are made by
cloning a feed's first item (RSS) or entry (Atom) as text, so each feed
keeps its own format and quirks, with a new title, link or id, date and
body.

  --add-each N    every Nth request of a feed adds a post to it
  --burst K       each addition is K posts
  --feeds A,B     only these feeds get posts (default: all)
  --insert-at N   new posts go in at item N (0 = the top), as unsorted
                  feeds (BBC, the Guardian, Google News) would have them;
                  feeds.py's newest-first ones always get them at the top
  --long N        new posts' bodies run on to N bytes (over the ticker's
                  drain limit, it closes the feed and opens it again)
  --redate ID     every Nth request also re-dates the feed's top item (a
                  story updated in place: the ticker must not show it twice)
  --status CODE   every feed answers CODE with an HTML page, as Cloudflare's
                  challenge does (403), a rate limit (429) or an outage (503)
  --status ID=CODE  only feed ID does
  --log FILE      one line per request: time, status, path, posts added

Dates come from a clock of its own, a minute a post past each feed's newest:
MAME's unthrottled seconds aren't the wall clock's.

Never point a ticker at the real sites in a loop: this is what the rig is
for.
"""

import argparse
import email.utils
import html
import os
import re
import sys
import threading
import time
from datetime import datetime, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from feeds import FEEDS  # noqa: E402

FEED_DIR = os.path.join(ROOT, "tests", "data", "feeds")

BODIES = [
    "Just tried it on a real 5200 through the FujiNet cart. Works great, "
    "even the keypad. Next up: the 2-port model.",
    "Has anyone got a spare CX52 controller? Mine has the classic dead "
    "fire button again.",
    "The new build fixes the scrolling glitch on the bottom row. "
    "Thanks for the quick turnaround!",
    "Status: soldering a new—well, new to me—power supply. "
    "Wish me luck …",
]
AUTHORS = ["Rig Tester", "Zoë Example", "A. Very Long Co-Author Name Indeed"]


def rfc822(ts):
    return email.utils.formatdate(ts, usegmt=True)


def iso(ts):
    return datetime.fromtimestamp(ts, timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def parse_date(s):
    s = s.strip()
    try:
        if len(s) > 4 and s[4] == "-":
            return datetime.fromisoformat(s.replace("Z", "+00:00")).timestamp()
        d = email.utils.parsedate_to_datetime(s)
        if d.tzinfo is None:
            d = d.replace(tzinfo=timezone.utc)
        return d.timestamp()
    except (ValueError, TypeError):
        return 0


def esc(s):
    return html.escape(s, quote=False)


class Feed:
    def __init__(self, fd, args):
        self.fd = fd
        self.atom = fd["kind"] == "atom"
        self.tag = "entry" if self.atom else "item"
        with open(os.path.join(FEED_DIR, fd["id"] + ".xml"), encoding="utf-8") as f:
            self.text = f.read()
        self.args = args
        self.requests = 0
        self.added = 0
        dates = re.findall(r"<(?:pubDate|published|updated)>([^<]*)<", self.text)
        self.clock = max([parse_date(d) for d in dates] + [0])
        self.lock = threading.Lock()

    def items(self):
        return [m for m in re.finditer(r"<%s[\s>].*?</%s>" % (self.tag, self.tag),
                                       self.text, re.S)]

    def new_item(self):
        first = self.items()[0].group(0)
        n = self.added
        self.clock += 60
        fid = self.fd["id"]
        quirks = self.fd["quirks"]
        title = "Rig post %d on %s" % (n, fid)
        if "gn" in quirks:
            title += " - " + self.fd["name"].title()
        body = BODIES[n % len(BODIES)]
        if self.args.long:
            body = (body + " ") * (self.args.long // len(body) + 1)
            body = body[:self.args.long]
        if "xkcd" in quirks:
            body = '<img src="https://imgs.xkcd.com/comics/x.png" title="%s" alt="x" />' % \
                html.escape(body)
        elif "gn" not in quirks:
            body = "<p>%s</p>" % html.escape(body, quote=False)
        link = "https://rig%d.example.com/%s/post/%d" % (n % 3, fid, n)

        it = re.sub(r"<title(\s[^>]*)?>.*?</title>",
                    lambda m: "<title%s>%s</title>" % (m.group(1) or "", esc(title)),
                    first, count=1, flags=re.S)
        it = re.sub(r"<link>.*?</link>", "<link>%s</link>" % link, it, count=1, flags=re.S)
        it = re.sub(r"<guid([^>]*)>.*?</guid>", r"<guid\1>%s</guid>" % link, it,
                    count=1, flags=re.S)
        it = re.sub(r"<id>.*?</id>", "<id>urn:rig:%s:%d</id>" % (fid, n), it, count=1, flags=re.S)
        it = re.sub(r"<pubDate>.*?</pubDate>", "<pubDate>%s</pubDate>" % rfc822(self.clock),
                    it, count=1, flags=re.S)
        it = re.sub(r"<published>.*?</published>",
                    "<published>%s</published>" % iso(self.clock), it, count=1, flags=re.S)
        it = re.sub(r"<updated>.*?</updated>", "<updated>%s</updated>" % iso(self.clock),
                    it, count=1, flags=re.S)
        author = AUTHORS[n % len(AUTHORS)]
        it = re.sub(r"<dc:creator>.*?</dc:creator>", "<dc:creator>%s</dc:creator>" % esc(author),
                    it, count=1, flags=re.S)
        it = re.sub(r"<name>.*?</name>", "<name>%s</name>" % esc(author), it, count=1, flags=re.S)
        for tag in ("description", "summary", "content"):
            it = re.sub(r"<%s(\s[^>]*)?>.*?</%s>" % (tag, tag),
                        lambda m, t=tag: "<%s%s>%s</%s>" % (t, m.group(1) or "", esc(body), t),
                        it, count=1, flags=re.S)
        self.added += 1
        return it

    def serve(self):
        """The feed's text for this request, and how many posts it added."""
        with self.lock:
            self.requests += 1
            added = 0
            want = self.args.feeds is None or self.fd["id"] in self.args.feeds
            if want and self.args.add_each and self.requests % self.args.add_each == 0:
                for _ in range(self.args.burst):
                    items = self.items()
                    # a newest-first feed adds at the top, as the real one
                    # does (the 800 stops reading it at the old posts)
                    at = 0 if self.fd["sorted"] else min(self.args.insert_at, len(items) - 1)
                    pos = items[at].start()
                    self.text = self.text[:pos] + self.new_item() + "\n" + self.text[pos:]
                    added += 1
            if self.fd["id"] in self.args.redate and self.requests % max(1, self.args.add_each) == 0:
                self.clock += 60
                top = self.items()[0]
                stamp = (iso if self.atom else rfc822)(self.clock)
                tag = "published" if self.atom else "pubDate"
                block = re.sub(r"<%s>.*?</%s>" % (tag, tag), "<%s>%s</%s>" % (tag, stamp, tag),
                               top.group(0), count=1, flags=re.S)
                self.text = self.text[:top.start()] + block + self.text[top.end():]
            return self.text, added


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--port", type=int, default=8099)
    ap.add_argument("--add-each", type=int, default=0)
    ap.add_argument("--burst", type=int, default=1)
    ap.add_argument("--feeds")
    ap.add_argument("--insert-at", type=int, default=0)
    ap.add_argument("--long", type=int, default=0)
    ap.add_argument("--redate", default="")
    ap.add_argument("--status", action="append", default=[])
    ap.add_argument("--log")
    args = ap.parse_args()
    args.feeds = set(args.feeds.split(",")) if args.feeds else None
    args.redate = set(filter(None, args.redate.split(",")))
    status = {}
    for s in args.status:
        if "=" in s:
            k, v = s.split("=", 1)
            status[k] = int(v)
        else:
            status["*"] = int(s)
    feeds = {fd["id"]: Feed(fd, args) for fd in FEEDS}
    log = open(args.log, "a") if args.log else None
    t0 = time.time()

    class Handler(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"

        def log_message(self, *a):
            pass

        def send(self, code, body, ctype):
            data = body.encode("utf-8")
            self.send_response(code)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)

        def do_GET(self):
            fid = self.path.strip("/").split("?")[0]
            added = 0
            if fid not in feeds:
                code = 404
                self.send(404, "<html><body>no such feed</body></html>", "text/html")
            elif fid in status or "*" in status:
                code = status.get(fid, status.get("*"))
                feeds[fid].requests += 1
                self.send(code, "<!DOCTYPE html><html><head><title>Just a moment...</title>"
                          "</head><body>Checking your browser</body></html>", "text/html")
            else:
                text, added = feeds[fid].serve()
                code = 200
                self.send(200, text, "application/rss+xml; charset=utf-8")
            if log:
                log.write("%.1f %d %s %d\n" % (time.time() - t0, code, self.path, added))
                log.flush()

    ThreadingHTTPServer(("127.0.0.1", args.port), Handler).serve_forever()


if __name__ == "__main__":
    main()
