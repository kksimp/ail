#!/usr/bin/env python3
"""Writes the spline and noise test files of tests/data/jxl/feat/, each beside NAME.ref.jxl,
libjxl's own decode of it stored losslessly, for tests/cases/std_jxl_features.ail.

Noise: libjxl's encoder with photon noise, on one and several groups, grey, lossy modular,
2x upsampling and an animation with a hidden frame (the noise seed counts shown and
hidden frames). Splines: libjxl's encoder never writes them, so `splice` takes a libjxl
file and writes seeded random splines into its LF global section (frame header flag,
table of contents and the spline stream, coded with simple prefix codes: each context
has four tokens, and the random values are drawn from what those tokens can code).
libjxl decodes the result; only its decode is the reference. ADR 1546, ADR 1557.

Usage: python3 tools/jxl/feature_fixtures.py [OUTDIR]   (pip install imagecodecs numpy)
"""
import ctypes as C, os, sys
import numpy as np
import imagecodecs as ic
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import libjxl_enc as E
from lossy_fixtures import rich

lib = E.lib
lib.JxlEncoderInitFrameHeader.argtypes = [C.c_void_p]
lib.JxlEncoderSetFrameHeader.argtypes = [C.c_void_p, C.c_void_p]


def anim(frames, durations, distance, iso):
    """An animation through libjxl's encoder API: one frame per array, its duration in ticks."""
    h, w = frames[0].shape[:2]
    enc = lib.JxlEncoderCreate(None)
    bi = (C.c_uint8 * 512)(); lib.JxlEncoderInitBasicInfo(bi)
    u32 = lambda off, v: C.c_uint32.from_buffer(bi, off).__setattr__('value', v)
    u32(4, w); u32(8, h); u32(12, 8); u32(52, 3); u32(44, 1)  # have_animation
    u32(80, 10); u32(84, 1)  # 10 ticks a second
    assert lib.JxlEncoderSetBasicInfo(enc, bi) == 0
    ce = (C.c_uint8 * 256)(); lib.JxlColorEncodingSetToSRGB(ce, 0)
    assert lib.JxlEncoderSetColorEncoding(enc, ce) == 0
    fs = lib.JxlEncoderFrameSettingsCreate(enc, None)
    assert lib.JxlEncoderFrameSettingsSetFloatOption(fs, E.PHOTON_NOISE, iso) == 0
    assert lib.JxlEncoderSetFrameDistance(fs, distance) == 0
    for a, d in zip(frames, durations):
        fh = (C.c_uint8 * 256)(); lib.JxlEncoderInitFrameHeader(fh)
        C.c_uint32.from_buffer(fh, 0).value = d
        assert lib.JxlEncoderSetFrameHeader(fs, fh) == 0
        buf = np.ascontiguousarray(a, np.uint8).tobytes()
        pf = E.Fmt(3, 2, 0, 0)
        assert lib.JxlEncoderAddImageFrame(fs, C.byref(pf), buf, len(buf)) == 0
    lib.JxlEncoderCloseInput(enc)
    out = bytearray(); chunk = 1 << 20
    while True:
        b = (C.c_uint8 * chunk)(); p = C.c_void_p(C.addressof(b)); n = C.c_size_t(chunk)
        st = lib.JxlEncoderProcessOutput(enc, C.byref(p), C.byref(n))
        out += bytes(b)[:chunk - n.value]
        if st != 2: break
    lib.JxlEncoderDestroy(enc)
    assert st == 0
    return bytes(out)


class Bits:
    """LSB-first bit reader and writer, as the codestream packs bits."""
    def __init__(self, data=b""):
        self.data, self.pos, self.out = data, 0, []

    def u(self, n):
        v = 0
        for i in range(n):
            v |= ((self.data[self.pos >> 3] >> (self.pos & 7)) & 1) << i
            self.pos += 1
        return v

    def u32(self, *d):
        s = self.u(2)
        return self.u(d[2 * s]) + d[2 * s + 1]

    def u64(self):
        s = self.u(2)
        if s == 0: return 0
        if s == 1: return 1 + self.u(4)
        if s == 2: return 17 + self.u(8)
        v, sh = self.u(12), 12
        while self.u(1):
            if sh >= 60: return v | (self.u(4) << sh)
            v |= self.u(8) << sh; sh += 8
        return v

    def w(self, v, n):
        for i in range(n):
            self.out.append((v >> i) & 1)

    def w_msb(self, v, n):  # a prefix code word, first bit the most significant
        for i in reversed(range(n)):
            self.out.append((v >> i) & 1)

    def w32(self, v, *d):
        for s in range(4):
            if d[2 * s + 1] <= v < d[2 * s + 1] + (1 << d[2 * s]):
                self.w(s, 2); self.w(v - d[2 * s + 1], d[2 * s]); return
        raise ValueError(v)

    def pad(self):
        while len(self.out) % 8: self.out.append(0)

    def bytes(self):
        self.pad()
        return bytes(sum(self.out[i + k] << k for k in range(8)) for i in range(0, len(self.out), 8))


