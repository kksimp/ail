#!/usr/bin/env python3
"""Writes the floating-point JPEG XL test files of tests/data/jxl/float/ with libjxl.

Usage: python3 tools/jxl/float_fixtures.py [OUTDIR]   (pip install imagecodecs numpy)

Images with 32-bit and 16-bit floating-point samples, as HDR and EXR pipelines write them,
lossless and lossy, grey, RGB and RGBA, with values below 0 and above 1, encoded by libjxl
(tools/jxl/libjxl_enc.py). NAME.ref.jxl is libjxl's decode of it (its floating-point samples)
clamped to 0..1 and rounded half up to 8 bits, the rule `jxl.decode` follows for samples
deeper than 8 bits, as RGBA stored losslessly. tests/cases/std_jxl_float.ail requires every
sample equal for the lossless files and within 1 level for the lossy ones. ADR 1546.
"""
import os, sys
import numpy as np
import imagecodecs as ic

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import libjxl_enc as enc  # noqa: E402


def picture(h, w, seed):
    """Smooth gradients with noise, running from about -0.1 to 1.2, and an alpha plane."""
    rng = np.random.default_rng(seed)
    y, x = np.mgrid[0:h, 0:w]
    rgb = np.dstack([np.sin(x / 9.0) * 0.5 + 0.5, y / h, (x + y) / (w + h)])
    rgb = rgb * 1.3 - 0.1 + rng.normal(0, 0.02, rgb.shape)
    alpha = np.clip((x + 2 * y) / (w + 2 * h), 0, 1)
    return np.dstack([rgb, alpha]).astype(np.float32)


def cases():
    p = picture(48, 64, 70)
    E = enc.EFFORT
    return [
        # libjxl refuses some lossless 32-bit colour images at low efforts; these work.
        ("f32_rgb", p[..., :3], dict(lossless=True, opts=((E, 9),))),
        ("f32_grey", p[..., 0].copy(), dict(lossless=True)),
        ("f32_rgba", p, dict(lossless=True, opts=((E, 8),))),
        ("f16_rgb", p[..., :3].astype(np.float16), dict(lossless=True)),
        ("f16_rgba", p.astype(np.float16), dict(lossless=True, opts=((E, 3),))),
        ("f32_lossy", p[..., :3], dict(distance=1.0)),
        ("f32_rgba_lossy", p, dict(distance=1.5)),
        ("f16_lossy", p[..., :3].astype(np.float16), dict(distance=1.0)),
    ]


def rgba8(a):
    """libjxl's floating-point samples as 8-bit RGBA: clamped, rounded half up."""
    a = np.floor(np.clip(a.astype(np.float64), 0, 1) * 255 + 0.5).astype(np.uint8)
    if a.ndim == 2:
        a = a[..., None]
    if a.shape[2] == 1:
        a = np.dstack([a, a, a])
    if a.shape[2] == 3:
        a = np.dstack([a, np.full(a.shape[:2], 255, np.uint8)])
    return a


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "tests/data/jxl/float"
    os.makedirs(outdir, exist_ok=True)
    for name, a, kw in cases():
        data = enc.encode(a, kw.pop("distance", 1.0), **kw)
        ref = ic.jpegxl_encode(rgba8(ic.jpegxl_decode(data)), lossless=True, effort=9)
        for suffix, d in ((".jxl", data), (".ref.jxl", ref)):
            with open(os.path.join(outdir, name + suffix), "wb") as f:
                f.write(d)
        print(name, len(data), len(ref))


if __name__ == "__main__":
    main()
