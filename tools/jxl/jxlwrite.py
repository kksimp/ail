"""A small JPEG XL codestream writer for test files libjxl's encoder never makes.

It writes modular frames with chosen header fields (patch blend modes, extra channels with
their own shifts and upsampling, restoration filters on non-XYB frames, palettes with delta
entries, custom opsin matrices, ...). Samples are coded raw: one MA-tree leaf with the zero
predictor, one prefix code of 64 six-bit symbols. The syntax follows the public format
description as std.image.jxl reads it; libjxl is the oracle that decodes what this writes
(ADR 1546). Used by tools/jxl/blackbox_fixtures.py.
"""
import struct

import numpy as np


class Bits:
    def __init__(self):
        self.out = bytearray()
        self.acc = 0
        self.n = 0

    def u(self, n, v):
        assert 0 <= v < (1 << n) or n == 0 and v == 0, (n, v)
        self.acc |= v << self.n
        self.n += n
        while self.n >= 8:
            self.out.append(self.acc & 255)
            self.acc >>= 8
            self.n -= 8

    def flag(self, b):
        self.u(1, int(bool(b)))

    def pad(self):
        if self.n:
            self.u(8 - self.n, 0)

    def bytes(self):
        self.pad()
        return bytes(self.out)

    def u32(self, dists, v):
        """dists: four (bits, offset) pairs; picks the first that holds v."""
        for sel, (nb, off) in enumerate(dists):
            if off <= v < off + (1 << nb):
                self.u(2, sel)
                self.u(nb, v - off)
                return
        raise ValueError((dists, v))

    def u64(self, v):
        if v == 0:
            self.u(2, 0)
        elif v <= 16:
            self.u(2, 1); self.u(4, v - 1)
        elif v <= 272:
            self.u(2, 2); self.u(8, v - 17)
        else:
            self.u(2, 3); self.u(12, v & 4095); v >>= 12; sh = 12
            while v:
                self.u(1, 1)
                if sh >= 60:
                    self.u(4, v); v = 0
                    break
                self.u(8, v & 255); v >>= 8; sh += 8
            self.u(1, 0)

    def enm(self, v):
        self.u32(((0, 0), (0, 1), (4, 2), (6, 18)), v)

    def f16(self, x):
        self.u(16, struct.unpack('<H', struct.pack('<e', x))[0])


SIZE = ((9, 1), (13, 1), (18, 1), (30, 1))
CROP = ((8, 0), (11, 256), (14, 2304), (30, 18688))
UPS = ((0, 1), (0, 2), (0, 4), (0, 8))


def pack(v):
    return 2 * v if v >= 0 else -2 * v - 1


class Prefix:
    """An entropy code of `nctx` contexts, all in one cluster: 64 symbols of 6 bits, hybrid
    integers with split 16 and no token bits (a value of 16 or more is 16 + its log2 - 4,
    then its low bits)."""

    def __init__(self, nctx):
        self.nctx = nctx

    def header(self, w):
        w.flag(0)  # no LZ77
        if self.nctx > 1:
            w.flag(1); w.u(2, 0)  # simple context map, every context in cluster 0
        w.flag(1)  # prefix codes
        w.u(4, 4); w.u(3, 0); w.u(3, 0)  # split 4, msb 0, lsb 0
        w.u(1, 1); w.u(4, 5); w.u(5, 31)  # alphabet 64
        w.u(2, 0)  # no skipped code-length codes
        order = [1, 2, 3, 4, 0, 5, 17, 6, 16, 7, 8, 9, 10, 11, 12, 13, 14, 15]
        for s in order:
            if s == 6:
                w.u(4, 7)  # code-length symbol 6 has length 1 (the only one)
            else:
                w.u(2, 0)

    @staticmethod
    def put(w, v):
        assert 0 <= v < (1 << 32), v
        if v < 16:
            tok, n, extra = v, 0, 0
        else:
            n = v.bit_length() - 1
            tok, extra = 16 + n - 4, v - (1 << n)
        for k in range(5, -1, -1):
            w.u(1, (tok >> k) & 1)
        if n:
            w.u(n, extra)


def leaf_tree(w, pred=0):
    """An MA tree of one leaf with predictor `pred`, offset 0 and multiplier 1, then the
    code for the samples (one context)."""
    c = Prefix(6)
    c.header(w)
    for v in (0, pred, 0, 0, 0):  # property -1 (leaf), predictor, offset, mul log, mul bits
        Prefix.put(w, v)
    Prefix(1).header(w)


