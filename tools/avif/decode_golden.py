#!/usr/bin/env python3
"""The expected output of tests/cases/av1_decode: each stream decoded by FFmpeg's dav1d and
libaom decoders (they must agree), then per plane the sample count, the sum and a rolling hash
(h = (h * 31 + sample) mod 2147483647, row-major). No AIL code is involved. The last two lines
are the exit_symbol checks of the test, from the specification's 8.2.4 (a 0x80 byte ends a
one-byte tile, a 0x40 byte does not)."""
import os
import subprocess
import sys


def decode(path, codec, pix):
    return subprocess.run(
        ["ffmpeg", "-hide_banner", "-loglevel", "error", "-c:v", codec, "-i", path,
         "-f", "rawvideo", "-pix_fmt", pix, "-"],
        check=True, capture_output=True).stdout


for path in sys.argv[1:]:
    probe = subprocess.run(
        ["ffprobe", "-v", "error", "-select_streams", "v", "-show_entries",
         "stream=width,height,pix_fmt", "-of", "csv=p=0", path],
        check=True, capture_output=True, text=True).stdout.strip().split(",")
    w, h, pix = int(probe[0]), int(probe[1]), probe[2]
    a = decode(path, "libdav1d", pix)
    b = decode(path, "libaom-av1", pix)
    if a != b:
        sys.exit(f"{path}: dav1d and libaom disagree")
    wide = "10" in pix or "12" in pix
    samples = [a[i] | (a[i + 1] << 8) for i in range(0, len(a), 2)] if wide else list(a)
    if pix.startswith("gray"):
        planes = [(w, h)]
    elif "444" in pix:
        planes = [(w, h)] * 3
    elif "422" in pix:
        planes = [(w, h)] + [((w + 1) // 2, h)] * 2
    else:
        planes = [(w, h)] + [((w + 1) // 2, (h + 1) // 2)] * 2
    parts = []
    at = 0
    for pw, ph in planes:
        n = pw * ph
        hsh = 0
        for v in samples[at:at + n]:
            hsh = (hsh * 31 + v) % 2147483647
        parts.append(f"{n} {sum(samples[at:at + n])} {hsh}")
        at += n
    name = os.path.basename(path)[:-4]
    print(f"{name} {w}x{h} | " + " | ".join(parts))
print("exit 0x80 true")
print("exit 0x40 false")
