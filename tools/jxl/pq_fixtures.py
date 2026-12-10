#!/usr/bin/env python3
"""Writes the PQ JPEG XL test files of tests/data/jxl/pq/ with libjxl.

Usage: python3 tools/jxl/pq_fixtures.py [OUTDIR]   (pip install imagecodecs numpy)

Lossy XYB images whose colour encoding has the PQ transfer function, with BT.2100, sRGB and
P3 primaries and intensity targets from 255 to 10000 nits, encoded by libjxl through its
public encoder API; the pictures reach near black and saturated colours. NAME.ref.jxl is
libjxl's decode of it (its floating-point samples) clamped to 0..1 and rounded half up to
8 bits, as RGBA stored losslessly. tests/cases/std_jxl_pq.ail requires every sample within
1 level with sRGB primaries; with wider primaries a channel near black beside a saturated one
can differ by more (libjxl's single precision on a small difference of large values), and
the test counts those samples. ADR 1546, ADR 1557.
"""
import ctypes as C, os, sys
import numpy as np
import imagecodecs as ic

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import libjxl_enc as enc  # noqa: E402
from float_fixtures import picture, rgba8  # noqa: E402

lib = enc.lib


def encode(a, target, primaries, tf=16, distance=1.0):
    """32-bit float RGB `a` with transfer `tf` (JxlTransferFunction), `primaries` and `target` nits."""
    h, w = a.shape[:2]
    e = lib.JxlEncoderCreate(None)
    bi = (C.c_uint8 * 512)()
    lib.JxlEncoderInitBasicInfo(bi)
    for off, v in ((4, w), (8, h), (12, 32), (16, 8), (36, 0), (52, 3)):
        C.c_uint32.from_buffer(bi, off).value = v
    C.c_float.from_buffer(bi, 20).value = target
    assert lib.JxlEncoderSetBasicInfo(e, bi) == 0
    ce = (C.c_uint8 * 256)()
    # colour space RGB, white point D65, primaries, transfer function, relative intent
    for off, v in ((0, 0), (4, 1), (24, primaries), (80, tf), (96, 1)):
        C.c_int.from_buffer(ce, off).value = v
    assert lib.JxlEncoderSetColorEncoding(e, ce) == 0
    fs = lib.JxlEncoderFrameSettingsCreate(e, None)
    assert lib.JxlEncoderSetFrameDistance(fs, distance) == 0
    pf = enc.Fmt(3, 0, 0, 0)
    buf = np.ascontiguousarray(a, np.float32).tobytes()
    assert lib.JxlEncoderAddImageFrame(fs, C.byref(pf), buf, len(buf)) == 0
    lib.JxlEncoderCloseInput(e)
    out = bytearray()
    while True:
        b = (C.c_uint8 * (1 << 20))()
        p = C.c_void_p(C.addressof(b))
        n = C.c_size_t(1 << 20)
        st = lib.JxlEncoderProcessOutput(e, C.byref(p), C.byref(n))
        out += bytes(b)[: (1 << 20) - n.value]
        if st != 2:
            break
    lib.JxlEncoderDestroy(e)
    assert st == 0, st
    return bytes(out)


def cases():
    p = np.clip(picture(48, 64, 81)[..., :3], 0, 1)
    dark = p ** 4  # mostly near black
    # name, picture, intensity target, primaries (9 BT.2100, 1 sRGB, 11 P3)
    return [
        ("pq10000_srgb", p, 10000.0, 1),
        ("pq1000", p, 1000.0, 9),
        ("pq255_srgb", p, 255.0, 1),
        ("pq4000_p3", p, 4000.0, 11),
        ("pq_dark", dark, 10000.0, 9),
    ]


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "tests/data/jxl/pq"
    os.makedirs(outdir, exist_ok=True)
    for name, a, target, prim in cases():
        data = encode(a, target, prim)
        ref = ic.jpegxl_encode(rgba8(ic.jpegxl_decode(data)), lossless=True, effort=9)
        for suffix, d in ((".jxl", data), (".ref.jxl", ref)):
            with open(os.path.join(outdir, name + suffix), "wb") as f:
                f.write(d)
        print(name, len(data), len(ref))


if __name__ == "__main__":
    main()
