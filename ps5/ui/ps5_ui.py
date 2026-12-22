#!/usr/bin/env python3
"""The game's own screens with a PS5's buttons and words, not an Xbox 360's.

    ps5_ui.py <data/compressed of the game> <out folder> [previews folder]

Reads ui_shared, qs and tutorial_vocals .pak.xen (never written), and writes changed copies and compress.toc.xen to the
out folder: the button font (buttons_x360.fnt, every prompt of the game draws from it), the English texts and the three
pictures of an Xbox 360 controller in the vocals tutorial. Runs on a Mac (sips draws the SVG). The copies hold the
game's data: they never go into git."""
import os, re, struct, subprocess, sys, tempfile, zlib
import art, xenos_dxt as dxt

BLOCK = 0x80000
KEYS = (0x6E365356, 0x886139EC, 0x307DDF28)  # c:/gh6_burn/data/ui_images/training/tutorial_controller_*_xen.img.xen, as the disc's dbg.pak names them


def key(s): return zlib.crc32(s.lower().replace('/', '\\').encode()) ^ 0xffffffff


class Pak:
    def __init__(self, path):
        d = open(path, 'rb').read(); self.size = len(d); self.chunks = []; self.raw = bytearray(); p = 0
        while True:
            assert d[p:p + 4] == b'CHNK', path
            h, cs, sz, _, us, uo = struct.unpack_from('>6I', d, p + 4)
            self.raw += zlib.decompressobj(-15).decompress(d[p + h:p + h + cs]); assert len(self.raw) == uo + us
            self.chunks.append(d[p:p + h + cs])
            if sz == 0xffffffff: break
            p += sz
        self.was = bytes(self.raw)

    def entry(self, full):
        p = 0
        while p + 32 <= len(self.raw):
            t, off, sz, k, f, s, _, fl = struct.unpack_from('>8I', self.raw, p)
            if f == full or k == full: return p, p + off, sz
            if t == 0: break
            p += 32 + (160 if fl & 0x20 else 0)
        raise SystemExit('entry %08X not found' % full)

    def save(self, path):
        """The chunks that did not change as they were; the size on disk of the whole is returned."""
        assert len(self.raw) == len(self.was)
        out = []
        for i, c in enumerate(self.chunks):
            a, b = i * BLOCK, min((i + 1) * BLOCK, len(self.raw)); new = bytes(self.raw[a:b])
            if new != self.was[a:b]:
                z = min((o.compress(new) + o.flush() for o in (zlib.compressobj(9, zlib.DEFLATED, -15, m, s) for m in (8, 9) for s in (0, 1))), key=len)
                c = c[:0x80] + z
            out.append(bytearray(c))
        sizes = [dxt.up(len(c), 2048) for c in out]; total = sum(sizes)
        for i, c in enumerate(out):
            last = i == len(out) - 1
            struct.pack_into('>6I', c, 4, 0x80, len(c) - 0x80, 0xffffffff if last else sizes[i], 0 if last else sizes[i + 1],
                             min(BLOCK, len(self.raw) - i * BLOCK), i * BLOCK)
        d = b''.join(bytes(c).ljust(s if i < len(out) - 1 else 0, b'\0') for i, (c, s) in enumerate(zip(out, sizes)))
        disk = total + 0x80 * len(out)  # as compress.toc has it
        open(path, 'wb').write(d.ljust(dxt.up(disk, 32768), b'\0'))
        again = Pak(path); assert again.raw == self.raw, path
        return disk, sum(bytes(a) != b for a, b in zip(out, self.chunks))


def draw(w, h, body):
    with tempfile.TemporaryDirectory() as t:
        open(t + '/a.svg', 'w').write(art.svg(w, h, body))
        subprocess.run(['sips', '-s', 'format', 'png', t + '/a.svg', '--out', t + '/a.png'], check=True, stdout=subprocess.DEVNULL)
        im = dxt.shrink(t + '/a.png')
    assert (len(im[0]), len(im)) == (w, h), (len(im[0]), len(im)); return im


def over(im, pic, x0, y0, clear=None):
    if clear:
        for y in range(clear[1], clear[3]):
            for x in range(clear[0], clear[2]): im[y][x] = (0, 0, 0, 0)
    for y, row in enumerate(pic):
        for x, c in enumerate(row): im[y0 + y][x0 + x] = c


