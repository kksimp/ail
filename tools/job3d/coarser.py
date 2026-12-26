#!/usr/bin/env python3
"""Compares the pictures of tools/job3d/coarser.ail (needs Pillow and numpy).

    python3 tools/job3d/coarser.py [FOLDER]

For each size and clip: how far the outline is off the near model's, in pixels
of the size drawn (mean, and the distance 95 in 100 of its points stay under),
and the mean color difference where both have the figure, out of 255. Writes
coarser-sheet.png: near, hand, count, size, large and at the true size.
"""
import glob
import os
import re
import sys

import numpy as np
from PIL import Image

LARGE = 8


def outline(mask):
    inner = mask.copy()
    inner[1:-1, 1:-1] = mask[1:-1, 1:-1] & mask[:-2, 1:-1] & mask[2:, 1:-1] & mask[1:-1, :-2] & mask[1:-1, 2:]
    return np.argwhere(mask & ~inner).astype(np.float32)


def nearest(a, b):
    return np.concatenate([np.sqrt(((p[:, None] - b[None]) ** 2).sum(-1).min(1)) for p in np.array_split(a, len(a) // 500 + 1)])


def shrunk(picture, mask):
    n = LARGE
    h, w = mask.shape[0] // n, mask.shape[1] // n
    ground = np.where(mask[..., None], picture, 160)
    return ground[:h * n, :w * n].reshape(h, n, w, n, 3).mean((1, 3))


os.chdir(sys.argv[1] if len(sys.argv) > 1 else ".")
rows = []
for path in sorted(glob.glob("coarser-*-near.png"), key=lambda p: (-int(p.split("-")[1]), p)):
    size, clip = re.match(r"coarser-(\d+)-(.+)-near", path).groups()
    row, first = [], None
    for which in ("near", "hand", "count", "size"):
        picture = np.asarray(Image.open(f"coarser-{size}-{clip}-{which}.png").convert("RGB")).astype(np.float32)
        mask = ~((picture[..., 0] > 240) & (picture[..., 1] < 15) & (picture[..., 2] > 240))
        small = shrunk(picture, mask)
        cover = shrunk(np.repeat(mask[..., None], 3, 2) * 1.0, np.ones_like(mask))[..., 0]
        if first is None:
            first = (outline(mask), small, cover)
        else:
            edge = outline(mask)
            far = np.concatenate([nearest(edge, first[0]), nearest(first[0], edge)]) / LARGE
            both = (cover > 0.99) & (first[2] > 0.99)
            color = np.abs(small - first[1]).mean(-1)[both].mean()
            print(f"{size:>4} px {clip:6} {which:5} outline {far.mean():.2f} mean, {np.percentile(far, 95):.2f} at 95 in 100; color {color:.1f}")
        true = Image.fromarray(small.round().astype(np.uint8))
        row += [true.resize((480, 480), Image.NEAREST), true]
    rows.append(row)
wide = 4 * 480 + sum(i.width for i in rows[0][1::2])
sheet = Image.new("RGB", (wide, 480 * len(rows)), (160, 160, 160))
for y, row in enumerate(rows):
    x = 0
    for picture in row:
        sheet.paste(picture, (x, y * 480))
        x += picture.width
sheet.save("coarser-sheet.png")
