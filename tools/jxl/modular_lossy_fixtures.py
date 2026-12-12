#!/usr/bin/env python3
"""Writes the lossy modular JPEG XL test files (mod_*) of tests/data/jxl/lossy/ with libjxl.

Usage: python3 tools/jxl/modular_lossy_fixtures.py [OUTDIR [NAME...]]   (pip install imagecodecs numpy)

libjxl's encoder API (tools/jxl/libjxl_enc.py) with the modular option and a distance
gives XYB modular frames (cjxl -m -d): a photo, text with patches, and a photo with
alpha; then with Gaborish, with the edge-preserving filter, and at distances where libjxl
upsamples the frame 2x (with and without alpha). NAME.ref.jxl is libjxl's decode, stored losslessly, which
tests/cases/std_jxl_lossy.ail compares to within 1 level. ADR 1546.
"""
import os, sys
import numpy as np
import imagecodecs as ic

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import libjxl_enc as enc  # noqa: E402
from lossy_fixtures import rich, text  # noqa: E402


def cases():
    yy, xx = np.mgrid[0:80, 0:96]
    alpha = ((np.sin(xx / 7.0) * np.cos(yy / 5.0) * 0.5 + 0.5) * 255).astype(np.uint8)
    m = ((enc.MODULAR, 1),)
    return [
        ("mod_photo", rich(80, 96, 90), 1.0, m),
        ("mod_text", text(96, 128, 91), 2.0, m + ((enc.EFFORT, 7),)),
        ("mod_alpha", np.dstack([rich(80, 96, 92), alpha]), 3.0, m),
        ("mod_gab", rich(80, 96, 93), 1.5, m + ((enc.GABORISH, 1),)),
        ("mod_epf", rich(80, 96, 94), 1.5, m + ((enc.EPF, 2),)),
        ("mod_epf3", rich(80, 96, 95), 4.0, m + ((enc.EPF, 3), (enc.GABORISH, 1))),
        ("mod_ups", rich(100, 120, 96), 14.0, m),
        ("mod_ups_alpha", np.dstack([rich(80, 96, 97), alpha]), 6.0, m + ((enc.RESAMPLING, 2),)),
    ]


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "tests/data/jxl/lossy"
    os.makedirs(outdir, exist_ok=True)
    only = sys.argv[2:]
    for name, a, dist, opts in cases():
        if only and name not in only:
            continue
        data = enc.encode(a, dist, opts)
        ref = ic.jpegxl_encode(ic.jpegxl_decode(data), lossless=True, effort=9)
        for suffix, d in ((".jxl", data), (".ref.jxl", ref)):
            with open(os.path.join(outdir, name + suffix), "wb") as f:
                f.write(d)
        print(name, len(data), len(ref))


if __name__ == "__main__":
    main()
