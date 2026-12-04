"""The expected output of tests/cases/std_avif_decode: each AVIF file of tests/cases/std_avif_decode.ail decoded
to 8-bit RGBA by libavif's avifdec (argument 1), then the per-channel sums and the hash (h * 31 + v) mod 2147483647
over the RGBA bytes, as the test prints them. Usage: rgba_golden.py AVIFDEC DIR."""
import os
import re
import subprocess
import sys
import tempfile

from PIL import Image

avifdec, folder = sys.argv[1], sys.argv[2]
case = open(os.path.join(os.path.dirname(__file__), "../../tests/cases/std_avif_decode.ail")).read()
names = re.findall(r'^        "([a-z0-9_]+)",$', case, re.M)
with tempfile.TemporaryDirectory() as tmp:
    for name in names:
        png = os.path.join(tmp, name + ".png")
        subprocess.run([avifdec, "-d", "8", os.path.join(folder, name + ".avif"), png], check=True, capture_output=True)
        im = Image.open(png).convert("RGBA")
        data = im.tobytes()
        sums = [sum(data[c::4]) for c in range(4)]
        h = 0
        for v in data:
            h = (h * 31 + v) % 2147483647
        print(f"{name} {im.width}x{im.height} | {sums[0]} {sums[1]} {sums[2]} {sums[3]} | {h}")
print("missing: NotAvif: the data has no ftyp box naming avif or avis")
