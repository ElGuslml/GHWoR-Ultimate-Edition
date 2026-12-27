#!/usr/bin/env python3
"""The songs of a Guitar Hero III disc (Xbox 360) as song folders that `ghwor-import songs` reads.

gh3_songs.py <files> <out> [--ini <folder of song folders>] [--jobs n] [song ...]

<files>: the disc's DATA/MUSIC/*.fsb.xen, DATA/COMPRESSED/SONGS/*_song.pak.xen and DATA/COMPRESSED/PAK/qb.pa[kb].xen, in one
folder, lower case (gh3_disc.py takes them from the disc image). A song becomes <out>/<name>/ with notes.chart (guitar and
rhythm guitar or bass, four difficulties, star power), song.ini, and song, guitar and rhythm .wav: the disc's
XMA decoded by ffmpeg, no second loss. The disc has no genre and no album: --ini takes both, and the cover, from song
folders of the same title. Needs ffmpeg.
"""
import argparse, binascii, concurrent.futures, os, re, shutil, struct, subprocess, zlib

RES = 480
STEP = 2.95  # hammer_on_measure_scale: a natural HOPO is a note within a beat / 2.95 of the one before
OTHER_TITLES = {"Guitar Battle vs. Lou": "The Devil Went Down to Georgia", "Down 'N Dirty": "Down N' Dirty"}
LEVELS = [("easy", "Easy"), ("medium", "Medium"), ("hard", "Hard"), ("expert", "Expert")]


def key(s):
    return binascii.crc32(s.lower().encode()) ^ 0xFFFFFFFF


def inflate(path):
    return zlib.decompress(open(path, "rb").read(), -15)


def pak(folder, name):
    """The pak's files as (type, bytes); the bytes are in the .pab when there is one."""
    p = inflate(f"{folder}/{name}.pak.xen")
    entries, o = [], 0
    while o + 32 <= len(p):
        kind, off, size, _, _, _, _, flags = struct.unpack_from(">8I", p, o)
        if kind in (key(".last"), key("last")):
            break
        entries.append((kind, off + o, size))
        o += 32 + (160 if flags & 32 else 0)
    body, first = p, 0
    if os.path.exists(f"{folder}/{name}.pab.xen"):
        body, first = inflate(f"{folder}/{name}.pab.xen"), min(e[1] for e in entries)
    return [(k, body[a - first:a - first + n]) for k, a, n in entries]


def globals_of(b):
    out, o, file = {}, 28, b[36:40]
    while o + 20 <= len(b):
        kind, k, _, value = struct.unpack_from(">4I", b, o)
        if kind >> 16 == 0x20 and b[o + 8:o + 12] == file:
            out[k] = value
            o += 20
        else:
            o += 4
    return out


def array(b, a):
    kind, n = struct.unpack_from(">2I", b, a)
    if kind == 0x10000 or not n:
        return []
    v = [struct.unpack_from(">I", b, a + 8)[0]] if n == 1 else list(struct.unpack_from(f">{n}I", b, struct.unpack_from(">I", b, a + 8)[0]))
    if kind == 0x10C00:
        return [array(b, x) for x in v]
    return [x - (1 << 32) if x >> 31 else x for x in v]


def struct_of(b, a):
    out, o = {}, struct.unpack_from(">I", b, a + 4)[0]
    while o:
        kind, k, v, nxt = struct.unpack_from(">4I", b, o)
        if kind == 0x830000:
            v = b[v:b.index(0, v)].decode("latin1")
        elif kind == 0x840000:
            e = v
            while b[e:e + 2] != b"\0\0":
                e += 2
            v = b[v:e].decode("utf-16-be").replace("\\L", "")
        out[k] = (kind, v)
        o = nxt
    return out


def song_list(folder):
    want, out = key("permanent_songlist_props"), {}
    for _, b in pak(folder, "qb"):
        g = globals_of(b) if len(b) > 40 else {}
        if want in g:
            for kind, a in struct_of(b, g[want]).values():
                if kind == 0x8A0000:
                    p = {k: v for k, (_, v) in struct_of(b, a).items()}
                    if key("name") in p:
                        out[p[key("name")].lower()] = p
    return out


def step_of(props):
    own = props.get(key("hammer_on_measure_scale"))  # Holiday In Cambodia's: 1.95
    return struct.unpack(">f", struct.pack(">I", own))[0] if own else STEP


