#!/usr/bin/env python3
"""Writes the JPEG XL test files of tests/data/jxl/more/, each checked against libjxl (#2509).

Usage: python3 tools/jxl/more_fixtures.py [OUTDIR [NAME...]]   (pip install imagecodecs numpy)

The last cases std.jxl.7 listed as Unsupported, and two kinds of file that decoded wrong:
splines on upsampled frames (libjxl files with spliced splines, as feature_fixtures.py does);
splines and noise on modular frames that are not XYB (RGB, grey, 16-bit, float); modular YCbCr
frames, with patches from a YCbCr reference frame; patch blend modes 2-7 and restoration
filters on floating-point samples; an upsampled XYB reference frame; lossy files libjxl writes
in the image's own colour space (VarDCT that is not XYB: uses_original_profile), with LF frames
and photon noise; and an XYB VarDCT image with an unknown transfer function. Codestreams
libjxl's encoder does not write come from tools/jxl/jxlwrite.py.

NAME.K.ref.jxl is libjxl's float decode of frame K (tools/jxl/libjxl_dec.py) rounded to 8
bits and stored losslessly; tests/cases/std_jxl_more.ail compares every sample to within 1.
libjxl refuses two kinds of file: an unknown transfer (whose reference is libjxl's decode of
the same file with the linear transfer, as jxl-oxide decodes it) and extra channels upsampled
apart under patches in an upsampled frame (no reference; the test expects Unsupported).
ADR 1546, ADR 1557.
"""
import os, sys
import numpy as np
import imagecodecs as ic

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import jxlwrite as jw  # noqa: E402
import libjxl_enc as E  # noqa: E402
import feature_fixtures as ff  # noqa: E402
import pq_fixtures as pq  # noqa: E402
from blackbox_fixtures import patch_entries, alpha_like  # noqa: E402
from float_fixtures import picture  # noqa: E402
from lossy_fixtures import rich  # noqa: E402
from libjxl_dec import decode_float, to8  # noqa: E402


def lf_section(chans, splines=None, noise=None, patches=None):
    """lf_global with splines (K.4) and noise (K.5) after the patches."""
    s = jw.Bits()
    if patches is not None:
        patches(s)
    if splines is not None:
        for b in ff.spline_bits(splines, 0):
            s.u(1, b)
    if noise is not None:
        for v in noise:
            s.u(10, v)
    s.flag(1)
    s.flag(0)
    jw.modular(s, chans)
    return s.bytes()


def float_bits(r, shape, bits, lo=0.0, hi=1.0):
    """Random floating-point samples as their bits (binary16 or binary32)."""
    v = r.uniform(lo, hi, shape)
    if bits == 16:
        return v.astype(np.float16).view(np.uint16).astype(np.int64)
    return v.astype(np.float32).view(np.uint32).astype(np.int64)


def features(seed, spl=True, noi=False, grey=False, bits=8, flt=False):
    """Splines and/or noise on a modular frame that is not XYB."""
    r = np.random.default_rng(seed)
    W, H = 48, 40
    n = 1 if grey else 3
    fexp = (5 if bits == 16 else 8) if flt else None
    if flt:
        c = [float_bits(r, (H, W), bits, 0.1, 0.9) for _ in range(n)]
    else:
        c = [r.integers(0, 1 << bits, (H, W)) for _ in range(n)]
    sp = ff.random_splines(r, W, H, 3) if spl else None
    nz = [int(v) for v in r.integers(100, 900, 8)] if noi else None
    w = jw.Bits()
    jw.header(w, W, H, bits=bits, grey=grey, fexp=fexp)
    jw.frame(w, 0, flags=(16 if spl else 0) | (1 if noi else 0))
    jw.section(w, [lf_section(c, sp, nz)])
    return w.bytes()


def spline_ups(seed, ups):
    """libjxl's file of an upsampled frame with splines spliced in (drawn at the coded size)."""
    img = rich(64, 80, seed)
    return ff.spline_case(img, seed, 3, distance=2.0, opts=[(E.RESAMPLING, ups)])


def ycc(seed, patches, ref_ycc=False, bits=8, ne=0):
    """A modular YCbCr frame (Cb, Y, Cr), with patches from a reference frame saved before
    its colour transform."""
    r = np.random.default_rng(seed)
    W, H = 32, 24

    def chans():
        return ([r.integers(0, 1 << bits, (H, W)) for _ in range(3)]
                + [r.integers(0, 256, (H, W)) for _ in range(ne)])
    w = jw.Bits()
    jw.header(w, W, H, bits=bits, extras=[jw.Extra(kind=0) for _ in range(ne)])
    if patches:
        ents = patch_entries(r, W, H, ne, [1, 2, 4])
        jw.frame(w, ne, kind=2, save_as=1, last=False, save_before_ct=1, ycc=ref_ycc)
        jw.section(w, [jw.lf_global(chans())])
        jw.frame(w, ne, flags=2, ycc=True)
        jw.section(w, [jw.lf_global(chans(), patches=jw.patch_dict(ents, ne))])
    else:
        jw.frame(w, ne, ycc=True)
        jw.section(w, [jw.lf_global(chans())])
    return w.bytes()


