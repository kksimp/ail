#!/usr/bin/env python3
"""Writes the ICC-tagged lossy JPEG XL test files of tests/data/jxl/icc/ with libjxl.

Usage: python3 tools/jxl/icc_fixtures.py [OUTDIR]   (pip install imagecodecs numpy)

Each image is given to libjxl's encoder (tools/jxl/libjxl_enc.py) with an RGB matrix and
curve ICC profile, built here, whose tone curve is a 1024-entry table, so that libjxl keeps
the profile instead of turning it into an enum colour encoding. libjxl's decoder, with no
colour management, gives such an XYB image in linear sRGB. NAME.ref.jxl is libjxl's decode,
stored losslessly, which tests/cases/std_jxl_icc.ail compares to within 1 level. ADR 1546.
"""
import os, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import imagecodecs as ic  # noqa: E402
import libjxl_enc as enc  # noqa: E402
from lossy_fixtures import rich  # noqa: E402


def s15(v):
    return struct.pack(">i", int(round(v * 65536)))


def xyz(x, y, z):
    return b"XYZ \0\0\0\0" + s15(x) + s15(y) + s15(z)


def curve(n, g):
    t = [int(round(((i / (n - 1)) ** g) * 65535)) for i in range(n)]
    return b"curv\0\0\0\0" + struct.pack(">I", n) + b"".join(struct.pack(">H", v) for v in t)


def text(t):
    return (b"mluc\0\0\0\0" + struct.pack(">II", 1, 12) + b"enUS" + struct.pack(">II", len(t) * 2, 28)
            + t.encode("utf-16-be"))


def profile(prims, g):
    """An ICC v4 display profile: D50 colourants `prims` and one tone curve of gamma `g`."""
    trc = curve(1024, g)
    tags = [(b"desc", text("test")), (b"cprt", text("none")), (b"wtpt", xyz(0.9642, 1.0, 0.8249)),
            (b"rXYZ", xyz(*prims[0])), (b"gXYZ", xyz(*prims[1])), (b"bXYZ", xyz(*prims[2])),
            (b"rTRC", trc), (b"gTRC", trc), (b"bTRC", trc)]
    off = 128 + 4 + 12 * len(tags)
    table, data = b"", b""
    for sig, d in tags:
        d += b"\0" * (-len(d) % 4)
        table += sig + struct.pack(">II", off + len(data), len(d))
        data += d
    body = struct.pack(">I", len(tags)) + table + data
    hdr = (struct.pack(">I", 128 + len(body)) + b"none" + bytes([4, 0x40, 0, 0]) + b"mntrRGB XYZ "
           + b"\0" * 12 + b"acsp" + b"APPL" + b"\0" * 20 + struct.pack(">I", 0)
           + s15(0.9642) + s15(1.0) + s15(0.8249) + b"none" + b"\0" * 44)
    return hdr + body


ADOBE = [(0.6097, 0.3111, 0.0195), (0.2053, 0.6257, 0.0609), (0.1492, 0.0632, 0.7446)]
WIDE = [(0.7977, 0.2880, 0.0), (0.1352, 0.7119, 0.0), (0.0313, 0.0001, 0.8249)]


def cases():
    return [("adobe", rich(64, 96, 60), profile(ADOBE, 1.8)), ("wide", rich(80, 72, 61), profile(WIDE, 2.4))]


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "tests/data/jxl/icc"
    os.makedirs(outdir, exist_ok=True)
    for name, a, icc in cases():
        data = enc.encode(a, 1.0, icc=icc)
        ref = ic.jpegxl_encode(ic.jpegxl_decode(data), lossless=True, effort=9)
        for suffix, d in ((".jxl", data), (".ref.jxl", ref)):
            with open(os.path.join(outdir, name + suffix), "wb") as f:
                f.write(d)
        print(name, len(data), len(ref))


if __name__ == "__main__":
    main()
