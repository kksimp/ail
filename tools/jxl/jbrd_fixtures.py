#!/usr/bin/env python3
"""Writes the JPEG rebuild test files of tests/data/jxl/jbrd/ with libjxl.

Usage: python3 tools/jxl/jbrd_fixtures.py [OUTDIR]   (pip install imagecodecs numpy pillow)

Each case is a JPEG, NAME.jpg (libjpeg-turbo through imagecodecs or Pillow), and libjxl's
lossless recompression of it, NAME.jxl, which keeps the JPEG's layout in a `jbrd` box.
The script checks that libjxl's own rebuild (`jpegxl_decode_jpeg`) gives NAME.jpg back
byte for byte; tests/cases/std_jxl_jbrd.ail checks that `jxl.to_jpeg` does too
(std.jxl.11, ADR 1557). Cases whose JPEG std.image.jxl does not rebuild are named in
NO_REBUILD and only have their .jxl written.
"""
import io, os, sys
import numpy as np
import imagecodecs as ic
from PIL import Image


def picture(h, w, seed):
    r = np.random.default_rng(seed)
    y, x = np.mgrid[0:h, 0:w]
    a = np.stack([x * 255 // max(w - 1, 1), y * 255 // max(h - 1, 1), (x * y // 7) % 256], -1)
    a = a + r.normal(0, 16, a.shape)
    a[h // 4:h // 2, w // 3:w // 2] = [20, 240, 60]
    return np.clip(a, 0, 255).astype(np.uint8)


def pil(a, **kw):
    out = io.BytesIO()
    Image.fromarray(a).save(out, "JPEG", **kw)
    return out.getvalue()


def with_segments(jpg, segs):
    # Inserts the given marker segments (marker byte, payload) after SOI and the JFIF APP0.
    at = 2
    if jpg[2:4] == b"\xff\xe0":
        at = 4 + (jpg[4] << 8 | jpg[5])
    extra = b"".join(b"\xff" + bytes([m]) + (len(p) + 2).to_bytes(2, "big") + p for m, p in segs)
    return jpg[:at] + extra + jpg[at:]


EXIF = b"Exif\x00\x00II*\x00\x08\x00\x00\x00\x01\x00\x12\x01\x03\x00\x01\x00\x00\x00\x01\x00\x00\x00\x00\x00\x00\x00"
XMP = b"http://ns.adobe.com/xap/1.0/\x00<x:xmpmeta xmlns:x='adobe:ns:meta/'></x:xmpmeta>"


def cases():
    p = picture(40, 72, 11)
    return [
        ("prog", pil(p, quality=85, progressive=True)),
        ("prog420", pil(picture(33, 47, 12), quality=70, progressive=True, subsampling=2)),
        ("prog_grey", pil(np.ascontiguousarray(p[..., 1]), quality=90, progressive=True)),
        ("restart", pil(p, quality=80, restart_marker_blocks=3)),
        ("restart_rows", pil(picture(48, 64, 13), quality=75, subsampling=2, restart_marker_rows=1)),
        ("prog_restart", pil(p, quality=88, progressive=True, restart_marker_blocks=5)),
        ("j422", ic.jpeg8_encode(picture(40, 64, 14), level=80, subsampling="422")),
        ("j440", ic.jpeg8_encode(picture(40, 48, 15), level=85, subsampling="440")),
        ("groups", ic.jpeg8_encode(picture(40, 300, 16), level=60, subsampling="420")),
        ("optimized", pil(p, quality=60, optimize=True, subsampling=1)),
        ("rgb", ic.jpeg8_encode(p, level=85, outcolorspace="RGB")),
        ("comment", pil(p, quality=80, comment=b"made for std.image.jxl")),
        ("meta", with_segments(pil(p, quality=82), [(0xE1, EXIF), (0xE1, XMP), (0xEB, b"app eleven data"), (0xFE, b"a note")])),
        ("icc", ic.jpeg8_encode(p, level=85, iccprofile=_srgb_icc())),
        ("icc_lab", pil(p, quality=80, icc_profile=_lab_icc())),
        ("icc_big", ic.jpeg8_encode(p, level=75, iccprofile=_big_icc())),
    ]


def _srgb_icc():
    from PIL import ImageCms
    return ImageCms.ImageCmsProfile(ImageCms.createProfile("sRGB")).tobytes()


def _lab_icc():
    from PIL import ImageCms
    return ImageCms.ImageCmsProfile(ImageCms.createProfile("LAB")).tobytes()


def _big_icc():
    # An sRGB profile padded with a private tag past 65,519 bytes, so the JPEG splits
    # it over two APP2 markers.
    icc = bytearray(_srgb_icc())
    n = int.from_bytes(icc[128:132], "big")
    pad = bytes((i * 7) % 251 for i in range(70000))
    end = len(icc)
    table = icc[132:132 + 12 * n]
    table += b"zzzz" + (end + 12).to_bytes(4, "big") + len(pad).to_bytes(4, "big")
    body = icc[132 + 12 * n:]
    out = icc[:128] + (n + 1).to_bytes(4, "big") + table + body + pad
    # Every offset moved by the 12 bytes of the new tag entry.
    for k in range(n):
        o = 132 + 12 * k + 4
        out[o:o + 4] = (int.from_bytes(out[o:o + 4], "big") + 12).to_bytes(4, "big")
    out[0:4] = len(out).to_bytes(4, "big")
    return bytes(out)


NO_REBUILD = set()


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "tests/data/jxl/jbrd"
    os.makedirs(outdir, exist_ok=True)
    for name, jpg in cases():
        data = ic.jpegxl_encode_jpeg(jpg)
        back = ic.jpegxl_decode_jpeg(data)
        assert back == jpg, f"{name}: libjxl does not rebuild the JPEG"
        with open(os.path.join(outdir, name + ".jxl"), "wb") as f:
            f.write(data)
        if name not in NO_REBUILD:
            with open(os.path.join(outdir, name + ".jpg"), "wb") as f:
                f.write(jpg)
        print(name, len(jpg), len(data))


if __name__ == "__main__":
    main()