def float_patches(seed, ne, bits, ebits=None):
    """Patches with every blend mode on floating-point samples."""
    r = np.random.default_rng(seed)
    W, H = 32, 24
    fexp = 5 if bits == 16 else 8
    eb = ebits or bits
    efexp = None if eb == 8 else (5 if eb == 16 else 8)

    def chans():
        c = [float_bits(r, (H, W), bits) for _ in range(3)]
        for _ in range(ne):
            c.append(float_bits(r, (H, W), eb) if efexp else alpha_like(r, r.integers(0, 256, (H, W))))
        return c
    ents = patch_entries(r, W, H, ne, list(range(8)))
    w = jw.Bits()
    jw.header(w, W, H, bits=bits, fexp=fexp,
              extras=[jw.Extra(kind=0, bits=eb, fexp=efexp) for _ in range(ne)])
    jw.frame(w, ne, kind=2, save_as=1, last=False, save_before_ct=1)
    jw.section(w, [jw.lf_global(chans())])
    jw.frame(w, ne, flags=2)
    jw.section(w, [jw.lf_global(chans(), patches=jw.patch_dict(ents, ne))])
    return w.bytes()


def float_filters(seed, bits, flt, grey=False):
    """Gaborish and the edge-preserving filter on a modular frame of floating-point samples."""
    r = np.random.default_rng(seed)
    W, H = 33, 27
    n = 1 if grey else 3
    c = [float_bits(r, (H, W), bits, 0.2, 0.8) for _ in range(n)]
    w = jw.Bits()
    jw.header(w, W, H, bits=bits, fexp=5 if bits == 16 else 8, grey=grey)
    jw.frame(w, 0, filters=flt)
    jw.section(w, [jw.lf_global(c)])
    return w.bytes()


