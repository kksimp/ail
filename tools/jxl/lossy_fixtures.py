#!/usr/bin/env python3
"""Writes the lossy (VarDCT) JPEG XL test files of tests/data/jxl/lossy/ with libjxl.

Usage: python3 tools/jxl/lossy_fixtures.py [OUTDIR]   (pip install imagecodecs numpy)

Each case NAME.jxl is a lossy file libjxl encodes; NAME.ref.jxl is libjxl's own decode
of it, stored losslessly, so tests/cases/std_jxl_lossy.ail compares std.image.jxl with
libjxl's samples (to 1 level of 255, for float rounding). The pictures are seeded
arrays chosen so the encoder uses its lossy tools: varied transforms (AFV, DCT2X2,
identity, the rectangular and large DCTs), the restoration filters at 1, 2 and 3
passes, alpha, grey, 16-bit linear samples, 2x upsampling, patches, animation, and the
Display P3 and Rec.2020 primaries with the sRGB, BT.709 and linear transfers.
ADR 1546.
"""
import os, sys
import numpy as np
import imagecodecs as ic


def rich(h, w, seed):
    r = np.random.default_rng(seed)
    y, x = np.mgrid[0:h, 0:w]
    img = np.zeros((h, w, 3))
    img[...] = 0.5 + 0.25 * np.sin(x / 9.0)[..., None] * np.array([1, 0.5, -0.3])
    for _ in range(max(4, h * w // 1800)):
        x0, y0 = r.integers(0, w), r.integers(0, h)
        img[y0:y0 + r.integers(3, 30), x0:x0 + r.integers(3, 30)] = r.random(3)
    img[(x // 2 + y // 3) % 7 == 0] *= 0.3
    band = min(20, h // 3)
    img[h // 2:h // 2 + band, :] += 0.3 * r.standard_normal((band, w, 3))
    img[::17, :] = [1, 1, 1]
    return (np.clip(img, 0, 1) * 255).astype(np.uint8)


def text(h, w, seed):
    r = np.random.default_rng(seed)
    glyphs = [r.integers(0, 2, (9, 6)).astype(bool) for _ in range(8)]
    img = np.full((h, w, 3), 250, np.uint8)
    img[..., 2] = 240
    for row in range(6, h - 12, 14):
        x = 6
        while x < w - 10:
            g = glyphs[r.integers(0, 8)]
            for k in range(3):
                img[row:row + 9, x:x + 6, k][g] = 30
            x += 8 if r.random() > 0.2 else 16
    return img


def cases():
    base = rich(80, 96, 1)
    yy, xx = np.mgrid[0:80, 0:96]
    alpha = ((np.sin(xx / 7.0) * np.cos(yy / 5.0) * 0.5 + 0.5) * 255).astype(np.uint8)
    smooth = (np.stack([np.sin((xx + 3 * yy) / 40.0), np.cos(xx / 30.0), np.sin(yy / 25.0)], -1)
              * 100 + 128).astype(np.uint8)
    return [
        ("d1_e7", base, dict(distance=1.0, effort=7)),
        ("d3_e3", rich(80, 96, 2), dict(distance=3.0, effort=3)),
        ("d6_e7", rich(80, 96, 3), dict(distance=6.0, effort=7)),
        ("d1_e9", rich(80, 96, 4), dict(distance=1.0, effort=9)),
        ("smooth", np.tile(smooth, (2, 2, 1)), dict(distance=2.0, effort=7)),
        ("alpha", np.dstack([base, alpha]), dict(distance=1.0, effort=7)),
        ("grey", base[..., 1].copy(), dict(distance=1.5, effort=7)),
        ("deep16", base.astype(np.uint16) * 257, dict(distance=1.0, effort=7)),
        ("ups2", rich(80, 96, 5), dict(distance=15.0, effort=7)),
        ("groups", rich(40, 300, 6), dict(distance=2.0, effort=5)),
        ("patches", text(100, 120, 7), dict(distance=1.0, effort=7)),
        ("patches_alpha", np.dstack([text(100, 120, 7), ((np.mgrid[0:100, 0:120].sum(0) * 2) % 256).astype(np.uint8)]),
         dict(distance=1.0, effort=7)),
        ("anim", np.stack([rich(48, 64, s) for s in (8, 9)]), dict(distance=1.0, effort=7)),
        ("p3", rich(64, 80, 10), dict(distance=1.0, effort=7, primaries="P3")),
        ("rec2020", rich(64, 80, 11), dict(distance=1.0, effort=7, primaries="BT2100")),
        ("bt709", rich(64, 80, 12), dict(distance=1.0, effort=7, transfer="BT709")),
        ("p3lin16", rich(64, 80, 13).astype(np.uint16) * 257,
         dict(distance=1.0, effort=7, primaries="P3", transfer="LINEAR")),
    ]


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "tests/data/jxl/lossy"
    os.makedirs(outdir, exist_ok=True)
    for name, a, kw in cases():
        data = ic.jpegxl_encode(a, **kw)
        ref = ic.jpegxl_encode(ic.jpegxl_decode(data), lossless=True, effort=9)
        for suffix, d in ((".jxl", data), (".ref.jxl", ref)):
            with open(os.path.join(outdir, name + suffix), "wb") as f:
                f.write(d)
        print(name, len(data), len(ref))


if __name__ == "__main__":
    main()
