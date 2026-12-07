#!/usr/bin/env python3
"""Writes the upsampled JPEG XL test files of tests/data/jxl/ups/ with libjxl.

Usage: python3 tools/jxl/ups_fixtures.py [OUTDIR [NAME...]]   (pip install imagecodecs numpy)

Frames coded at 1/4 and 1/8 size with libjxl's resampling option (tools/jxl/libjxl_enc.py),
with the default 4x and 8x weights and with custom weights in the header (libjxl's
upsampling modes 0 and 1), a VarDCT frame with alpha at 2x and a lossless (modular) frame at 4x,
and alpha upsampled more than the colour (libjxl's extra-channel resampling): 4x alpha on a
full-size VarDCT frame, 8x alpha on a 2x frame, 2x alpha on a lossy modular frame; and frames
libjxl upsamples 2x by itself at a high distance with patches, with and without alpha.
NAME.ref.jxl is libjxl's decode, stored losslessly, which tests/cases/std_jxl_ups.ail
compares to within 1 level. ADR 1546.
"""
import os, sys
import numpy as np
import imagecodecs as ic

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import libjxl_enc as enc  # noqa: E402
from lossy_fixtures import rich  # noqa: E402


def rgba(h, w, seed):
    a = rich(h, w, seed)
    y, x = np.mgrid[0:h, 0:w]
    return np.dstack([a, ((x * 3 + y) % 256).astype(np.uint8)])


def blocks(h, w, seed, alpha):
    """Flat rectangles with a little noise, where libjxl finds patches."""
    r = np.random.default_rng(seed)
    a = np.zeros((h, w, 4))
    for _ in range(12):
        y0, x0 = r.integers(0, h), r.integers(0, w)
        a[y0:y0 + r.integers(1, h + 1), x0:x0 + r.integers(1, w + 1)] = r.integers(0, 256, 4)
    a = np.clip(a + r.normal(0, 3, a.shape), 0, 255).astype(np.uint8)
    return a if alpha else a[..., :3].copy()


def cases():
    R = enc.RESAMPLING
    return [
        ("ups4", rich(96, 128, 50), dict(opts=((R, 4),))),
        ("ups8", rich(96, 136, 51), dict(opts=((R, 8),))),
        ("custom4", rich(96, 128, 52), dict(opts=((R, 4),), ups_modes=((4, 1),))),
        ("custom8", rich(96, 128, 53), dict(opts=((R, 8),), ups_modes=((8, 0),))),
        ("alpha2", rgba(80, 96, 54), dict(opts=((R, 2), (enc.EC_RESAMPLING, 2)))),
        ("modular4", rich(24, 32, 55), dict(opts=((R, 4), (enc.ALREADY_DOWNSAMPLED, 1)), lossless=True, scale=4)),
        ("ec4", rgba(80, 100, 56), dict(opts=((enc.EC_RESAMPLING, 4),))),
        ("ec8_ups2", rgba(90, 120, 57), dict(opts=((R, 2), (enc.EC_RESAMPLING, 8)))),
        ("ec2_modular", rgba(72, 88, 58), dict(opts=((enc.MODULAR, 1), (enc.EC_RESAMPLING, 2)))),
        ("patches2", blocks(100, 140, 31, False), dict(opts=((enc.EFFORT, 9), (enc.DSPEED, 3), (enc.PATCHES, 1)), distance=19.0)),
        ("patches2_alpha", blocks(100, 140, 31, True), dict(opts=((enc.EFFORT, 9), (enc.DSPEED, 3), (enc.PATCHES, 1)), distance=19.0)),
    ]


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "tests/data/jxl/ups"
    os.makedirs(outdir, exist_ok=True)
    only = sys.argv[2:]
    for name, a, kw in cases():
        if only and name not in only:
            continue
        data = enc.encode(a, kw.pop("distance", 2.0), **kw)
        ref = ic.jpegxl_encode(ic.jpegxl_decode(data), lossless=True, effort=9)
        for suffix, d in ((".jxl", data), (".ref.jxl", ref)):
            with open(os.path.join(outdir, name + suffix), "wb") as f:
                f.write(d)
        print(name, len(data), len(ref))


if __name__ == "__main__":
    main()
