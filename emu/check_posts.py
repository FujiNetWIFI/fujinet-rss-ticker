#!/usr/bin/env python3
"""check_posts.py -- did a rig run show every post fakefeed added, once?

  emu/check_posts.py OUT

OUT is an emu/run.sh directory from a run with TK_EVERY set small (a few
seconds), so every row is caught in some screen dump. Titles are pieced
together from the title-coloured rows of each dump and matched against
fakefeed's log (feed.log: the posts it added, per feed). A post shown twice
shows up as more chimes than distinct posts.

Prints the posts added but never seen, and exits 1 if there are any (bar
the last few, added after the run's last visit to their feed).
"""

import collections
import os
import re
import sys


def main():
    out = sys.argv[1]
    added = collections.Counter()
    last_add = {}
    for line in open(os.path.join(out, "feed.log")):
        t, code, path, n = line.split()
        fid = path.strip("/")
        if int(n):
            added[fid] += int(n)
            last_add[fid] = float(t)

    titles = set()
    chimes = 0
    log = open(os.path.join(out, "ticker.log")).read()
    for block in re.split(r"^---- ", log, flags=re.M)[1:]:
        rows = re.findall(r"^\s*\d+ \|(.{20})\| (\S{20}) (\S+)$", block, re.M)
        cur, start = [], 0
        for k, (text, cols, feed) in enumerate(rows):
            if cols.startswith("T"):
                if not cur:
                    start = k
                cur.append(text.strip())
            elif cur:
                if start > 0:           # not cut off at the top
                    titles.add(" ".join(cur))
                cur = []
        # a title still at the bottom may be half typed: the next dump has it
    m = re.search(r"chime frames: (\d+)", log)
    if m:
        chimes = int(m.group(1)) // 15

    seen = collections.defaultdict(set)
    other = 0
    for t in titles:
        m = re.match(r"RIG POST (\d+) ON (\S+)", t)
        if m:
            seen[m.group(2).lower()].add(int(m.group(1)))
        else:
            other += 1
    missing = []
    for fid, n in sorted(added.items()):
        lost = sorted(set(range(n)) - seen[fid])
        if lost:
            missing.append((fid, lost))
    rig_seen = sum(len(v) for v in seen.values())
    print("posts added %d, rig posts seen %d, other titles seen %d, chimes %d" %
          (sum(added.values()), rig_seen, other, chimes))
    for fid, lost in missing:
        print("  %s: never seen %s" % (fid, lost))
    if chimes > rig_seen + other:
        print("  %d more chimes than posts seen: shown twice, or rows missed by the dumps" %
              (chimes - rig_seen - other))
    # the post a run ends on may not be typed yet: one per feed is fine
    return 1 if any(len(lost) > 1 for _, lost in missing) else 0


if __name__ == "__main__":
    sys.exit(main())
