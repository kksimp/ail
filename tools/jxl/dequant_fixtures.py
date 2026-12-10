#!/usr/bin/env python3
"""Writes the dequant-matrix test files of tests/data/jxl/dequant/, each beside NAME.ref.jxl,
libjxl's own decode of it stored losslessly, for tests/cases/std_jxl_dequant.ail.

libjxl's encoder only writes the default tables, so `splice` takes a libjxl VarDCT file of
several groups and rewrites its HF global section: the "all default" bit becomes 0 and the
17 tables follow, each mode 0 (default) except the ones a case sets to a parameter mode
(1 Hornuss, 2 DCT2, 3 DCT4, 4 DCT4x8, 5 AFV; 18181-1 I.2.4). The pixels change, since the
coefficients were quantized with the default tables; libjxl decodes the result, and only
its decode is the reference. Each case is checked to differ from the unchanged file, so the
table it sets is used. ADR 1546, ADR 1557.

Usage: python3 tools/jxl/dequant_fixtures.py [OUTDIR]   (pip install imagecodecs numpy)
"""
import os, sys
import numpy as np
import imagecodecs as ic
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import libjxl_enc as E
from lossy_fixtures import rich
from feature_fixtures import Bits, TOC, decode_float


def f16(o, v):
    h = int(np.array([v], np.float16).view(np.uint16)[0])
    assert np.isfinite(np.float16(v)) and abs(float(np.float16(v)) - v) <= abs(v) * 1e-3, v
    o.w(h, 16)


def dct_params(o, ch):
    # Per channel the distance bands, the first one divided by 64 (I.2.4.3).
    n = len(ch[0])
    assert all(len(c) == n for c in ch)
    o.w(n - 1, 4)
    for c in ch:
        for i, v in enumerate(c):
            f16(o, v / 64 if i == 0 else v)


def table_bits(o, mode, p):
    o.w(mode, 3)
    if mode in (1, 2):
        for c in p:
            for v in c:
                f16(o, v / 64)
    elif mode in (3, 4):
        fixed, dct = p
        for c in fixed:
            for v in c:
                f16(o, v)
        dct_params(o, dct)
    elif mode == 5:
        fixed, d48, d44 = p
        for c in fixed:
            for i, v in enumerate(c):
                f16(o, v / 64 if i < 6 else v)
        dct_params(o, d48)
        dct_params(o, d44)
    else:
        assert mode == 0


