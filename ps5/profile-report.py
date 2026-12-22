#!/usr/bin/env python3
"""Names the samples of /app0/profile-N.txt (src/ps5/ps5_profile_log.cpp).

usage: profile-report.py SYMBOLS PROFILE...
SYMBOLS is the output of: llvm-nm -C --defined-only -n llvm-pie.elf (the build's ps5-link/link folder)
"""
import bisect
import collections
import sys

addresses, names = [], []
for line in open(sys.argv[1], errors="replace"):
    parts = line.rstrip("\n").split(" ", 2)
    if len(parts) == 3 and parts[1] in "tTwW":
        addresses.append(int(parts[0], 16))
        names.append(parts[2].replace("(anonymous namespace)", "{anon}").split("(")[0][-90:])


def name(offset):
    i = bisect.bisect_right(addresses, offset) - 1
    return names[i] if i >= 0 else hex(offset)


totals = collections.Counter()
hits = collections.defaultdict(collections.Counter)
for path in sys.argv[2:]:
    thread = ""
    for line in open(path, errors="replace"):
        parts = line.split(None, 2)
        if parts[0] == "thread":
            thread = parts[2].strip() if len(parts) > 2 else "?"
            totals[thread] += int(parts[1])
            continue
        parts = line.split()
        count, rip, callers = int(parts[0]), int(parts[1], 16), [int(p, 16) for p in parts[2:]]
        inside = rip <= addresses[-1] + 0x10000
        hits[thread][name(rip) if inside else "[system] from " + " < ".join(name(c).replace("std::__1::", "")[-60:] for c in callers if c)] += count
for thread, total in totals.most_common():
    print(f"\n== {thread}: {total} samples")
    for where, count in hits[thread].most_common(28):
        print(f"{count * 100 / total:5.1f}%  {where}")
