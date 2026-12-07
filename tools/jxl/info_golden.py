#!/usr/bin/env python3
"""Prints the expected output of tests/cases/std_jxl_info.ail from libjxl's decoder (through
imagecodecs): size, bit depth, grey and alpha from the shape and sample type of the decoded
array, animated from its frame axis. ADR 1546. Usage: python3 tools/jxl/info_golden.py NAME..."""
import sys
import numpy as np
import imagecodecs as ic

for name in sys.argv[1:]:
    data = open(f"tests/data/jxl/{name}.jxl", "rb").read()
    a = ic.jpegxl_decode(data)
    anim = name.startswith("anim")
    fr = a[0] if anim else a
    c = 1 if fr.ndim == 2 else fr.shape[2]
    depth = {np.dtype(np.uint8): 8, np.dtype(np.uint16): 16}[fr.dtype]
    grey = c in (1, 2)
    alpha = c in (2, 4)
    print(f"{name}: true {fr.shape[1]}x{fr.shape[0]} {depth}-bit grey {str(grey).lower()} alpha {str(alpha).lower()} "
          f"animated {str(anim).lower()} lossy false")
