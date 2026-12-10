#!/usr/bin/env python3
"""Writes the JPEG XL test files of tests/data/jxl/blackbox/, each checked against libjxl.

Usage: python3 tools/jxl/blackbox_fixtures.py [OUTDIR [NAME...]]   (pip install imagecodecs numpy)

Codestreams libjxl's encoder does not write, made with tools/jxl/jxlwrite.py (or by rewriting a
libjxl codestream): blended frames whose lossy samples leave 0..1 (the float canvas), a custom
opsin matrix with custom biases, patch blend modes 1-7 on integer and XYB frames, extra channels
with a dimension shift and upsampled apart from the colour (also in a reference frame and under
patches), restoration filters on integer modular frames, and delta palettes with implicit
(negative) indices and the self-correcting predictor. NAME.K.ref.jxl is libjxl's float decode of frame K
(tools/jxl/libjxl_dec.py) rounded to 8 bits and stored losslessly, which
tests/cases/std_jxl_blackbox.ail compares to within 1 level. ADR 1546.
"""
import os, sys
import numpy as np
import imagecodecs as ic

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import jxlwrite as jw  # noqa: E402
import blend_fixtures as bf  # noqa: E402
from lossy_fixtures import rich  # noqa: E402
from libjxl_dec import decode_float, to8  # noqa: E402

# The default opsin inverse matrix, opsin biases, quant biases and quant bias numerator.
OPSIN = [11.031566901960783, -9.866943921568629, -0.16462299647058826, -3.254147380392157,
         4.418770392156863, -0.16462299647058826, -3.6588512862745097, 2.7129230470588235,
         1.9459282392156863, -0.0037930732552754493, -0.0037930732552754493,
         -0.0037930732552754493, 1 - 0.05465007330715401, 1 - 0.07005449891748593,
         1 - 0.049935103337343655, 0.145]


def alpha_like(r, a):
    """Mostly 0 or 255, some partial."""
    return np.where(r.random(a.shape) < 0.3, 0, np.where(r.random(a.shape) < 0.5, 255, a))


def blend_float(seed):
    """Lossy frames with hard saturated edges, blended (modes 0-4): samples beyond 0..1."""
    r = np.random.default_rng(seed)
    W, H = 40, 32
    fr = []
    for k in range(3):
        w, h = (W, H) if k == 0 else (int(r.integers(8, W + 1)), int(r.integers(8, H + 1)))
        x0, y0 = (0, 0) if k == 0 else (int(r.integers(0, W - w + 1)), int(r.integers(0, H - h + 1)))
        img = r.integers(0, 256, (h, w, 4)).astype(np.uint8)
        img[..., :3] = np.where(r.random((h, w, 1)) < 0.5, 0, 255) * (r.random((1, 1, 3)) < 0.6)
        fr.append((img, x0, y0, 0 if k == 0 else [0, 3, 4][k] if seed % 2 else [0, 1, 2][k]))
    return bf.animation(W, H, fr, False)


def opsin(quant):
    op = list(OPSIN)
    for k in (0, 4, 8, 9, 10, 11):
        op[k] *= 1.08 if k % 2 else 0.93
    if quant:
        op[12:16] = [0.5, 0.7, 0.9, 0.3]
    cs = ic.jpegxl_encode(rich(48, 64, 3), distance=1.0, effort=7)
    return jw.with_opsin(cs, op)


def patch_entries(r, W, H, ne, modes):
    ents = []
    for _ in range(3):
        pw, ph = int(r.integers(2, W + 1)), int(r.integers(2, H + 1))
        x0, y0 = int(r.integers(0, W - pw + 1)), int(r.integers(0, H - ph + 1))
        uses = []
        for _ in range(2):
            x, y = int(r.integers(0, W - pw + 1)), int(r.integers(0, H - ph + 1))
            ms = [(int(r.choice(modes)), int(r.integers(0, max(ne, 1))), int(r.integers(0, 2)))
                  for _ in range(1 + ne)]
            uses.append((x, y, ms))
        ents.append((1, x0, y0, pw, ph, uses))
    return ents


def patches(seed, ne, xyb):
    """A reference frame and a frame drawing patches from it with random modes."""
    r = np.random.default_rng(seed)
    W, H = 32, 24

    def chans():
        if xyb:
            c = [r.integers(0, 400, (H, W)), r.integers(-100, 100, (H, W)), r.integers(-80, 80, (H, W))]
        else:
            c = [r.integers(0, 256, (H, W)) for _ in range(3)]
        return c + [alpha_like(r, r.integers(0, 256, (H, W))) for _ in range(ne)]

    ref, cur = chans(), chans()
    ents = patch_entries(r, W, H, ne, list(range(8)))
    w = jw.Bits()
    jw.header(w, W, H, extras=[jw.Extra(kind=0) for _ in range(ne)], xyb=xyb)
    jw.frame(w, ne, xyb=xyb, kind=2, save_as=1, last=False, save_before_ct=1)
    jw.section(w, [jw.lf_global(ref)])
    jw.frame(w, ne, xyb=xyb, flags=2)
    jw.section(w, [jw.lf_global(cur, patches=jw.patch_dict(ents, ne))])
    return w.bytes()


