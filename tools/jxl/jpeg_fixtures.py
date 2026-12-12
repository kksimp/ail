#!/usr/bin/env python3
"""Writes the recompressed-JPEG JPEG XL test files of tests/data/jxl/jpeg/ with libjxl.

Usage: python3 tools/jxl/jpeg_fixtures.py [--alpha] [OUTDIR]   (pip install imagecodecs numpy)
--alpha writes only the JA* cases: the JPEG with an alpha channel beside it, so a subsampled
YCbCr frame with an extra channel.

Each case NAME.jxl is a JPEG (libjpeg-turbo through imagecodecs) that libjxl transcodes
losslessly, as cjxl does by default for JPEG input: a YCbCr VarDCT frame with the
JPEG's own quantization tables and chroma subsampling. NAME.ref.jxl is libjxl's decode
of it to pixels, stored losslessly, so tests/cases/std_jxl_jpeg.ail compares
std.image.jxl with libjxl's samples (to 1 level of 255). ADR 1546.
"""
import ctypes as C, os, sys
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


def with_alpha(jpg, h, w):
    """libjxl's recompression of `jpg` with an alpha channel beside it (JxlEncoderAddJPEGFrame,
    then JxlEncoderSetExtraChannelBuffer): a subsampled YCbCr frame with an extra channel."""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import libjxl_enc as E
    lib = E.lib
    lib.JxlEncoderAddJPEGFrame.argtypes = [C.c_void_p, C.c_void_p, C.c_size_t]
    lib.JxlEncoderSetExtraChannelBuffer.argtypes = [C.c_void_p, C.c_void_p, C.c_void_p, C.c_size_t, C.c_uint32]
    a = ((np.indices((h, w)).sum(0) * 5) % 256).astype(np.uint8)
    enc = lib.JxlEncoderCreate(None)
    bi = (C.c_uint8 * 512)(); lib.JxlEncoderInitBasicInfo(bi)
    u32 = lambda off, v: C.c_uint32.from_buffer(bi, off).__setattr__('value', v)
    u32(4, w); u32(8, h); u32(12, 8); u32(36, 1); u32(52, 3); u32(56, 1); u32(60, 8)
    assert lib.JxlEncoderSetBasicInfo(enc, bi) == 0
    ce = (C.c_uint8 * 256)(); lib.JxlColorEncodingSetToSRGB(ce, 0)
    assert lib.JxlEncoderSetColorEncoding(enc, ce) == 0
    fs = lib.JxlEncoderFrameSettingsCreate(enc, None)
    assert lib.JxlEncoderAddJPEGFrame(fs, jpg, len(jpg)) == 0
    buf = a.tobytes()
    assert lib.JxlEncoderSetExtraChannelBuffer(fs, C.byref(E.Fmt(1, 2, 0, 0)), buf, len(buf), 0) == 0
    lib.JxlEncoderCloseInput(enc)
    out = bytearray(); chunk = 1 << 20
    while True:
        b = (C.c_uint8 * chunk)(); p = C.c_void_p(C.addressof(b)); n = C.c_size_t(chunk)
        st = lib.JxlEncoderProcessOutput(enc, C.byref(p), C.byref(n))
        out += bytes(b)[:chunk - n.value]
        if st != 2: break
    lib.JxlEncoderDestroy(enc)
    assert st == 0
    return bytes(out)


def alpha_cases():
    for name, (h, w, sub, seed) in {
        "ja420": (40, 56, "420", 8),
        "ja422": (33, 47, "422", 9),
        "ja440": (48, 40, "440", 10),
        "ja_groups": (40, 300, "420", 11),
    }.items():
        yield name, with_alpha(ic.jpeg8_encode(picture(h, w, seed), level=85, subsampling=sub), h, w)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    outdir = args[0] if args else "tests/data/jxl/jpeg"
    os.makedirs(outdir, exist_ok=True)
    made = [(name, ic.jpegxl_encode_jpeg(ic.jpeg8_encode(a, **kw))) for name, a, kw in cases()]
    if "--alpha" in sys.argv:  # only the JPEG + alpha cases (std.jxl.10, ADR 1557)
        made = list(alpha_cases())
    for name, data in made:
        ref = ic.jpegxl_encode(ic.jpegxl_decode(data), lossless=True, effort=9)
        for suffix, d in ((".jxl", data), (".ref.jxl", ref)):
            with open(os.path.join(outdir, name + suffix), "wb") as f:
                f.write(d)
        print(name, len(data), len(ref))


if __name__ == "__main__":
    main()
