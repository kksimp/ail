# 1629. `jpeg.encode`: a baseline JPEG writer

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076); number to be given by the integrator
- **Topic:** 17 — Standard library; images
- **Spec rules:** `std.jpeg.1`, `std.jpeg.8` ([std-jpeg.md](../spec/std-jpeg.md))
- **Extends:** [ADR 1301](1301-std-image-jpeg.md)

## Context

`std.image.jpeg` reads JPEG but cannot write it. The Lyric Studio port to AIL (kksimp/music)
saves album covers as JPEG, which distributors such as Amuse require, and turns a PNG the user
picks into one. Without a writer the app must call an outside tool.

## Decision

1. `encode(img image.Image, quality int = 90) bytes ! JpegError` writes baseline JFIF: APP0,
   two DQT tables, SOF0 with Y 2x2 and Cb, Cr 1x1 (4:2:0), the Annex K.3 Huffman tables, a
   restart interval (DRI) of one MCU row, one interleaved scan, EOI.
2. The Annex K.1 tables are scaled by `quality` exactly as libjpeg scales them, so a quality
   means what it means in `cjpeg` and Pillow. At 90 the error on test images equals Pillow's
   at 90 with 4:2:0.
3. The forward DCT is the Arai-Agui-Nakajima flow in floating point (libjpeg's `jfdctflt`),
   with its output scale folded into the quantization divisors; values round half up after
   quantization. Color conversion is 16-bit fixed point (libjpeg's `jccolor`). Alpha is
   dropped; a side over 65535 fails with `Unsupported`.
4. Each MCU row is its own restart interval, so the rows are encoded by a `par for` on all
   cores and joined in order with RST0 to RST7 between them. The output does not depend on
   the number of cores. The cost is two bytes per row and a byte of padding at most.

## Speed (amended 2026-12-19)

Kaleb's bar for the Lyric Studio port is "identical or better" than the Swift and Python
app, which saves with Pillow (libjpeg-turbo, SIMD, one core). Best of 10, quality 90,
4-core cloud Linux x86-64:

| Image | First writer | This writer | Pillow 13 |
|---|---|---|---|
| 3000x3000 gradient and XOR pattern | 238 ms | 15-18 ms | 19 ms |
| 3000x3000 smooth color with noise | - | 28 ms | 26 ms |
| 1024x1024 smooth color with noise | - | 3.2 ms | 2.9 ms |

On one core the writer takes 3 to 4 times Pillow's time: the work is scalar, bounds-checked
code. Mean squared error stays within 1% of Pillow's at the same quality on every size tried
(1x1 to 3000x3000, odd sides included), and Pillow and `decode` read the files identically.

## Rejected alternatives

- **4:4:4 by default.** Larger files for little visible gain on photographs; libjpeg, Pillow
  and Photoshop's defaults use 4:2:0. A `subsampling` option can come when an app needs it.
- **Optimized (two-pass) Huffman tables or progressive output.** A few percent smaller at
  double the work; no app needs it yet.
- **The exact separable float DCT.** The first version; over ten times the multiplies of AAN for
  no visible difference.
- **An integer (islow) forward DCT.** No faster than float AAN here, and longer.
- **Tasks (`spawn` into a `TaskGroup`) for the rows.** `par for` already splits the rows
  over the pool and sizes the work. The comprehension form `[f(x) par for x in xs]` did not
  run on the pool natively when measured, so the loop pushes into a list instead.
- **Restart markers only every few rows.** Fewer bytes, but the stripe count would then
  depend on the core count or the image size; one row per interval keeps it simple.
- **Compositing alpha over white.** A caller can do that with `std.image.ops`; silently
  changing colors would surprise.

## Consequences

Covers and thumbnails are written without outside tools. Outputs are not byte-identical to
libjpeg's (different DCT and rounding), only of the same quality.
