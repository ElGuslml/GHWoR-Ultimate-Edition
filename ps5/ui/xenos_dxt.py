import struct,zlib
def up(a,b): return (a+b-1)//b*b
def tiled(x,y,pitch,l2):
    pitch=up(pitch,32)
    macro=((x>>5)+(y>>5)*(pitch>>5))<<(l2+7)
    micro=((x&7)+((y&0xE)<<2))<<l2
    off=macro+((micro&~15)<<1)+(micro&15)+((y&1)<<4)
    return ((off&~0x1FF)<<3)+((y&16)<<7)+((off&0x1C0)<<2)+(((((y&8)>>2)+(x>>3))&3)<<6)+(off&0x3F)
def swap16(b): 
    a=bytearray(b); a[0::2],a[1::2]=b[1::2],b[0::2]; return bytes(a)
def c565(c): r,g,b=c>>11,(c>>5)&63,c&31; return (r*255//31,g*255//63,b*255//31)
def dec5(b):
    a0,a1=b[0],b[1]; bits=int.from_bytes(b[2:8],'little')
    A=[a0,a1]+([((7-i)*a0+i*a1)//7 for i in range(1,7)] if a0>a1 else [((5-i)*a0+i*a1)//5 for i in range(1,5)]+[0,255])
    c0,c1,idx=struct.unpack('<HHI',b[8:16]); p,q=c565(c0),c565(c1)
    C=[p,q,tuple((2*x+y)//3 for x,y in zip(p,q)),tuple((x+2*y)//3 for x,y in zip(p,q))]
    return [C[(idx>>(2*i))&3]+(A[(bits>>(3*i))&7],) for i in range(16)]
def decode(data,w,h,pitch):
    im=[[(0,0,0,0)]*up(w,4) for _ in range(up(h,4))]
    for by in range(up(h,4)//4):
        for bx in range(up(w,4)//4):
            o=tiled(bx,by,pitch,4); px=dec5(swap16(data[o:o+16]))
            for i,c in enumerate(px): im[by*4+i//4][bx*4+i%4]=c
    return im
def png(path,im,bg=None,s=1):
    rows=b''
    for r in im:
        l=b''
        for c in r:
            if bg: a=c[3]/255; c=tuple(round(c[k]*a+bg[k]*(1-a)) for k in range(3))+(255,)
            l+=bytes(c)*s
        rows+=(b'\0'+l)*s
    ch=lambda t,d: struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
    open(path,'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',len(im[0])*s,len(im)*s,8,6,0,0,0))+ch(b'IDAT',zlib.compress(rows))+ch(b'IEND',b''))


def _565(c): return (round(c[0] * 31 / 255) << 11) | (round(c[1] * 63 / 255) << 5) | round(c[2] * 31 / 255)


def enc5(px):
    """A DXT5 block of 16 (r, g, b, a) texels."""
    al = [p[3] for p in px]; a0, a1 = max(al), min(al); bits = 0
    if a0 > a1:
        A = [a0, a1] + [((7 - i) * a0 + i * a1) // 7 for i in range(1, 7)]
        for i, a in enumerate(al): bits |= min(range(8), key=lambda k: abs(A[k] - a)) << (3 * i)
    vis = [p[:3] for p in px if p[3] > 8] or [(0, 0, 0)]
    best = None
    pairs = {(max(vis, key=k), min(vis, key=k)) for k in (lambda c: c[0] * 3 + c[1] * 6 + c[2], lambda c: c[0] - c[2], lambda c: c[1] - c[0], lambda c: c[2] - c[1])}
    for hi, lo in pairs:
        c0, c1 = _565(hi), _565(lo)
        if c0 < c1: c0, c1 = c1, c0
        p, q = c565(c0), c565(c1)
        C = [p, q, tuple((2 * x + y) // 3 for x, y in zip(p, q)), tuple((x + 2 * y) // 3 for x, y in zip(p, q))]
        idx = err = 0
        for i, t in enumerate(px):
            if t[3] <= 8: continue
            d = [sum((a - b) ** 2 for a, b in zip(c, t)) for c in C]; k = d.index(min(d)); idx |= k << (2 * i); err += d[k]
        if best is None or err < best[0]: best = (err, c0, c1, idx)
    return bytes((a0, a1)) + bits.to_bytes(6, 'little') + struct.pack('<HHI', *best[1:])


def put(data, at, im, pitch, x0, y0, x1, y1):
    """The blocks of `im` that touch [x0, x1) x [y0, y1), written into the tiled DXT5 picture at `at`."""
    for by in range(y0 // 4, up(y1, 4) // 4):
        for bx in range(x0 // 4, up(x1, 4) // 4):
            o = at + tiled(bx, by, pitch, 4)
            data[o:o + 16] = swap16(enc5([im[by * 4 + i // 4][bx * 4 + i % 4] for i in range(16)]))


def read_png(path):
    d = open(path, 'rb').read(); w, h, depth, kind = struct.unpack_from('>IIBB', d, 16); assert (depth, kind) == (8, 6), (depth, kind)
    i, z = 8, b''
    while i < len(d):
        n = struct.unpack_from('>I', d, i)[0]
        if d[i + 4:i + 8] == b'IDAT': z += d[i + 8:i + 8 + n]
        i += 12 + n
    r = zlib.decompress(z); s = w * 4; prev = bytearray(s); rows = []
    for y in range(h):
        f = r[y * (s + 1)]; l = bytearray(r[y * (s + 1) + 1:(y + 1) * (s + 1)])
        for x in range(s):
            a = l[x - 4] if x > 3 else 0; b = prev[x]; c = prev[x - 4] if x > 3 else 0
            if f == 1: l[x] = (l[x] + a) & 255
            elif f == 2: l[x] = (l[x] + b) & 255
            elif f == 3: l[x] = (l[x] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c; pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                l[x] = (l[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append(l); prev = l
    return w, h, rows


def shrink(path, k=4):
    """A PNG as rows of texels, k x k pixels averaged (weighted by alpha) into each."""
    w, h, rows = read_png(path); out = []
    for y in range(h // k):
        line = []
        for x in range(w // k):
            r = g = b = a = 0
            for j in range(k):
                row = rows[y * k + j]
                for i in range(k):
                    o = (x * k + i) * 4; t = row[o + 3]; r += row[o] * t; g += row[o + 1] * t; b += row[o + 2] * t; a += t
            line.append((r // a, g // a, b // a, a // (k * k)) if a else (0, 0, 0, 0))
        out.append(line)
    return out