TOC = (10, 0, 14, 1024, 22, 17408, 30, 4211712)
# Per spline context, the four tokens of its simple prefix code (split exponent 0: token
# t > 0 codes 2^(t-1) .. 2^t - 1 with t - 1 raw bits).
TOKENS = [[0, 1, 2, 3], [0, 5, 6, 7], [0, 1, 2, 3], [2, 3, 4, 5], [0, 2, 4, 5], [0, 1, 2, 5]]


def token(v):
    return 0 if v == 0 else v.bit_length()


def codable(ctx, v):
    return token(v) in TOKENS[ctx]


def pack(v):
    return 2 * v if v >= 0 else -2 * v - 1


def spline_bits(splines, qa):
    """The spline stream (K.4): an entropy code of 6 contexts, then the values."""
    b = Bits()
    b.w(0, 1)                      # no LZ77
    b.w(1, 1); b.w(3, 2)           # simple context map, 3 bits a context
    for c in range(6): b.w(c, 3)
    b.w(1, 1)                      # prefix codes
    for _ in range(6): b.w(0, 4)   # split exponent 0
    for _ in range(6): b.w(1, 1); b.w(4, 4); b.w(15, 4)  # alphabet 1 + 16 + 15 = 32
    for t in TOKENS:
        b.w(1, 2); b.w(3, 2)       # simple code, four symbols
        for s in t: b.w(s, 5)
        b.w(0, 1)                  # all of length 2
    def put(ctx, v):
        assert v >= 0 and codable(ctx, v), (ctx, v)
        t = token(v)
        b.w_msb(sorted(TOKENS[ctx]).index(t), 2)
        if t > 1: b.w(v - (1 << (t - 1)), t - 1)
    put(2, len(splines) - 1)
    prev = None
    for pts, _ in splines:
        if prev is None:
            put(1, pts[0][0]); put(1, pts[0][1])
        else:
            put(1, pack(pts[0][0] - prev[0])); put(1, pack(pts[0][1] - prev[1]))
        prev = pts[0]
    put(0, pack(qa))
    for pts, coef in splines:
        put(3, len(pts) - 1)
        dx = dy = 0
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
            put(4, pack(x1 - x0 - dx)); put(4, pack(y1 - y0 - dy))
            dx, dy = x1 - x0, y1 - y0
        for v in coef: put(5, pack(v))
    return b.out


def random_splines(rng, w, h, n):
    """Seeded splines whose every value the codes above can write."""
    out = []
    while len(out) < n:
        x, y = int(rng.integers(16, min(w, 128))), int(rng.integers(16, min(h, 128)))
        prev = out[-1][0][0] if out else None
        if prev is None:
            if not (codable(1, x) and codable(1, y)): continue
        elif not (codable(1, pack(x - prev[0])) and codable(1, pack(y - prev[1]))): continue
        pts, dx, dy = [(x, y)], 0, 0
        for _ in range(int(rng.integers(2, 7))):
            for _ in range(200):
                ddx, ddy = (int(v) for v in rng.integers(-16, 16, 2))
                nx, ny = pts[-1][0] + dx + ddx, pts[-1][1] + dy + ddy
                if (codable(4, pack(ddx)) and codable(4, pack(ddy)) and (dx + ddx, dy + ddy) != (0, 0)
                        and 0 <= nx < w and 0 <= ny < h):
                    break
            else:
                break
            dx, dy = dx + ddx, dy + ddy
            pts.append((nx, ny))
        if len(pts) < 2: continue
        coef = [0] * 128
        for c, k in ((0, 3), (1, 4), (2, 3), (3, 3)):
            for i in rng.choice(32, k, replace=False):
                coef[32 * c + i] = int(rng.choice([1, -1, -2, 8, 10, -12, 14, -9]))
        coef[32] = int(rng.choice([8, 10, 12, -10, -14]))   # Y: visible
        coef[96] = int(rng.choice([8, 10, 12]))                # sigma: a stroke width
        out.append((pts, coef))
    return out