def modular(w, chans, transforms=(), pred=0):
    """A modular stream (H.2) of its own tree: `chans` are the channels as coded (after the
    transforms, meta channels first), each a 2-D int array, raw residuals of `pred`
    (0 or 4 predictors only, the encoder computes them)."""
    w.flag(0)  # own tree
    w.flag(1)  # default self-correcting predictor parameters
    w.u32(((0, 0), (0, 1), (4, 2), (8, 18)), len(transforms))
    for t in transforms:
        t(w)
    if not any(c.size for c in chans):
        return
    leaf_tree(w, pred)
    for c in chans:
        c = np.asarray(c, np.int64)
        h, wd = c.shape
        for y in range(h):
            for x in range(wd):
                p = 0
                if pred == 4:  # N, then W on the first row
                    p = c[y - 1, x] if y else (c[y, x - 1] if x else 0)
                Prefix.put(w, pack(int(c[y, x]) - int(p)))


def palette_tr(begin, num, ncol, ndelta, dpred):
    def f(w):
        w.u32(((0, 0), (0, 1), (0, 2), (0, 3)), 1)
        w.u32(((3, 0), (6, 8), (10, 72), (13, 1096)), begin)
        w.u32(((0, 1), (0, 3), (0, 4), (13, 1)), num)
        w.u32(((8, 0), (10, 256), (12, 1280), (16, 5376)), ncol)
        w.u32(((0, 0), (8, 1), (10, 257), (16, 1281)), ndelta)
        w.u(4, dpred)
    return f


def rct_tr(begin, rct):
    def f(w):
        w.u32(((0, 0), (0, 1), (0, 2), (0, 3)), 0)
        w.u32(((3, 0), (6, 8), (10, 72), (13, 1096)), begin)
        w.u32(((0, 6), (2, 0), (4, 2), (6, 10)), rct)
    return f


class Extra:
    def __init__(self, kind=0, bits=8, shift=0, assoc=False, fexp=None):
        self.kind, self.bits, self.shift, self.assoc = kind, bits, shift, assoc
        self.fexp = fexp


def depth(w, bits, fexp):
    """A bit depth: integers, or floating point with `fexp` exponent bits."""
    if fexp is None:
        w.flag(0); w.u32(((0, 8), (0, 10), (0, 12), (6, 1)), bits)
    else:
        w.flag(1); w.u32(((0, 32), (0, 16), (0, 24), (6, 1)), bits); w.u(4, fexp - 1)


def header(w, width, height, bits=8, extras=(), xyb=False, grey=False, anim=False,
           opsin=None, ups_weights=None, fexp=None):
    """Signature, size header and image metadata. `opsin`: 16 floats (inverse matrix,
    opsin biases, quant biases, quant bias numerator) or None for the defaults. `fexp`:
    floating-point samples of `bits` bits with that many exponent bits."""
    w.u(8, 0xFF); w.u(8, 0x0A)
    w.flag(0)
    w.u32(SIZE, height); w.u(3, 0); w.u32(SIZE, width)
    w.flag(0)  # metadata not all default
    w.flag(anim)  # extra fields
    if anim:
        w.u(3, 0); w.flag(0); w.flag(0)  # orientation, no intrinsic size, no preview
        w.flag(1)
        w.u32(((0, 100), (0, 1000), (10, 1), (30, 1)), 100)
        w.u32(((0, 1), (0, 1001), (8, 1), (10, 1)), 1)
        w.u32(((0, 0), (3, 0), (16, 0), (32, 0)), 0)
        w.flag(0)
    depth(w, bits, fexp)
    w.flag(fexp is None)  # modular 16-bit buffers (not for float bits)
    w.u32(((0, 0), (0, 1), (4, 2), (12, 1)), len(extras))
    for e in extras:
        w.flag(0)
        w.enm(e.kind)
        depth(w, e.bits, e.fexp)
        w.u32(((0, 0), (0, 3), (0, 4), (3, 1)), e.shift)
        w.u32(((0, 0), (4, 0), (5, 16), (10, 48)), 0)  # no name
        if e.kind == 0:
            w.flag(e.assoc)
    w.flag(xyb)
    if grey:
        w.flag(0); w.flag(0); w.enm(1)  # not all default, no ICC, grey
        w.enm(1)  # D65
        w.flag(0); w.enm(13); w.enm(1)  # sRGB transfer, relative intent
    else:
        w.flag(1)  # sRGB
    if anim:
        w.flag(1)  # default tone mapping
    w.u64(0)
    if opsin is None and ups_weights is None:
        w.flag(1)
        return
    w.flag(0)
    if xyb:
        w.flag(opsin is None)
        if opsin is not None:
            for v in opsin:
                w.f16(v)
    w.u(3, 0)