def buttons(pak, previews):
    p, at, size = pak.entry(key('buttons_x360')); W, H, PITCH, PIC = 508, 208, 128, at + 0x22000
    im = dxt.decode(bytes(pak.raw[PIC:at + size]), W, H, PITCH); old = [r[:] for r in im]
    glyph = lambda c: struct.unpack_from('>H', pak.raw, at + 0x18 + 2 * ord(c))[0]
    place = lambda c: at + 0x200a8 + 36 * glyph(c)
    rects = {}
    for c in art.OWN:
        u0, v0, _, _, w, h = struct.unpack_from('>6f', pak.raw, place(c)); rects[c] = (round(u0 * W), round(v0 * H), int(w), int(h))
    over(im, [], 0, 0, (0, 111, rects['j'][0] - 1, 160)); over(im, [], 0, 0, (0, 160, W, H))  # where the glyphs that go were
    for c, (x, y, w, h) in rects.items(): over(im, draw(w, h, art.OWN[c](w, h)), x, y)
    for make, w, (x, y), names in art.BOTH:
        over(im, draw(w, 48, make()), x, y)
        for c in names: struct.pack_into('>9f', pak.raw, place(c), x / W, y / H, (x + w) / W, (y + 48) / H, w, 48, 0, 0, 0)
    # Only the blocks with a changed texel: the other glyphs stay as they were to the bit.
    for by in range(H // 4):
        for bx in range(W // 4):
            if any(im[by * 4 + i // 4][bx * 4 + i % 4] != old[by * 4 + i // 4][bx * 4 + i % 4] for i in range(16)):
                dxt.put(pak.raw, PIC, im, PITCH, bx * 4, by * 4, bx * 4 + 4, by * 4 + 4)
    if previews: dxt.png(previews + '/font.png', dxt.decode(bytes(pak.raw[PIC:at + size]), W, H, PITCH), (60, 60, 80), 2)


def tutorial(pak, previews):
    for name, k, w, h in (('face_buttons_xen', KEYS[0], 512, 512), ('left_bumper_xen', KEYS[1], 256, 128), ('left_trigger_xen', KEYS[2], 256, 128)):
        _, at, size = pak.entry(k); pic = at + 0x1000; pitch = w // 4
        im = dxt.decode(bytes(pak.raw[pic:at + size]), w, h, pitch); box = (0, 0, w, h)
        if h == 512: over(im, draw(w, h, art.controller()), 0, 0)
        elif 'bumper' in name: box = (12, 63, 86, 112); over(im, draw(70, 48, art.shoulder('L1', False, 70, 48)), 14, 62, box)
        else: box = (16, 16, 88, 68); over(im, draw(65, 47, art.shoulder('L2', True, 65, 47)), 20, 18, box)
        dxt.put(pak.raw, pic, im, pitch, *box)
        if previews: dxt.png(f'{previews}/{name}.png', dxt.decode(bytes(pak.raw[pic:at + size]), w, h, pitch), (60, 60, 80))


# In this order. None makes a text longer.
WORDS = [(r'Xbox Dashboard', 'PS5 home menu'), (r'Xbox\\_360', 'PS5'), (r'\bSTART button\b', 'OPTIONS'), (r'Press A to reconnect mic or B to', r'Press \\b3 to reconnect mic or \\b2 to'),
         (r'\bGamertag\b', 'Username'), (r'\bGAMERTAG\b', 'USERNAME'), (r'\bGamer Card\b', 'Profile'), (r'\bGAMER CARD\b', 'PROFILE'),
         (r'\ba Xbox LIVE\b', 'an Xbox LIVE'), (r'Xbox LIVE Gold Membership', 'online membership'),
         (r'\b([Aa])n Xbox 360 ([Hh])eadset', r'\1 \2eadset'), (r'Xbox 360 (HEADSET|[Hh]eadset)', r'\1'),
         (r'\bPlease sign into Xbox LIVE\b', 'Please sign in'), (r'\bsigned in ?to Xbox LIVE\b', 'signed in online'),
         (r'(Xbox LIVE) (enabled )?[Gg]amer [Pp]rofile', r'\1 \2profile'),
         (r'Xbox LIVE(?= (?:multiplayer|enabled|profile|PARTY|[Pp]arty|PLAYERS|FRIENDS|MULTIPLAYER|privileges|game|features|play)\b)', 'online'),
         (r'\bgo on to Xbox LIVE\b', 'go online'), (r'\b([Cc]onnected|CONNECTED|[Cc]onnecting|CONNECT|[Cc]onnect)(?: to|) Xbox LIVE\b(?! game)', r'\1 online'),
         (r'\bon Xbox LIVE\b', 'online'), (r'Xbox LIVE', 'online play'),
         (r'Xbox 360 Controller', 'DualSense controller'), (r'\(Xbox 360\)', '(PS5)'), (r'Xbox 360', 'PS5'),
         (r'Gamer Profile|gamer profile', 'profile'), (r'GAMER PROFILE', 'PROFILE'), (r'\bachievements\b', 'trophies'), (r'\bACHIEVEMENTS\b', 'TROPHIES'),
         (r'\bAchievements\b', 'Trophies'), (r'\bachievement\b', 'trophy'), (r'\bonline play play\b', 'online play')]


def reword(t):
    if t.startswith('\\L'): return t  # the developers' own, never shown
    n = t
    for a, b in WORDS: n = re.sub(a, b, n)
    if n != t and not re.search('[a-z]{2}', re.sub(r'Xbox|\\[a-z]\S?|%[a-z]', '', t)): n = re.sub(r'online play|online|headset|trophies|profile', lambda m: m[0].upper(), n)
    return n


def texts(pak):
    changed = {}; p = 0
    while p + 32 <= len(pak.raw):
        t, off, sz, _, _, _, _, fl = struct.unpack_from('>8I', pak.raw, p)
        if t != key('.qs'): break
        a = p + off; b = bytes(pak.raw[a:a + sz])
        if b[:2] in (b'\xff\xfe', b'\xfe\xff'):
            code = 'utf-16-le' if b[0] == 0xff else 'utf-16-be'; s = b[2:].decode(code)
            def line(m):
                n = reword(m[2])
                if n != m[2]: changed[m[1]] = (m[2], n)
                return m[1] + ' "' + n + '"'
            n = re.sub(r'([0-9A-Fa-f]{8}) "(.*?)"(?=[\r\n])', line, s, flags=re.S)
            if n != s:
                e = b[:2] + n.encode(code); room = dxt.up(sz, 32); assert len(e) <= room and not any(pak.raw[a + sz:a + room]), (len(e), sz, n)
                pak.raw[a:a + room] = e.ljust(room, b'\0'); struct.pack_into('>I', pak.raw, p + 8, len(e))
        p += 32 + (160 if fl & 0x20 else 0)
    return changed


def main():
    src, out = sys.argv[1:3]; previews = sys.argv[3] if len(sys.argv) > 3 else None
    os.makedirs(out + '/PAK', exist_ok=True); toc = bytearray(open(src + '/compress.toc.xen', 'rb').read())
    for name in ('ui_shared', 'qs', 'tutorial_vocals'):
        pak = Pak(f'{src}/PAK/{name}.pak.xen')
        if name == 'ui_shared': buttons(pak, previews)
        elif name == 'qs':
            changed = texts(pak)
            if previews: open(previews + '/texts.txt', 'w').write(''.join(f'{k}\n  {a}\n  {b}\n' for k, (a, b) in changed.items()))
            print(len(changed), 'texts')
        else: tutorial(pak, previews)
        disk, n = pak.save(f'{out}/PAK/{name}.pak.xen')
        i = toc.find(struct.pack('>II', key(f'pak\\{name}.pak.xen'), len(pak.raw))); assert i > 0, name
        print(f'{name}: {n} of {len(pak.chunks)} chunks, on disk {struct.unpack_from(">I", toc, i + 8)[0]} -> {disk}, the file {pak.size} -> {os.path.getsize(f"{out}/PAK/{name}.pak.xen")}')
        struct.pack_into('>I', toc, i + 8, disk)
    open(out + '/compress.toc.xen', 'wb').write(toc)


main()