def xyb_ref_ups(seed, ups, ne):
    """An upsampled XYB modular reference frame, and a frame drawing patches from it."""
    r = np.random.default_rng(seed)
    W, H = 40, 32
    fw, fh = -(-W // ups), -(-H // ups)

    def chans(cw, ch):
        c = [r.integers(0, 400, (ch, cw)), r.integers(-100, 100, (ch, cw)), r.integers(-80, 80, (ch, cw))]
        return c + [r.integers(0, 256, (ch, cw)) for _ in range(ne)]
    ents = patch_entries(r, W, H, ne, [1, 2])
    w = jw.Bits()
    jw.header(w, W, H, extras=[jw.Extra(kind=0) for _ in range(ne)], xyb=True)
    jw.frame(w, ne, xyb=True, kind=2, save_as=1, last=False, save_before_ct=1, ups=ups,
             ecups=[ups] * ne)
    jw.section(w, [jw.lf_global(chans(fw, fh))])
    jw.frame(w, ne, xyb=True, flags=2)
    jw.section(w, [jw.lf_global(chans(W, H), patches=jw.patch_dict(ents, ne))])
    return w.bytes()


def ec_apart_ups(seed):
    """Extra channels upsampled apart (4x, 8x) under patches in a 2x upsampled frame:
    libjxl's decoder refuses it."""
    r = np.random.default_rng(seed)
    W, H, ne, ups, ecu = 40, 32, 2, 2, [4, 8]
    fw, fh = W // ups, H // ups
    ents = patch_entries(r, fw, fh, ne, [1, 2])
    w = jw.Bits()
    jw.header(w, W, H, extras=[jw.Extra(kind=0) for _ in range(ne)])
    jw.frame(w, ne, kind=2, save_as=1, last=False, save_before_ct=1)
    jw.section(w, [jw.lf_global([r.integers(0, 256, (H, W)) for _ in range(3 + ne)])])
    jw.frame(w, ne, flags=2, ups=ups, ecups=ecu)
    c = [r.integers(0, 256, (fh, fw)) for _ in range(3)]
    c += [r.integers(0, 256, (-(-fh // (u // ups)), -(-fw // (u // ups)))) for u in ecu]
    jw.section(w, [jw.lf_global(c, patches=jw.patch_dict(ents, ne))])
    return w.bytes()


def original(img, distance, opts=(), fopts=()):
    """libjxl's lossy file in the image's own colour space (VarDCT, not XYB)."""
    return E.encode(img, distance, opts=list(opts), fopts=list(fopts), original=1)


def unknown_tf():
    """An XYB VarDCT file whose transfer function is rewritten from linear to unknown (same
    bit count: enum 8 and 2 both take selector 2 and 4 bits), and the linear file it came
    from, whose libjxl decode is the reference."""
    p = np.clip(picture(48, 64, 81)[..., :3], 0, 1)
    lin = pq.encode(p, 255.0, 1, tf=8)
    bits = [(lin[i >> 3] >> (i & 7)) & 1 for i in range(len(lin) * 8)]
    for at in range(len(bits) - 6):
        if bits[at:at + 6] == [0, 1, 0, 1, 1, 0]:
            b = list(bits)
            b[at + 2:at + 6] = [0, 0, 0, 0]
            data = bytes(sum(b[i + k] << k for k in range(8)) for i in range(0, len(b), 8))
            try:
                decode_float(data)
            except RuntimeError:
                return data, lin  # libjxl refuses only the rewritten transfer function
    raise SystemExit('transfer function not found')


def cases():
    g = rich(64, 80, 60)
    return [
        ("spline_ups2", lambda: spline_ups(41, 2)),
        ("spline_ups4", lambda: spline_ups(42, 4)),
        ("spline_rgb", lambda: features(100)),
        ("spline_rgb16", lambda: features(5, bits=16)),
        ("spline_grey", lambda: features(2, grey=True)),
        ("spline_f32_noise", lambda: features(7, noi=True, bits=32, flt=True)),
        ("noise_rgb", lambda: features(3, spl=False, noi=True)),
        ("noise_f16", lambda: features(8, spl=False, noi=True, bits=16, flt=True)),
        ("ycc", lambda: ycc(1, False)),
        ("ycc16", lambda: ycc(4, False, bits=16)),
        ("ycc_patches", lambda: ycc(2, True, ne=1)),
        ("ycc_patches_ref", lambda: ycc(5, True, ref_ycc=True)),
        ("fpatch16", lambda: float_patches(1, 0, 16)),
        ("fpatch32", lambda: float_patches(2, 0, 32)),
        ("fpatch16_alpha", lambda: float_patches(3, 1, 16)),
        ("fpatch32_alpha8", lambda: float_patches(4, 1, 32, ebits=8)),
        ("ffilter16", lambda: float_filters(1, 16, (True, 2, 2.0))),
        ("ffilter32", lambda: float_filters(2, 32, "default")),
        ("ffilter16_grey", lambda: float_filters(3, 16, (False, 1, 1.0), grey=True)),
        ("xyb_ref_ups2", lambda: xyb_ref_ups(1, 2, 0)),
        ("xyb_ref_ups4", lambda: xyb_ref_ups(2, 4, 1)),
        ("orig", lambda: original(g, 2.0)),
        ("orig_filters", lambda: original(g, 3.0, opts=[(E.GABORISH, 1), (E.EPF, 3)])),
        ("orig_alpha", lambda: original(np.dstack([g, rich(64, 80, 61)[..., :1]]), 2.0)),
        ("orig_grey", lambda: original(g[..., 1].copy(), 2.0)),
        ("orig_f32", lambda: original(g.astype(np.float32) / 255, 2.0)),
        ("orig_ups2", lambda: original(g, 3.0, opts=[(E.RESAMPLING, 2)])),
        ("orig_noise", lambda: original(g, 2.0, fopts=[(E.PHOTON_NOISE, 3200.0)])),
        ("orig_lf", lambda: original(rich(96, 128, 62), 2.0, opts=[(E.PROGRESSIVE_DC, 1)])),
        ("orig_lf2", lambda: original(rich(96, 128, 63), 2.0, opts=[(E.PROGRESSIVE_DC, 2)])),
        ("orig_lf_grey", lambda: original(rich(96, 128, 64)[..., 1].copy(), 2.0,
                                          opts=[(E.PROGRESSIVE_DC, 1)])),
    ]


def write(outdir, name, data, ref_from=None):
    with open(os.path.join(outdir, name + ".jxl"), "wb") as f:
        f.write(data)
    frames = decode_float(ref_from or data)
    for k, fr in enumerate(frames):
        with open(os.path.join(outdir, f"{name}.{k}.ref.jxl"), "wb") as f:
            f.write(ic.jpegxl_encode(to8(fr), lossless=True, effort=7))
    print(name, len(data), len(frames))


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "tests/data/jxl/more"
    os.makedirs(outdir, exist_ok=True)
    only = sys.argv[2:]
    for name, make in cases():
        if not only or name in only:
            write(outdir, name, make())
    if not only or "unknown_tf" in only:
        data, lin = unknown_tf()
        write(outdir, "unknown_tf", data, ref_from=lin)
    if not only or "ec_apart_ups" in only:
        with open(os.path.join(outdir, "ec_apart_ups.jxl"), "wb") as f:
            f.write(ec_apart_ups(9))
        print("ec_apart_ups (libjxl refuses it)")


if __name__ == "__main__":
    main()
