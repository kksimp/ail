#!/usr/bin/env python3
"""Writes the recompressed-JPEG JPEG XL test files of tests/data/jxl/jpeg/ with libjxl.

Usage: python3 tools/jxl/jpeg_fixtures.py [OUTDIR]   (pip install imagecodecs numpy)

Each case NAME.jxl is a JPEG (libjpeg-turbo through imagecodecs) that libjxl transcodes
losslessly, as cjxl does by default for JPEG input: a YCbCr VarDCT frame with the
JPEG's own quantization tables and chroma subsampling. NAME.ref.jxl is libjxl's decode
of it to pixels, stored losslessly, so tests/cases/std_jxl_jpeg.ail compares
std.image.jxl with libjxl's samples (to 1 level of 255). ADR 1546.
"""
import os, sys
import numpy as np
import imagecodecs as ic


def picture(h, w, seed):
    r = np.random.default_rng(seed)
    y, x = np.mgrid[0:h, 0:w]
    a = np.stack([x * 255 // max(w - 1, 1), y * 255 // max(h - 1, 1), (x * y // 7) % 256], -1)
    a = a + r.normal(0, 16, a.shape)
    a[h // 4:h // 2, w // 3:w // 2] = [20, 240, 60]
    return np.clip(a, 0, 255).astype(np.uint8)


def cases():
    return [
        ("j444", picture(48, 56, 1), dict(level=90, subsampling="444")),
        ("j422", picture(40, 64, 2), dict(level=80, subsampling="422")),
        ("j420", picture(17, 33, 3), dict(level=75, subsampling="420")),
        ("j440", picture(40, 48, 4), dict(level=85, subsampling="440")),
        ("q100", picture(24, 24, 5), dict(level=100, subsampling="444")),
        ("grey", np.ascontiguousarray(picture(30, 50, 6)[..., 0]), dict(level=90)),
        ("groups", picture(40, 300, 7), dict(level=60, subsampling="420")),
    ]


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "tests/data/jxl/jpeg"
    os.makedirs(outdir, exist_ok=True)
    for name, a, kw in cases():
        data = ic.jpegxl_encode_jpeg(ic.jpeg8_encode(a, **kw))
        ref = ic.jpegxl_encode(ic.jpegxl_decode(data), lossless=True, effort=9)
        for suffix, d in ((".jxl", data), (".ref.jxl", ref)):
            with open(os.path.join(outdir, name + suffix), "wb") as f:
                f.write(d)
        print(name, len(data), len(ref))


if __name__ == "__main__":
    main()
