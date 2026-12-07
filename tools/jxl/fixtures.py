#!/usr/bin/env python3
"""Writes the JPEG XL test files of tests/data/jxl/ with libjxl (through imagecodecs).

Usage: python3 tools/jxl/fixtures.py [OUTDIR]   (pip install imagecodecs numpy)

The pictures are deterministic arrays (gradients with a little seeded noise, a few
flat colours, a short animation); libjxl encodes them, so the files exercise the
encoder's real choices (MA trees, RCTs, palettes, squeeze, LZ77, groups) at
several efforts. ADR 1546.
"""
import os, sys
import numpy as np
import imagecodecs as ic

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lossy_fixtures import text  # noqa: E402


def picture(h, w, c, seed, dtype=np.uint8, noise=0.08):
    rng = np.random.default_rng(seed)
    y, x = np.mgrid[0:h, 0:w]
    top = 255 if dtype == np.uint8 else 65535
    planes = []
    for k in range(c):
        v = ((x * (k + 1) * 3 + y * (5 - k) * 2) % 256) / 255.0
        v = v * (1 - noise) + noise * rng.random((h, w))
        planes.append(v)
    a = (np.stack(planes, -1) * top).astype(dtype)
    return a[..., 0] if c == 1 else a


def cases():
    rng = np.random.default_rng(7)
    pal = rng.integers(0, 256, (6, 3), dtype=np.uint8)
    idx = rng.integers(0, 6, (60, 70))
    g = (np.arange(50 * 40).reshape(50, 40) % 256).astype(np.uint8)
    out = []
    for c, eff in [(1, 1), (1, 7), (3, 1), (3, 3), (3, 7), (3, 9), (4, 2), (4, 7)]:
        out.append((f"c{c}e{eff}", picture(37, 53, c, c * 10 + eff), dict(lossless=True, effort=eff)))
    out.append(("tiny", picture(8, 8, 3, 1), dict(lossless=True, effort=7)))
    out.append(("groups", picture(300, 270, 3, 2, noise=0.004), dict(lossless=True, effort=3)))
    out.append(("groups_e7", picture(260, 300, 4, 3, noise=0.004), dict(lossless=True, effort=7)))
    out.append(("deep16", picture(40, 33, 3, 4, np.uint16), dict(lossless=True, effort=7)))
    out.append(("grey_alpha", np.stack([g, 255 - g], -1), dict(lossless=True, effort=7)))
    out.append(("palette", pal[idx], dict(lossless=True, effort=7)))
    out.append(("palette_e9", pal[idx], dict(lossless=True, effort=9)))
    out.append(("container", picture(20, 20, 3, 5), dict(lossless=True, effort=7, usecontainer=True)))
    anim = np.stack([np.roll(pal[idx], k * 3, axis=1) for k in range(3)])
    out.append(("anim", anim, dict(lossless=True, effort=7)))
    # Text, for which libjxl writes patches (repeated glyphs from a reference frame).
    txt = text(96, 128, 74)
    out.append(("text_e7", txt, dict(lossless=True, effort=7)))
    out.append(("text_alpha", np.dstack([txt, g[:1].repeat(96, 0)[:, :40].repeat(4, 1)[:, :128]]),
                dict(lossless=True, effort=9)))
    out.append(("text_grey16", txt[..., 0].astype(np.uint16) * 257, dict(lossless=True, effort=7)))
    return out


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "tests/data/jxl"
    os.makedirs(outdir, exist_ok=True)
    for name, a, kw in cases():
        data = ic.jpegxl_encode(a, **kw)
        with open(os.path.join(outdir, name + ".jxl"), "wb") as f:
            f.write(data)
        print(name, len(data))


if __name__ == "__main__":
    main()