class Chart:
    def __init__(self, folder, name, step=STEP):
        self.name, self.step = name, step
        self.b = next(b for k, b in pak(folder, name + "_song") if k == key(".qb"))
        self.g = globals_of(self.b)
        self.bars = self.get("fretbars")
        self.signs = self.get("timesig")

    def get(self, what):
        k = key(f"{self.name}_{what}")
        return array(self.b, self.g[k]) if k in self.g else []

    def tick(self, ms):
        import bisect
        f = self.bars
        i = min(max(bisect.bisect_right(f, ms) - 1, 0), len(f) - 2)
        return round((i + (ms - f[i]) / (f[i + 1] - f[i])) * RES)

    def beat(self, ms):
        import bisect
        f = self.bars
        i = min(max(bisect.bisect_right(f, ms) - 1, 0), len(f) - 2)
        return f[i + 1] - f[i]

    def notes(self, track, level):
        """(ms, length ms, frets, HOPO). Bit 5 of the disc's frets turns the natural strum or HOPO round."""
        v, out, last = self.get(f"song_{track}{level}"), [], None
        for ms, length, bits in zip(v[0::3], v[1::3], v[2::3]):
            frets = bits & 31
            chord = frets & (frets - 1)
            natural = bool(last and not chord and frets != last[1] and self.tick(ms) - self.tick(last[0]) <= RES / self.step)
            out.append((ms, length, frets, natural != bool(bits & 32)))
            last = (ms, frets)
        return out


def chart_text(c, title, coop):
    f = c.bars
    if f[0] != 0:
        raise ValueError("the first beat is not at 0")
    t = ["[Song]", "{", f'  Name = "{title}"', "  Offset = 0", f"  Resolution = {RES}", "}", "[SyncTrack]", "{"]
    sign = {c.tick(ms): (n, d) for ms, n, d in c.signs}
    now = 0.0  # the time that the chart's own tempos reach, so that their rounding does not add up
    for i in range(len(f) - 1):
        if i * RES in sign:
            n, d = sign[i * RES]
            t.append(f"  {i * RES} = TS {n}" + (f" {d.bit_length() - 1}" if d != 4 else ""))
        bpm = round(60e6 / (f[i + 1] - now))
        now += 60e6 / bpm
        t.append(f"  {i * RES} = B {bpm}")
    t.append("}")
    lead, second = ("guitarcoop_", "rhythmcoop_") if coop else ("", "rhythm_")
    for track, name in ((lead, "Single"), (second, "DoubleBass")):
        for level, Level in LEVELS:
            notes = c.notes(track, level)
            if not notes:
                continue
            rows, last = [], None
            for ms, length, frets, hopo in notes:
                a = c.tick(ms)
                hold = max(0, c.tick(ms + length) - a) if length > c.beat(ms) / 2 else 0
                rows += [(a, 0, f"N {n} {hold}") for n in range(5) if frets >> n & 1]
                natural = bool(last and not frets & (frets - 1) and last[1] != frets and a - last[0] <= RES // 3 + 1)
                if hopo != natural:
                    rows.append((a, 1, "N 5 0"))
                last = (a, frets)
            for ms, length, _ in c.get(f"{track}{level}_star"):
                a = c.tick(ms)
                rows.append((a, 2, f"S 2 {max(1, c.tick(ms + length) - a)}"))
            t += [f"[{Level}{name}]", "{"] + [f"  {a} = {x}" for a, _, x in sorted(rows)] + ["}"]
    return "\n".join(t) + "\n"


TABLE = None


def bank(path):
    """An FSB3 bank's sounds: {name: (frames, rate, channels, XMA bytes)}."""
    global TABLE
    if not TABLE:
        turn = [int(f"{i:08b}"[::-1], 2) for i in range(256)]
        TABLE = [bytes(turn[b ^ k] for b in range(256)) for k in b"5atu6w4zaw"]
    raw = open(path, "rb").read()
    x = bytearray(len(raw))
    for i, t in enumerate(TABLE):
        x[i::10] = raw[i::10].translate(t)
    if x[:4] != b"FSB3":
        raise ValueError("not an FSB3 bank")
    n, head = struct.unpack_from("<2I", x, 4)
    q, at, out = 24, 24 + head, {}
    for _ in range(n):
        size = struct.unpack_from("<H", x, q)[0]
        name = bytes(x[q + 2:q + 32]).split(b"\0")[0].decode()
        frames, length, _, _, mode, rate = struct.unpack_from("<6I", x, q + 32)
        channels = struct.unpack_from("<H", x, q + 62)[0]
        out[name] = (frames, rate, channels, bytes(x[at:at + length]))
        at += length
        q += size
    return out


def wav(sound, path):
    frames, rate, channels, data = sound
    fmt = struct.pack("<HHHHHBB", 0x165, 16, 0, 0, 1, 0, 3) + struct.pack("<IIIIBBH", 0, rate, 0, 0, 0, channels, 3 if channels == 2 else 1)
    riff = b"WAVEfmt " + struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(data)) + data
    r = subprocess.run(["ffmpeg", "-v", "error", "-i", "pipe:0", "-f", "s16le", "-c:a", "pcm_s16le", "pipe:1"],
                       input=b"RIFF" + struct.pack("<I", len(riff)) + riff, capture_output=True)
    pcm = r.stdout[:frames * channels * 2]
    short = frames - len(pcm) // (channels * 2)
    if r.stderr or short > 4096:
        raise ValueError(f"{os.path.basename(path)}: {short} frames missing {r.stderr[-200:]!r}")
    pcm += bytes(short * channels * 2)
    with open(path, "wb") as o:
        o.write(b"RIFF" + struct.pack("<I", 36 + len(pcm)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, channels, rate, rate * channels * 2,
                channels * 2, 16) + b"data" + struct.pack("<I", len(pcm)) + pcm)