def frame(w, extras_n, xyb=False, kind=0, flags=0, ups=1, ecups=(), crop=None, blend=None,
          ec_blend=None, last=True, save_as=0, duration=None, filters=None, anim=False,
          image_size=None, save_before_ct=0, ycc=False):
    """A frame header (F.2) for a modular frame. blend: (mode, alpha, clamp, source).
    filters: None (gab off, epf 0), 'default' (all default) or (gab, epf, sigma).
    ycc: the samples are YCbCr (Y, Cb, Cr as in JPEG, in channel order Cb, Y, Cr)."""
    w.pad()
    w.flag(0)
    w.u(2, kind)
    w.u(1, 1)  # modular
    w.u64(flags)
    if not xyb:
        w.flag(ycc)
        if ycc and not flags & 32:
            w.u(2, 0); w.u(2, 0); w.u(2, 0)  # no chroma subsampling
    if not flags & 32:
        w.u32(UPS, ups)
        for k in range(extras_n):
            w.u32(UPS, ecups[k] if ecups else 1)
    w.u(2, 1)  # group shift: 256
    if kind != 2:
        w.u32(((0, 1), (0, 2), (0, 3), (3, 4)), 1)
    full = True
    if kind == 1:
        raise ValueError('LF frames are not written')
    w.flag(crop is not None)
    if crop is not None:
        x0, y0, cw, ch = crop
        if kind != 2:
            w.u32(CROP, pack(x0)); w.u32(CROP, pack(y0))
        w.u32(CROP, cw); w.u32(CROP, ch)
        W, H = image_size
        full = x0 <= 0 and y0 <= 0 and x0 + cw >= W and y0 + ch >= H
    bmode = 0
    if kind in (0, 3):
        for k in range(1 + extras_n):
            b = (blend if k == 0 else (ec_blend[k - 1] if ec_blend else blend)) or (0, 0, 0, 0)
            mode, alpha, clamp, src = b
            if k == 0:
                bmode = mode
            w.u32(((0, 0), (0, 1), (0, 2), (2, 3)), mode)
            if extras_n > 0 and mode in (2, 3):
                w.u32(((0, 0), (0, 1), (0, 2), (3, 3)), alpha)
            if extras_n > 0 and mode in (2, 3, 4):
                w.u(1, clamp)
            if mode != 0 or not full:
                w.u(2, src)
        if anim:
            w.u32(((0, 0), (0, 1), (8, 0), (32, 0)), duration or 0)
        w.flag(last)
    else:
        last = False
    if kind != 1 and not last:
        w.u(2, save_as)
    resets = kind in (0, 3) and bmode == 0 and full
    if kind == 2 or (resets and not last and ((duration or 0) == 0 or save_as != 0)):
        w.u(1, save_before_ct)
    w.u32(((0, 0), (4, 0), (5, 16), (10, 48)), 0)  # no name
    if filters == 'default':
        w.flag(1)
    else:
        gab, epf, sigma = filters or (False, 0, 1.0)
        w.flag(0)
        w.flag(gab)
        if gab:
            w.flag(0)
        w.u(2, epf)
        if epf:
            w.flag(0)  # default weights
            w.flag(0)  # default sigma parameters
            w.f16(sigma)
        w.u64(0)
    w.u64(0)


def section(w, sections):
    """The table of contents for already written sections (bytes), then the sections."""
    w.flag(0)
    w.pad()
    for s in sections:
        w.u32(((10, 0), (14, 1024), (22, 17408), (30, 4211712)), len(s))
    w.pad()
    for s in sections:
        for b in s:
            w.u(8, b)


def lf_global(chans, transforms=(), patches=None, pred=0):
    """The one section of a small modular frame: patches, the LF dequant default, no global
    tree, then the global modular stream."""
    s = Bits()
    if patches is not None:
        patches(s)
    s.flag(1)  # LF dequant all default
    s.flag(0)  # no global tree
    modular(s, chans, transforms, pred)
    return s.bytes()


def patch_dict(entries, n_extras):
    """Patches (K.3): entries are (ref, x0, y0, w, h, [(x, y, [(mode, alpha, clamp)...])...]),
    one blend triple for the colour then one per extra channel."""
    def f(w):
        c = Prefix(10)
        c.header(w)
        Prefix.put(w, len(entries))
        for ref, x0, y0, pw, ph, uses in entries:
            for ctx_v in (ref, x0, y0, pw - 1, ph - 1, len(uses) - 1):
                Prefix.put(w, ctx_v)
            px, py = 0, 0
            for j, (x, y, modes) in enumerate(uses):
                if j == 0:
                    Prefix.put(w, x); Prefix.put(w, y)
                else:
                    Prefix.put(w, pack(x - px)); Prefix.put(w, pack(y - py))
                px, py = x, y
                assert len(modes) == 1 + n_extras
                for mode, alpha, clamp in modes:
                    Prefix.put(w, mode)
                    if mode >= 4 and n_extras > 1:
                        Prefix.put(w, alpha)
                    if mode >= 3:
                        Prefix.put(w, clamp)
    return f


