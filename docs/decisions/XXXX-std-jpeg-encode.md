# XXXX. `jpeg.encode`: a baseline JPEG writer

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
   two DQT tables, SOF0 with Y 2x2 and Cb, Cr 1x1 (4:2:0), the Annex K.3 Huffman tables, one
   interleaved scan, EOI.
2. The Annex K.1 tables are scaled by `quality` exactly as libjpeg scales them, so a quality
   means what it means in `cjpeg` and Pillow. At 90 the error on test images equals Pillow's
   at 90 with 4:2:0.
3. The forward DCT is the exact separable one in floating point; rounding follows the
   quantization. Alpha is dropped; a side over 65535 fails with `Unsupported`.

## Rejected alternatives

- **4:4:4 by default.** Larger files for little visible gain on photographs; libjpeg, Pillow
  and Photoshop's defaults use 4:2:0. A `subsampling` option can come when an app needs it.
- **Optimized (two-pass) Huffman tables or progressive output.** A few percent smaller at
  double the work; no app needs it yet.
- **An integer (AAN or LLM) forward DCT.** Faster, but the float DCT is shorter to read and
  already encodes 3000x3000 in about a quarter of a second natively.
- **Compositing alpha over white.** A caller can do that with `std.image.ops`; silently
  changing colors would surprise.

## Consequences

Covers and thumbnails are written without outside tools. Outputs are not byte-identical to
libjpeg's (different DCT and rounding), only of the same quality.