def plain(s):
    return re.sub(r"[^a-z0-9]", "", s.lower().replace("&", "and").replace("'n", "and").replace("the ", ""))


def convert(a, name, props, extra):
    c = Chart(a.files, name, step_of(props))
    sounds = bank(f"{a.files}/{name}.fsb.xen")
    done = []
    for coop in (False, True):
        if coop and not c.get("song_guitarcoop_expert"):
            continue
        title = props[key("title")].strip() + (" (Co-op)" if coop else "")
        artist, year = props[key("artist")].strip(), re.sub(r"\D", "", props.get(key("year"), ""))
        folder = f"{a.out}/{name}{'_coop' if coop else ''}"
        os.makedirs(folder, exist_ok=True)
        with open(folder + "/notes.chart", "w", encoding="utf-8") as o:
            o.write(chart_text(c, title, coop))
        for part in ("song", "guitar", "rhythm"):
            start = f"{name}_{'coop_' if coop else ''}{part}"
            hits = [s for n, s in sounds.items() if n.lower().startswith(start[:29])]
            if len(hits) != 1:
                raise ValueError(f"{len(hits)} sounds named {start}")
            if not a.charts_only:
                wav(hits[0], f"{folder}/{part}.wav")
        more = extra.get(plain(OTHER_TITLES.get(title, title)), {})
        with open(folder + "/song.ini", "w", encoding="utf-8") as o:
            o.write(f"[song]\nname = {title}\nartist = {artist}\nalbum = {more.get('album', '')}\ngenre = {more.get('genre', 'Rock')}\n"
                    f"year = {year}\ncharter = Neversoft\nplaylist_track = {more.get('playlist_track', '')}\nghwor_game = gh3\n"
                    f"hopo_frequency = {RES // 3 + 1}\n")
        if more.get("cover"):
            shutil.copy(more["cover"], folder)
        done.append(f"{folder.split('/')[-1]}: {title}, {artist}, {year}, {len(c.notes('guitarcoop_' if coop else '', 'expert'))} notes"
                    + ("" if more else ", NO GENRE"))
    return done


def main():
    p = argparse.ArgumentParser()
    p.add_argument("files")
    p.add_argument("out")
    p.add_argument("--ini")
    p.add_argument("--jobs", type=int, default=4)
    p.add_argument("--charts-only", action="store_true")
    p.add_argument("songs", nargs="*")
    a = p.parse_args()
    extra = {}
    for d in sorted(os.listdir(a.ini)) if a.ini else []:
        ini = dict(re.findall(r"^(\w+)\s*=\s*(.*?)\s*$", open(f"{a.ini}/{d}/song.ini", encoding="utf-8", errors="replace").read(), re.M))
        cover = [f"{a.ini}/{d}/{f}" for f in os.listdir(f"{a.ini}/{d}") if f.startswith("album.")]
        extra[plain(ini["name"])] = ini | {"cover": cover[0] if cover else ""}
    props = song_list(a.files)
    names = a.songs or sorted(f[:-len("_song.pak.xen")] for f in os.listdir(a.files) if f.endswith("_song.pak.xen"))
    failed = 0
    with concurrent.futures.ProcessPoolExecutor(a.jobs) as pool:
        jobs = {n: pool.submit(convert, a, n, props[n], extra) for n in names}
        for n, j in jobs.items():
            try:
                print("\n".join(j.result()), flush=True)
            except Exception as e:
                failed += 1
                print(f"{n}: FAILED {e!r}", flush=True)
    print(f"{len(names) - failed} of {len(names)} converted")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
