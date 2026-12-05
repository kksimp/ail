"""The expected output of tests/cases/std_avif_upright: each AVIF file of tests/cases/std_avif_upright.ail decoded
by libheif's heif-convert, which applies the clap, irot and imir transforms, then the per-channel sums and the hash
(h * 31 + v) mod 2147483647 over the RGBA bytes, as the test prints them. The files are lossless 4:4:4, so any
decoder's RGB is the same; only the transforms are under test. Usage: upright_golden.py DIR."""
import os
import re
import subprocess
import sys
import tempfile

from PIL import Image

folder = sys.argv[1]
case = open(os.path.join(os.path.dirname(__file__), "../../tests/cases/std_avif_upright.ail")).read()
names = re.findall(r'"([a-z0-9_]+)"', re.search(r"for name in \[(.*?)\]", case, re.S).group(1))
with tempfile.TemporaryDirectory() as tmp:
    for name in names:
        png = os.path.join(tmp, name + ".png")
        subprocess.run(["heif-convert", os.path.join(folder, name + ".avif"), png], check=True, capture_output=True)
        im = Image.open(png).convert("RGBA")
        data = im.tobytes()
        sums = [sum(data[c::4]) for c in range(4)]
        h = 0
        for v in data:
            h = (h * 31 + v) % 2147483647
        print(f"{name} {im.width}x{im.height} | {sums[0]} {sums[1]} {sums[2]} {sums[3]} | {h}")
