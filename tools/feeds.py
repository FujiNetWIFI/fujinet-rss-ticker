"""feeds.py -- the ticker's feeds, in rotation order: the one source of truth
for tools/mkfeeds.py (the C table), tools/mkmast.py (the mastheads) and
tools/fakefeed.py (the rig's stand-in server).

Order: categories mixed, and the Google News feeds (GN) at least 4 slots
apart, so with a visit every 20 s or more no two GN requests come within
80 s (Google News answers 429 to back-to-back requests).

Each feed:
  id     short name: fixture tests/data/feeds/<id>.xml, logo
         assets/logos/<id>.*, the rig's URL http://127.0.0.1:8099/<id>
  name   as error rows type it (upper case, short)
  url    the final URL (no redirects: NPR, FT, Stratechery and Lifehacker
         redirect from the addresses usually given)
  kind   "rss" (RSS 2.0) or "atom"
  sorted True: newest first (in the saved copy, 2026-12-04). The 800, whose
         SIO makes every query slow, stops reading dates there once three in
         a row are old (src/main.c, SCAN_STOP); the rest are read in full,
         as their newest post can be anywhere (WSJ's was item 62)
  quirks set of:
         "gn"    Google News: the title ends " - Source"; the description
                 only repeats the title, so there is no snippet
         "hn"    Hacker News: the description is a "Comments" link; the
                 snippet is the story's host instead
         "xkcd"  the description is an <img>: the snippet is its title=
                 (the alt text)
"""


def gnews(site):
    return ("https://news.google.com/rss/search?q=when:24h+site:%s"
            "&hl=en-US&gl=US&ceid=US:en" % site)


FEEDS = [
    dict(id="bbc", name="BBC NEWS", kind="rss",
         url="https://feeds.bbci.co.uk/news/rss.xml"),
    dict(id="techcrunch", sorted=True, name="TECHCRUNCH", kind="rss",
         url="https://techcrunch.com/feed/"),
    dict(id="reuters", name="REUTERS", kind="rss", quirks={"gn"},
         url=gnews("reuters.com")),
    dict(id="kottke", sorted=True, name="KOTTKE", kind="atom",
         url="https://feeds.kottke.org/main"),
    dict(id="nyt", name="NY TIMES", kind="rss",
         url="https://rss.nytimes.com/services/xml/rss/nyt/HomePage.xml"),
    dict(id="wired", sorted=True, name="WIRED", kind="rss",
         url="https://www.wired.com/feed/rss"),
    dict(id="ft", name="FT", kind="rss",
         url="https://www.ft.com/rss/home/international"),
    dict(id="xkcd", sorted=True, name="XKCD", kind="rss", quirks={"xkcd"},
         url="https://xkcd.com/rss.xml"),
    dict(id="guardian", name="GUARDIAN", kind="rss",
         url="https://www.theguardian.com/international/rss"),
    dict(id="verge", sorted=True, name="THE VERGE", kind="atom",
         url="https://www.theverge.com/rss/index.xml"),
    dict(id="bloomberg", name="BLOOMBERG", kind="rss", quirks={"gn"},
         url=gnews("bloomberg.com")),
    dict(id="df", sorted=True, name="DARING FIREBALL", kind="atom",
         url="https://daringfireball.net/feeds/main"),
    dict(id="aljazeera", sorted=True, name="AL JAZEERA", kind="rss",
         url="https://www.aljazeera.com/xml/rss/all.xml"),
    dict(id="ars", sorted=True, name="ARS TECHNICA", kind="rss",
         url="https://feeds.arstechnica.com/arstechnica/index"),
    dict(id="wsj", name="WSJ", kind="rss", quirks={"gn"},
         url=gnews("wsj.com")),
    dict(id="stratechery", sorted=True, name="STRATECHERY", kind="rss",
         url="https://stratechery.com/feed/"),
    dict(id="npr", sorted=True, name="NPR", kind="rss",
         url="https://feeds.npr.org/1001/rss.xml"),
    dict(id="hn", name="HACKER NEWS", kind="rss", quirks={"hn"},
         url="https://news.ycombinator.com/rss"),
    dict(id="lifehacker", name="LIFEHACKER", kind="rss", quirks={"gn"},
         url=gnews("lifehacker.com")),
    dict(id="mittr", sorted=True, name="MIT TECH REVIEW", kind="rss",
         url="https://www.technologyreview.com/feed/"),
    dict(id="csstricks", sorted=True, name="CSS-TRICKS", kind="rss",
         url="https://css-tricks.com/feed/"),
]

for _f in FEEDS:
    _f.setdefault("quirks", set())
    _f.setdefault("sorted", False)
    assert _f["kind"] in ("rss", "atom"), _f["id"]
    assert len(_f["name"]) <= 16, _f["id"]

_gn = [i for i, f in enumerate(FEEDS) if "gn" in f["quirks"]]
for _a, _b in zip(_gn, _gn[1:] + [_gn[0] + len(FEEDS)]):
    assert _b - _a >= 4, "Google News feeds too close in the rotation"