def splice(data, tables):
    """`tables`: {index in bitstream order: (mode, params)}. The file must be a bare
    codestream, all-default image header, one VarDCT frame of one pass, several groups."""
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
    assert r.u(1) == 0, "frame header all default"
    kind, modular = r.u(2), r.u(1)
    assert kind == 0 and not modular
    flags = r.u64()
    assert flags & 2 == 0
    ups = r.u32(0, 1, 0, 2, 0, 4, 0, 8)
    r.u(3); r.u(3)
    assert r.u32(0, 1, 0, 2, 0, 3, 3, 4) == 1
    assert r.u(1) == 0  # no crop
    assert r.u32(0, 0, 0, 1, 0, 2, 2, 3) == 0
    assert r.u(1) == 1  # last
    n = r.u32(0, 0, 4, 0, 5, 16, 10, 48); r.pos += 8 * n
    if not r.u(1):
        if r.u(1):
            if r.u(1): r.pos += 16 * 6
        epf = r.u(2)
        if epf:
            if r.u(1): r.pos += 16 * 8
            if r.u(1): r.pos += 16 * 3 + 32
            if r.u(1): r.pos += 16 + 16 * 3
        assert r.u64() == 0
    assert r.u64() == 0
    tocpos = r.pos
    assert r.u(1) == 0  # no permutation
    r.pos = (r.pos + 7) // 8 * 8
    fw, fh = (w + ups - 1) // ups, (h + ups - 1) // ups
    ng = -(-fw // 256) * -(-fh // 256)
    nlg = -(-fw // 2048) * -(-fh // 2048)
    assert ng > 1
    sizes = [r.u32(*TOC) for _ in range(2 + nlg + ng)]
    r.pos = (r.pos + 7) // 8 * 8
    s0 = r.pos // 8
    assert s0 + sum(sizes) == len(data), "one frame, nothing after it"
    bits = [(data[i >> 3] >> (i & 7)) & 1 for i in range(len(data) * 8)]
    k = 1 + nlg
    at = s0 + sum(sizes[:k])
    sec = bits[at * 8:(at + sizes[k]) * 8]
    assert sec[0] == 1, "the file already has custom dequant tables"
    t = Bits()
    t.w(0, 1)
    for i in range(17):
        table_bits(t, *tables.get(i, (0, None)))
    sec = t.out + sec[1:]
    while len(sec) % 8: sec.append(0)
    old = sizes[k]
    sizes[k] = len(sec) // 8
    o = Bits()
    o.out = bits[:tocpos]
    o.w(0, 1); o.pad()
    for v in sizes: o.w32(v, *TOC)
    o.pad()
    o.out += bits[s0 * 8:at * 8] + sec + bits[(at + old) * 8:]
    return o.bytes()


HORNUSS = [[300.0, 3000.0, 2600.0], [70.0, 800.0, 900.0], [20.0, 220.0, 180.0]]
DCT2 = [[3000.0, 2400.0, 1400.0, 700.0, 500.0, 320.0], [900.0, 600.0, 300.0, 200.0, 150.0, 110.0],
        [600.0, 300.0, 140.0, 70.0, 40.0, 20.0]]
D44 = [[4000.0, -0.5, -0.5, -0.5], [900.0, -0.4, -0.4, -0.6], [250.0, -0.6, -0.6, -0.8]]
D48 = [[2300.0, -0.9, -0.7, -0.6], [780.0, -0.9, -0.9, -0.3], [540.0, -1.4, -1.4, -1.5]]
DCT4 = ([[2.0, 0.5], [1.5, 0.625], [2.5, 0.375]], D44)
DCT4X8 = ([[1.5], [0.75], [1.25]], D48)
AFV = ([[3328.0, 2816.0, 320.0, 224.0, 256.0, 416.0, 0.0, 0.0, 0.0],
        [1088.0, 960.0, 60.0, 44.0, 52.0, 60.0, 0.0, 0.0, 0.0],
        [400.0, 352.0, 14.0, 10.0, 12.0, 24.0, -0.25, -0.25, -0.25]], D48, D44)


def cases():
    # Bitstream order of the tables: 0 DCT8, 1 identity (Hornuss), 2 DCT2, 3 DCT4, 9 DCT4x8,
    # 10 AFV; modes 1-5 are allowed on these six only.
    def base(seed, d=1.5):
        return E.encode(rich(48, 272, seed), d, opts=[(E.EFFORT, 7), (E.PATCHES, 0)])
    yield "dq_hornuss", base(41), {1: (1, HORNUSS)}
    yield "dq_dct2", base(42), {2: (2, DCT2)}
    # libjxl's encoder picks no DCT4 blocks here, so mode 3 is tried on the DCT8 table.
    yield "dq_dct8_dct4", base(43), {0: (3, DCT4)}
    yield "dq_dct4x8", base(44), {9: (4, DCT4X8)}
    yield "dq_afv", base(45), {10: (5, AFV)}
    yield "dq_dct8_dct2", base(46, 1.0), {0: (2, DCT2)}
    yield "dq_dct8_dct4x8", base(47, 1.0), {0: (4, DCT4X8)}
    yield "dq_all", base(48, 2.5), {0: (3, DCT4), 1: (1, HORNUSS), 2: (2, DCT2), 3: (3, DCT4), 9: (4, DCT4X8), 10: (5, AFV)}


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "tests/data/jxl/dequant"
    os.makedirs(outdir, exist_ok=True)
    for name, b, tables in cases():
        data = splice(b, tables)
        dec = decode_float(data)
        moved = int(np.abs(dec.astype(int) - decode_float(b).astype(int)).max())
        assert moved > 2, f"{name}: the rewritten tables change nothing"
        ref = ic.jpegxl_encode(dec, lossless=True, effort=9)
        for suffix, d in ((".jxl", data), (".ref.jxl", ref)):
            with open(os.path.join(outdir, name + suffix), "wb") as f:
                f.write(d)
        print(name, len(data), len(ref), "changed by up to", moved)


if __name__ == "__main__":
    main()
