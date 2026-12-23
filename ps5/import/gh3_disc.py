#!/usr/bin/env python3
"""gh3_disc.py <disc image> <out>: the files of a Guitar Hero III disc (Xbox 360) that gh3_songs.py needs, lower case."""
import os, re, struct, sys

f = open(sys.argv[1], "rb")
for base in (0, 0xFD90000, 0x2080000, 0x18300000):
    f.seek(base + 0x10000)
    if f.read(20) == b"MICROSOFT*XBOX*MEDIA":
        break
else:
    raise SystemExit("not an Xbox disc image")
root = struct.unpack("<II", f.read(8))
found = []


def walk(sector, size, path):
    f.seek(base + sector * 2048)
    d, todo, seen = f.read(size), [0], set()
    while todo:
        o = todo.pop()
        if o in seen or o + 14 > len(d):
            continue
        seen.add(o)
        left, right, at, length, flags, n = struct.unpack_from("<HHIIBB", d, o)
        if left == 0xFFFF:
            continue
        name = d[o + 14:o + 14 + n].decode("latin1")
        todo += [c * 4 for c in (left, right) if c]
        if not flags & 16:
            found.append((path + name, at, length))
        elif length:
            walk(at, length, path + name + "/")


walk(*root, "")
os.makedirs(sys.argv[2], exist_ok=True)
count = 0
for name, at, length in sorted(found, key=lambda x: x[1]):
    u = name.upper()
    if not (u.startswith("DATA/MUSIC/") or "/SONGS/" in u or re.search(r"PAK/QB\.P", u)) or re.search("TUTORIAL|SYNCTEST|MUTETEST", u):
        continue
    f.seek(base + at * 2048)
    with open(f"{sys.argv[2]}/{name.split('/')[-1].lower()}", "wb") as o:
        while length:
            b = f.read(min(length, 1 << 22))
            if not b:
                raise SystemExit(f"{name}: the image ends early")
            o.write(b)
            length -= len(b)
    count += 1
print(count, "files")
