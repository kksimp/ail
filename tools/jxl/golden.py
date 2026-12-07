#!/usr/bin/env python3
"""Prints the expected output of tests/cases/std_jxl_decode.ail from libjxl's own decoder
(through imagecodecs), never from AIL: per shown frame, the RGBA size, the four channel
sums and the same rolling hash the test computes. 16-bit samples become 8-bit as
round(v * 255 / 65535). ADR 1546.

Usage: python3 tools/jxl/golden.py NAME...   (files in tests/data/jxl/)
"""
import sys
import numpy as np
import imagecodecs as ic


def to8(a):
    if a.dtype == np.uint8:
        return a.astype(np.int64)
    if a.dtype == np.uint16:
        return (a.astype(np.int64) * 510 + 65535) // (2 * 65535)
    raise SystemExit("unexpected sample type %s" % a.dtype)


def rgba(a):
    if a.ndim == 2:
        a = a[..., None]
    r = to8(a)
    c = r.shape[-1]
    one = np.full_like(r[..., :1], 255)
    if c == 1:
        return np.concatenate([r, r, r, one], -1)
    if c == 2:
        return np.concatenate([r[..., :1]] * 3 + [r[..., 1:]], -1)
    if c == 3:
        return np.concatenate([r, one], -1)
    return r


def line(name, a):
    px = rgba(a)
    h, w = px.shape[:2]
    flat = px.reshape(-1)
    sums = [int(flat[k::4].sum()) for k in range(4)]
    hv = 0
    for v in flat.tolist():
        hv = (hv * 31 + v) % 2147483647
    return f"{name} {w}x{h} | {sums[0]} {sums[1]} {sums[2]} {sums[3]} | {hv}"


def main():
    for name in sys.argv[1:]:
        data = open(f"tests/data/jxl/{name}.jxl", "rb").read()
        a = ic.jpegxl_decode(data)
        frames = list(a) if name.startswith("anim") else [a]
        for k, fr in enumerate(frames):
            print(line(name if len(frames) == 1 else f"{name}#{k}", fr))


if __name__ == "__main__":
    main()