class Reader:
    def __init__(self, data, pos=0):
        self.d, self.pos = data, pos

    def u(self, n):
        v = 0
        for i in range(n):
            v |= ((self.d[(self.pos + i) >> 3] >> ((self.pos + i) & 7)) & 1) << i
        self.pos += n
        return v

    def u32(self, dists):
        nb, off = dists[self.u(2)]
        return self.u(nb) + off

    def u64(self):
        s = self.u(2)
        if s == 0:
            return 0
        if s == 1:
            return 1 + self.u(4)
        if s == 2:
            return 17 + self.u(8)
        v, sh = self.u(12), 12
        while self.u(1):
            if sh >= 60:
                v |= self.u(4) << sh
                break
            v |= self.u(8) << sh
            sh += 8
        return v

    def enm(self):
        return self.u32(((0, 0), (0, 1), (4, 2), (6, 18)))


def transform_data_pos(cs):
    """For a bare codestream: the bit position of the transform data's all_default flag
    at the end of the image metadata, and whether the image is XYB (as read_meta reads)."""
    r = Reader(cs, 16)
    small = r.u(1)
    if small:
        r.u(5)
    else:
        r.u32(SIZE)
    if r.u(3) == 0:
        if small:
            r.u(5)
        else:
            r.u32(SIZE)
    if r.u(1):
        return r.pos, True
    extra = r.u(1)
    if extra:
        r.u(3)
        if r.u(1):
            raise ValueError('intrinsic size')
        if r.u(1):
            raise ValueError('preview')
        if r.u(1):
            r.u32(((0, 100), (0, 1000), (10, 1), (30, 1))); r.u32(((0, 1), (0, 1001), (8, 1), (10, 1)))
            r.u32(((0, 0), (3, 0), (16, 0), (32, 0))); r.u(1)
    if r.u(1):
        r.u32(((0, 32), (0, 16), (0, 24), (6, 1))); r.u(4)
    else:
        r.u32(((0, 8), (0, 10), (0, 12), (6, 1)))
    r.u(1)
    n = r.u32(((0, 0), (0, 1), (4, 2), (12, 1)))
    for _ in range(n):
        if r.u(1):
            continue
        kind = r.enm()
        if r.u(1):
            r.u32(((0, 32), (0, 16), (0, 24), (6, 1))); r.u(4)
        else:
            r.u32(((0, 8), (0, 10), (0, 12), (6, 1)))
        r.u32(((0, 0), (0, 3), (0, 4), (3, 1)))
        r.pos += 8 * r.u32(((0, 0), (4, 0), (5, 16), (10, 48)))
        if kind == 0:
            r.u(1)
        elif kind == 2:
            r.pos += 64
        elif kind == 5:
            r.u32(((0, 1), (2, 0), (4, 3), (8, 19)))
    xyb = bool(r.u(1))
    if not r.u(1):
        icc = r.u(1)
        space = r.enm()
        if not icc:
            if space != 2:
                wp = r.enm()
                if wp == 2:
                    r.pos += 0; [r.u32(((19, 0), (19, 524288), (20, 1048576), (21, 2097152))) for _ in range(2)]
                if space != 1:
                    pr = r.enm()
                    if pr == 2:
                        [r.u32(((19, 0), (19, 524288), (20, 1048576), (21, 2097152))) for _ in range(6)]
            if r.u(1):
                r.u(24)
            else:
                r.enm()
            r.enm()
    if extra:
        if not r.u(1):
            r.pos += 16 * 3 + 16 + 1
    ext = r.u64()
    assert ext == 0, 'metadata extensions'
    return r.pos, xyb


def with_opsin(cs, opsin):
    """A copy of a bare XYB codestream whose metadata has the custom opsin values `opsin`
    (16 floats): only the transform data changes, the frames start at the next byte as
    before (the image must have no ICC profile and default transform data)."""
    pos, xyb = transform_data_pos(cs)
    assert xyb
    r = Reader(cs, pos)
    assert r.u(1) == 1, 'transform data not default'
    w = Bits()
    for i in range(pos):
        w.u(1, (cs[i >> 3] >> (i & 7)) & 1)
    w.flag(0); w.flag(0)
    for v in opsin:
        w.f16(v)
    w.u(3, 0)
    w.pad()
    start = (pos + 1 + 7) // 8
    return w.bytes() + bytes(cs[start:])
