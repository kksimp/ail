#!/usr/bin/env python3
"""Writes the blend-mode JPEG XL test files of tests/data/jxl/blend/ with libjxl.

Usage: python3 tools/jxl/blend_fixtures.py [OUTDIR]   (pip install imagecodecs numpy)

Two-frame RGBA animations whose second frame is a cropped layer drawn with the alpha-weighted
add (3) or multiply (4) blend mode, lossless and lossy, written through libjxl's public
encoder API (tools/jxl/libjxl_enc.py). NAME.K.ref.jxl is libjxl's decode of frame K stored
losslessly. tests/cases/std_jxl_blend.ail requires every sample within 1 level (libjxl
blends in 32-bit floating point). ADR 1546.
"""
import ctypes as C, os, sys
import numpy as np
import imagecodecs as ic

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import libjxl_enc as enc  # noqa: E402

lib = enc.lib
lib.JxlEncoderSetFrameHeader.argtypes = [C.c_void_p, C.c_void_p]
lib.JxlEncoderInitFrameHeader.argtypes = [C.c_void_p]
lib.JxlEncoderSetExtraChannelBlendInfo.argtypes = [C.c_void_p, C.c_size_t, C.c_void_p]
lib.JxlEncoderInitBlendInfo.argtypes = [C.c_void_p]
lib.JxlEncoderSetFrameLossless.argtypes = [C.c_void_p, C.c_int]


class Blend(C.Structure):
    _fields_ = [("mode", C.c_int), ("source", C.c_uint32), ("alpha", C.c_uint32), ("clamp", C.c_int)]


class Layer(C.Structure):
    _fields_ = [
        ("have_crop", C.c_int), ("x0", C.c_int32), ("y0", C.c_int32), ("xs", C.c_uint32),
        ("ys", C.c_uint32), ("blend", Blend), ("save", C.c_uint32),
    ]


class FrameHeader(C.Structure):
    _fields_ = [("dur", C.c_uint32), ("tc", C.c_uint32), ("nl", C.c_uint32), ("last", C.c_int), ("layer", Layer)]


def animation(W, H, frames, lossless):
    """8-bit RGBA animation; frames are (rgba, x0, y0, blend mode)."""
    e = lib.JxlEncoderCreate(None)
    bi = (C.c_uint8 * 512)()
    lib.JxlEncoderInitBasicInfo(bi)
    # size, 8 bits, uses original profile when lossless, animation, 3 colours, 1 alpha of 8 bits,
    # 100 ticks per second
    for off, v in ((4, W), (8, H), (12, 8), (36, int(lossless)), (44, 1), (52, 3), (56, 1), (60, 8),
                   (88, 100), (92, 1), (96, 0)):
        C.c_uint32.from_buffer(bi, off).value = v
    assert lib.JxlEncoderSetBasicInfo(e, bi) == 0
    ce = (C.c_uint8 * 256)()
    lib.JxlColorEncodingSetToSRGB(ce, 0)
    lib.JxlEncoderSetColorEncoding(e, ce)
    fs = lib.JxlEncoderFrameSettingsCreate(e, None)
    lib.JxlEncoderFrameSettingsSetOption(fs, enc.EFFORT, 7)
    if lossless:
        lib.JxlEncoderSetFrameLossless(fs, 1)
    else:
        lib.JxlEncoderSetFrameDistance(fs, 1.0)
    for img, x0, y0, mode in frames:
        fh = FrameHeader()
        lib.JxlEncoderInitFrameHeader(C.byref(fh))
        fh.dur = 5
        h, w = img.shape[:2]
        if (x0, y0, w, h) != (0, 0, W, H):
            fh.layer.have_crop, fh.layer.x0, fh.layer.y0, fh.layer.xs, fh.layer.ys = 1, x0, y0, w, h
        fh.layer.blend.mode = mode
        assert lib.JxlEncoderSetFrameHeader(fs, C.byref(fh)) == 0
        b = Blend()
        lib.JxlEncoderInitBlendInfo(C.byref(b))
        b.mode = mode
        lib.JxlEncoderSetExtraChannelBlendInfo(fs, 0, C.byref(b))
        pf = enc.Fmt(4, 2, 0, 0)
        buf = np.ascontiguousarray(img, np.uint8).tobytes()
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


def picture(h, w, s, round_alpha=False):
    y, x = np.mgrid[0:h, 0:w]
    img = np.dstack([(x * 3 + s * 20) % 256, (y * 4 + s * 7) % 256, ((x + y) * 2) % 256, np.full((h, w), 255)])
    if round_alpha:
        inside = (x - w / 2) ** 2 + (y - h / 2) ** 2 < (min(w, h) / 2.5) ** 2
        img[..., 3] = np.where(inside, 255, np.where((x + y) % 5 == 0, 128, 0))
    return img.astype(np.uint8)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "tests/data/jxl/blend"
    os.makedirs(outdir, exist_ok=True)
    W, H = 96, 72
    cases = {
        "muladd": [(picture(H, W, 0), 0, 0, 0), (picture(30, 30, 1, True), 20, 20, 3)],
        "mul": [(picture(H, W, 0), 0, 0, 0), (picture(30, 30, 1), 20, 20, 4)],
    }
    for name, frames in cases.items():
        for lossless in (True, False):
            nm = f"{name}_{'ll' if lossless else 'lossy'}"
            data = animation(W, H, frames, lossless)
            with open(os.path.join(outdir, nm + ".jxl"), "wb") as f:
                f.write(data)
            for k, fr in enumerate(ic.jpegxl_decode(data)):
                with open(os.path.join(outdir, f"{nm}.{k}.ref.jxl"), "wb") as f:
                    f.write(ic.jpegxl_encode(fr, lossless=True, effort=9))
            print(nm, len(data))


if __name__ == "__main__":
    main()
