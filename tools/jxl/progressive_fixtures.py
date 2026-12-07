#!/usr/bin/env python3
"""Writes the progressive JPEG XL test files of tests/data/jxl/progressive/ with libjxl.

Usage: python3 tools/jxl/progressive_fixtures.py [OUTDIR]   (pip install imagecodecs numpy)

The frames are encoded through libjxl's encoder API (tools/jxl/libjxl_enc.py) with the
progressive options cjxl's -p uses: AC in several passes (progressive_ac, qprogressive_ac)
and the LF in LF frames (progressive_dc 1 and 2; level 2 also brings DCT-parameter
dequant tables). NAME.ref.jxl is libjxl's decode, stored losslessly, which
tests/cases/std_jxl_progressive.ail compares to within 1 level. ADR 1546.
"""
import os, sys
import numpy as np
import imagecodecs as ic

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import libjxl_enc as enc  # noqa: E402
from lossy_fixtures import rich  # noqa: E402


def cases():
    return [
        ("pac", rich(64, 96, 40), ((enc.PROGRESSIVE_AC, 1),)),
        ("qpac", rich(64, 96, 41), ((enc.QPROGRESSIVE_AC, 1),)),
        ("lf1", rich(64, 96, 42), ((enc.PROGRESSIVE_DC, 1),)),
        ("lf2", rich(64, 96, 43), ((enc.PROGRESSIVE_DC, 2),)),
        ("both", rich(80, 300, 44), ((enc.PROGRESSIVE_DC, 1), (enc.PROGRESSIVE_AC, 1))),
    ]


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "tests/data/jxl/progressive"
    os.makedirs(outdir, exist_ok=True)
    for name, a, opts in cases():
        data = enc.encode(a, 1.0, opts)
        ref = ic.jpegxl_encode(ic.jpegxl_decode(data), lossless=True, effort=9)
        for suffix, d in ((".jxl", data), (".ref.jxl", ref)):
            with open(os.path.join(outdir, name + suffix), "wb") as f:
                f.write(d)
        print(name, len(data), len(ref))


if __name__ == "__main__":
    main()
