#!/usr/bin/env python3
"""Tells two frames apart pixel by pixel: the files `AIL_3D_KEEP=FILE` makes
`world.ail` write, four bytes a pixel.

    python3 tools/job3d/apart.py A.raw B.raw WIDTH HEIGHT

Prints how many pixels differ, by how much at most, how many by more than 2 of
255, and where they are: the box around them and the count in each of 8 by 8
parts of the frame."""

import sys


def main():
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    a = open(sys.argv[1], "rb").read()
    b = open(sys.argv[2], "rb").read()
    w, h = int(sys.argv[3]), int(sys.argv[4])
    if len(a) != w * h * 4 or len(b) != w * h * 4:
        sys.exit(f"apart: expected {w * h * 4} bytes, got {len(a)} and {len(b)}")
    differ = most = far = 0
    left, top, right, bottom = w, h, -1, -1
    parts = [[0] * 8 for _ in range(8)]
    steps = {}
    for y in range(h):
        row = y * w * 4
        if a[row : row + w * 4] == b[row : row + w * 4]:
            continue
        for x in range(w):
            at = row + x * 4
            if a[at : at + 4] == b[at : at + 4]:
                continue
            step = max(abs(a[at + k] - b[at + k]) for k in range(4))
            differ += 1
            most = max(most, step)
            far += step > 2
            steps[step] = steps.get(step, 0) + 1
            left, right = min(left, x), max(right, x)
            top, bottom = min(top, y), max(bottom, y)
            parts[y * 8 // h][x * 8 // w] += 1
    print(f"{differ} of {w * h} pixels differ, by at most {most} of 255; {far} by more than 2")
    if differ:
        print(f"inside x {left}..{right}, y {top}..{bottom}")
        print("pixels by largest step: " + ", ".join(f"{k}: {steps[k]}" for k in sorted(steps)[:12]))
        for line in parts:
            print(" ".join(f"{n:7d}" for n in line))


if __name__ == "__main__":
    main()