def ec_shift(seed, ups, shifts, ecu):
    """Extra channels with a dimension shift, upsampled by their own factor."""
    r = np.random.default_rng(seed)
    W, H = 37, 29
    fw, fh = -(-W // ups), -(-H // ups)
    c = [r.integers(0, 256, (fh, fw)) for _ in range(3)]
    for s, u in zip(shifts, ecu):
        f = (u << s) // ups
        c.append(r.integers(0, 256, (-(-fh // f), -(-fw // f))))
    w = jw.Bits()
    jw.header(w, W, H, extras=[jw.Extra(kind=k % 2, shift=s) for k, s in enumerate(shifts)])
    jw.frame(w, len(shifts), ups=ups, ecups=ecu)
    jw.section(w, [jw.lf_global(c)])
    return w.bytes()


def ec_apart(seed, xyb, under_patches):
    """Extra channels upsampled apart in a reference frame, and (under_patches) in the frame
    drawing patches from it."""
    r = np.random.default_rng(seed)
    W, H, ne = 30, 22, 2
    ecu = [2, 4]
    ecu2 = ecu if under_patches else [1, 1]

    def chans(e):
        if xyb:
            c = [r.integers(0, 400, (H, W)), r.integers(-100, 100, (H, W)), r.integers(-80, 80, (H, W))]
        else:
            c = [r.integers(0, 256, (H, W)) for _ in range(3)]
        return c + [r.integers(0, 256, (-(-H // u), -(-W // u))) for u in e]

    ents = patch_entries(r, W, H, ne, [1, 2, 4, 6])
    ents = [(a, b, c, d, e, [(x, y, [(m, al, 0) for m, al, _ in ms]) for x, y, ms in us])
            for a, b, c, d, e, us in ents]
    w = jw.Bits()
    jw.header(w, W, H, extras=[jw.Extra(kind=0) for _ in range(ne)], xyb=xyb)
    jw.frame(w, ne, xyb=xyb, kind=2, save_as=1, last=False, save_before_ct=1, ecups=ecu)
    jw.section(w, [jw.lf_global(chans(ecu))])
    jw.frame(w, ne, xyb=xyb, flags=2, ecups=ecu2)
    jw.section(w, [jw.lf_global(chans(ecu2), patches=jw.patch_dict(ents, ne))])
    return w.bytes()


def filters(seed, grey, bits, flt):
    """Gabor-like smoothing and the edge-preserving filter on an integer modular frame."""
    r = np.random.default_rng(seed)
    W, H = 41, 33
    mx = (1 << bits) - 1
    n = 1 if grey else 3
    base = r.integers(0, mx + 1, (n, 1, 1))
    c = [np.clip(base[k] + r.integers(-mx // 20, mx // 20 + 1, (H, W)) * (r.random((H, W)) < 0.5), 0, mx)
         for k in range(n)]
    w = jw.Bits()
    jw.header(w, W, H, bits=bits, grey=grey)
    jw.frame(w, 0, filters=flt)
    jw.section(w, [jw.lf_global(c)])
    return w.bytes()


def delta_palette(seed, bits, dpred):
    """A palette whose indices run below 0 (implicit deltas) and past its colours."""
    r = np.random.default_rng(seed)
    W, H, ncol = 27, 23, 5
    pal = r.integers(0, 1 << bits, (3, ncol))
    idx = r.integers(-150, ncol + 3, (H, W))
    w = jw.Bits()
    jw.header(w, W, H, bits=bits)
    jw.frame(w, 0)
    jw.section(w, [jw.lf_global([pal, idx], transforms=[jw.palette_tr(0, 3, ncol, 0, dpred)])])
    return w.bytes()


def cases():
    return [
        ("blend_float_a", lambda: blend_float(0)),
        ("blend_float_b", lambda: blend_float(1)),
        ("opsin_matrix", lambda: opsin(False)),
        ("opsin_quant", lambda: opsin(True)),
        ("patches_rgb", lambda: patches(1, 0, False)),
        ("patches_alpha", lambda: patches(2, 1, False)),
        ("patches_ec2", lambda: patches(3, 2, False)),
        ("patches_xyb", lambda: patches(4, 1, True)),
        ("ec_shift", lambda: ec_shift(5, 1, [1, 2], [2, 1])),
        ("ec_shift_ups", lambda: ec_shift(6, 2, [0, 1], [8, 4])),
        ("ec_apart_ref", lambda: ec_apart(7, False, False)),
        ("ec_apart_patches", lambda: ec_apart(8, True, True)),
        ("filters_rgb", lambda: filters(9, False, 8, (True, 2, 2.0))),
        ("filters_grey12", lambda: filters(10, True, 12, "default")),
        ("palette_implicit", lambda: delta_palette(11, 8, 0)),
        ("palette_wp", lambda: delta_palette(12, 10, 6)),
    ]


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "tests/data/jxl/blackbox"
    os.makedirs(outdir, exist_ok=True)
    only = sys.argv[2:]
    for name, make in cases():
        if only and name not in only:
            continue
        data = make()
        frames = decode_float(data)
        with open(os.path.join(outdir, name + ".jxl"), "wb") as f:
            f.write(data)
        for k, fr in enumerate(frames):
            with open(os.path.join(outdir, f"{name}.{k}.ref.jxl"), "wb") as f:
                f.write(ic.jpegxl_encode(to8(fr), lossless=True, effort=7))
        print(name, len(data), len(frames))


if __name__ == "__main__":
    main()
