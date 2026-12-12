#!/usr/bin/env python3
"""Feeds damaged copies of the JPEG XL test files to a decoder and reports every trap or hang.

Usage: python3 tools/jxl/fuzz.py DECODER SEED [COUNT]

DECODER is a program that takes file paths and decodes each with std.image.jxl, writing
nothing it is not asked to (for example a build of a few lines that calls
`jxl.decode_animation` on each argument). Each case flips, replaces or cuts a few bytes of
a random file under tests/data/jxl/, mostly in the first 300 bytes where the headers are.
A trap, or a run over 20 s, is kept as fuzz_SEED_N.jxl. std.jxl.3 says nothing traps;
tests/data/jxl/bad/ holds the cases found so far. ADR 1546.
"""
import glob, os, random, subprocess, sys

dec, seed = sys.argv[1], int(sys.argv[2])
count = int(sys.argv[3]) if len(sys.argv) > 3 else 200
random.seed(seed)
srcs = sorted(f for f in glob.glob("tests/data/jxl/**/*.jxl", recursive=True)
              if not f.endswith(".ref.jxl") and "/bad/" not in f)
bad = 0
for i in range(count):
    src = random.choice(srcs)
    d = bytearray(open(src, "rb").read())
    for _ in range(random.choice([1, 1, 2, 4, 8])):
        p = random.randrange(min(len(d), 300)) if random.random() < 0.7 else random.randrange(len(d))
        r = random.random()
        if r < 0.6:
            d[p] ^= 1 << random.randrange(8)
        elif r < 0.8:
            d[p] = random.randrange(256)
        else:
            d = d[:max(1, p)]
    case = f"fuzz_{seed}_{i}.jxl"
    with open(case, "wb") as f:
        f.write(d)
    try:
        run = subprocess.run([dec, case], capture_output=True, text=True, timeout=20)
        failed = run.returncode != 0 or "trap" in run.stderr
        why = (run.stderr.strip().splitlines() or [""])[0]
    except subprocess.TimeoutExpired:
        failed, why = True, "over 20 s"
    for g in glob.glob(case + ".*"):
        os.remove(g)
    if failed:
        bad += 1
        print(case, "from", src, ":", why)
    else:
        os.remove(case)
print(count, "cases,", bad, "failed")