def splice(data, splines, qa):
    """Writes splines (and the noise flag kept) into a bare libjxl codestream whose
    image header is all default (8-bit sRGB XYB) and whose one frame has no patches."""
    r = Bits(data)
    assert r.u(16) == 0x0AFF
    small = r.u(1)
    h = (r.u(5) + 1) * 8 if small else r.u32(9, 1, 13, 1, 18, 1, 30, 1)
    ratio = r.u(3)
    if ratio:
        w = [0, h, h * 12 // 10, h * 4 // 3, h * 3 // 2, h * 16 // 9, h * 5 // 4, h * 2][ratio]
    else:
        w = (r.u(5) + 1) * 8 if small else r.u32(9, 1, 13, 1, 18, 1, 30, 1)
    assert r.u(1) == 1, "image metadata not all default"
    r.pos = (r.pos + 7) // 8 * 8
    f0 = r.pos
    assert r.u(1) == 0, "frame header all default"
    kind, modular = r.u(2), r.u(1)
    assert kind == 0
    fpos = r.pos
    flags = r.u64()
    assert flags & ~1 == 0, flags
    fend = r.pos
    ups = r.u32(0, 1, 0, 2, 0, 4, 0, 8)
    gshift = r.u(2) if modular else 1
    if not modular: r.u(3); r.u(3)
    npasses = r.u32(0, 1, 0, 2, 0, 3, 3, 4)
    assert npasses == 1
    assert r.u(1) == 0  # no crop
    assert r.u32(0, 0, 0, 1, 0, 2, 2, 3) == 0  # blend replace
    assert r.u(1) == 1  # last
    n = r.u32(0, 0, 4, 0, 5, 16, 10, 48); r.pos += 8 * n
    if not r.u(1):
        if r.u(1):
            if r.u(1): r.pos += 16 * 6
        epf = r.u(2)
        if epf:
            if not modular and r.u(1): r.pos += 16 * 8
            if r.u(1): r.pos += 16 * 3 + 32
            if r.u(1): r.pos += (0 if modular else 16) + 16 * 3
            if modular: r.pos += 16
        assert r.u64() == 0
    assert r.u64() == 0
    hend = r.pos
    assert r.u(1) == 0  # no permutation
    r.pos = (r.pos + 7) // 8 * 8
    fw, fh = (w + ups - 1) // ups, (h + ups - 1) // ups
    gd = 128 << gshift
    ng = -(-fw // gd) * -(-fh // gd)
    nlg = -(-fw // (8 * gd)) * -(-fh // (8 * gd))
    ntoc = 1 if ng == 1 else 2 + nlg + ng
    sizes = [r.u32(*TOC) for _ in range(ntoc)]
    r.pos = (r.pos + 7) // 8 * 8
    s0 = r.pos // 8
    assert s0 + sum(sizes) == len(data), "one frame, nothing after it"
    bits = [(data[i >> 3] >> (i & 7)) & 1 for i in range(len(data) * 8)]
    o = Bits()
    o.out = bits[:fpos]
    nf = 16 | flags
    if nf <= 16: o.w(1, 2); o.w(nf - 1, 4)  # U64: 1 + u(4)
    else: o.w(2, 2); o.w(nf - 17, 8)  # 17 + u(8)
    o.out += bits[fend:hend]
    o.w(0, 1); o.pad()
    sec0 = spline_bits(splines, qa) + bits[s0 * 8:(s0 + sizes[0]) * 8]
    while len(sec0) % 8: sec0.append(0)
    rest = bits[(s0 + sizes[0]) * 8:]
    sizes[0] = len(sec0) // 8
    for v in sizes: o.w32(v, *TOC)
    o.pad()
    o.out += sec0 + rest
    return o.bytes(), (w, h)


def spline_case(img, seed, n, qa=0, distance=1.0, opts=(), fopts=()):
    rng = np.random.default_rng(seed)
    base = E.encode(img, distance, opts=[(E.GABORISH, 0), (E.PATCHES, 0)] + list(opts), fopts=fopts)
    h, w = img.shape[:2]
    return splice(base, random_splines(rng, w, h, n), qa)[0]


def cases():
    yield "spline", spline_case(rich(96, 128, 31), 31, 3)
    yield "spline_qa", spline_case(rich(64, 64, 32), 32, 2, qa=-3)
    yield "spline_qa2", spline_case(rich(64, 80, 33), 33, 4, qa=3)
    yield "spline_groups", spline_case(rich(200, 300, 34), 34, 6, distance=2.0)
    yield "spline_mod", spline_case(rich(64, 80, 35), 35, 3, opts=[(E.MODULAR, 1)])
    yield "spline_noise", spline_case(rich(80, 96, 36), 36, 3, fopts=[(E.PHOTON_NOISE, 3200.0)])

    yield "noise", E.encode(rich(80, 96, 21), 1.0, fopts=[(E.PHOTON_NOISE, 3200.0)])
    yield "noise_groups", E.encode(rich(150, 300, 22), 2.0, fopts=[(E.PHOTON_NOISE, 12800.0)])
    yield "noise_grey", E.encode(rich(64, 80, 23)[..., 1].copy(), 1.0, fopts=[(E.PHOTON_NOISE, 6400.0)])
    yield "noise_mod", E.encode(rich(64, 80, 24), 1.5, opts=[(E.MODULAR, 1)],
                                fopts=[(E.PHOTON_NOISE, 3200.0)])
    yield "noise_ups", E.encode(rich(80, 96, 25), 4.0, opts=[(E.RESAMPLING, 2)],
                                fopts=[(E.PHOTON_NOISE, 3200.0)])
    yield "noise_anim", anim([rich(48, 64, s) for s in (26, 27, 28)], [1, 0, 2], 1.0, 3200.0)


def decode_float(data):
    """libjxl's decode as floating-point samples (its 8-bit output is dithered)."""
    for n, t in (('JxlDecoderSubscribeEvents', [C.c_void_p, C.c_int]),
                 ('JxlDecoderSetInput', [C.c_void_p, C.c_void_p, C.c_size_t]),
                 ('JxlDecoderProcessInput', [C.c_void_p]), ('JxlDecoderDestroy', [C.c_void_p]),
                 ('JxlDecoderGetBasicInfo', [C.c_void_p, C.c_void_p]),
                 ('JxlDecoderSetImageOutBuffer', [C.c_void_p, C.c_void_p, C.c_void_p, C.c_size_t])):
        getattr(lib, n).argtypes = t
    lib.JxlDecoderCreate.restype = C.c_void_p
    d = lib.JxlDecoderCreate(None)
    lib.JxlDecoderSubscribeEvents(d, 0x40 | 0x1000)  # basic info, full image
    buf = C.create_string_buffer(data, len(data)); lib.JxlDecoderSetInput(d, buf, len(data))
    frames, w, h, nc = [], 0, 0, 3
    while True:
        st = lib.JxlDecoderProcessInput(d)
        if st == 0x40:
            bi = (C.c_uint8 * 512)(); lib.JxlDecoderGetBasicInfo(d, bi)
            w, h, nc = (C.c_uint32.from_buffer(bi, k).value for k in (4, 8, 52))
        elif st == 5:  # needs an output buffer
            out = np.zeros((h, w, nc), np.float32); pf = E.Fmt(nc, 0, 0, 0)
            lib.JxlDecoderSetImageOutBuffer(d, C.byref(pf), out.ctypes.data, out.nbytes)
            frames.append(out)
        elif st == 0:
            break
        elif st != 0x1000:
            raise SystemExit('libjxl decoder status %x' % st)
    lib.JxlDecoderDestroy(d)
    a = np.stack([np.floor(np.clip(f.astype(np.float64), 0, 1) * 255 + 0.5) for f in frames]).astype(np.uint8)
    a = a if len(frames) > 1 else a[0]
    return a[..., 0] if nc == 1 else a


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "tests/data/jxl/feat"
    os.makedirs(outdir, exist_ok=True)
    for name, data in cases():
        dec = decode_float(data)
        ref = ic.jpegxl_encode(dec, lossless=True, effort=9)
        for suffix, d in ((".jxl", data), (".ref.jxl", ref)):
            with open(os.path.join(outdir, name + suffix), "wb") as f:
                f.write(d)
        print(name, len(data), len(ref))


if __name__ == "__main__":
    main()
