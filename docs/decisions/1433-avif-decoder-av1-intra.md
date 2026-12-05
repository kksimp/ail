# 1433. An AV1 intra-frame decoder for `std.image.avif`, tables from the AV1 specification

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, ADR 0076; the table licence under Kaleb's delegation to the coordinator)
- **Topic:** Standard library, images
- **Spec rules:** std.avif.6 to std.avif.12 (std.avif.6 with slice 2, std.avif.7 with slice 3, std.avif.8 and std.avif.9 with slices 4 to 6; std.avif.10 to std.avif.12 with slice 7)
- **Issues:** ail#1759; extends ADR 1408

## Context

ADR 1408 landed the AVIF container reader and kept the pixel decoder open. An AVIF image is one AV1 intra frame, so the decoder is an AV1 intra decoder: sequence and frame headers, the range decoder, the block syntax with about 100 adaptive distributions, all intra prediction modes (directional, smooth, Paeth, CfL, palette, filter intra), the inverse transforms from 4 to 64 points, dequantisation, the loop filter, CDEF and loop restoration, then the HEIF item graph (alpha, grids, rotation).

The decoder needs about 134,000 numbers: the default probability tables, scan orders, filters and quantiser tables. They exist in one public place, the AV1 specification.

## Decision

- **Write the decoder in AIL from the specification's text,** in `std/image/av1.ail`, behind `avif.decode`. No libaom or dav1d code is read or copied.
- **Take the tables from the specification by script.** `tools/avif/gen_tables.py` reads the published HTML and writes `std/image/av1tab.ail`, so the tables are reproducible and never edited by hand. It checks the shape of every table and that every default CDF is non-decreasing and ends `32768, 0`. 62 of the large tables were also compared byte for byte with the data inside libaom, dav1d, SVT-AV1 and rav1e (an extraction check; none of that is a source). Tables that name constants (`BLOCK_8X8`, `TX_16X16`, ...) are written by hand in the decoder.
- **Licence.** The Alliance for Open Media publishes the AV1 specification royalty-free, with a patent licence for implementers and a BSD 2-Clause Clear licence on the specification and its code. The tables are data of the format; NOTICE records the source and terms. Decided by the coordinator under Kaleb's delegation, 2026-12-01.
- **Order of work, each verified against libavif through Pillow and ffmpeg:** (1) tables and generator (this change); (2) OBU, sequence and frame headers; (3) range decoder and CDF adaptation; (4) partition and intra block syntax, coefficients; (5) intra prediction and inverse transforms: first image decoded at 8-bit 4:2:0, quantiser-only, filters off; (6) loop filter, CDEF, loop restoration; (7) 10-bit, 4:4:4, monochrome, alpha, grids; (8) film grain and superres if images need them.

## Rejected alternatives

- **Embedding libaom or dav1d:** against ADR 0009 and the no-external-code rule for the standard library.
- **Typing the tables from memory:** about 134,000 values; one wrong digit decodes as noise.
- **Skipping AV1 and decoding AVIF through a system library:** the standard library has no foreign dependencies (ADR 0010 spirit); browsers must work on a bare machine.
- **JPEG XL first:** larger than AV1 intra and less served by CDNs.

## Progress

- 2026-12-03: slices 4 and 5 together (`std.image.av1dec`, `std.image.av1tx`): the block syntax and the reconstruction before the loop filters. They landed as one change because the block syntax has no checkable output of its own beyond the `exit_symbol` padding check; the pictures are compared sample for sample with dav1d and libaom. Palette and intra block copy (screen content tools) are reported as `Unsupported` and move to slice 7.
- 2026-12-03: slice 6 in the same change: the loop filter, CDEF and loop restoration (Wiener and self-guided), in `std.image.av1dec` because they read its per-block state. Nine more streams with the filters on match dav1d and libaom sample for sample.
- 2026-12-03: palette blocks (5.11.46, 5.11.49, 7.11.4) in the same change, checked on four testsrc2 streams. Intra block copy stays `Unsupported`: it needs the inter prediction path (motion vector stack, variable transform sizes, inter transform types), and libaom uses it only for screen content at its slowest speeds; photographs and the default AVIF encoder settings do not produce it.
- 2026-12-03: slice 7, `avif.decode`: the HEIF item graph (`iinf`, `iloc`, `idat`, `prem`), grids, alpha, and YUV to RGBA. The conversion follows libavif's reference conversion (single precision, the 9:3:3:1 chroma filter, its order of operations), so the output can be compared pixel for pixel with `avifdec`; libavif's libyuv path rounds differently by up to 2, which is why the expected output comes from a libavif built without libyuv (`tools/avif/rgba_fixtures.sh`). Rejected: converting in double precision (a few pixels in 10,000 off by one from libavif), and matching libyuv's integer tables (an implementation detail of one library, not of the format). YCgCo, the constant-luminance and ICtCp matrices stay `Unsupported` as in libavif 1.1; `irot`, `imir` and `clap` are not applied, as `jpeg.decode` leaves EXIF orientation to `decode_upright`.
- 2026-12-03: speed, with the output unchanged sample for sample: CDEF skips blocks with both strengths zero and reads its taps at offsets fixed per block, the symbol reader reads bits a byte at a time and `read_bool` needs no throwaway distribution, the coefficient contexts read a level buffer padded with zero rows and columns instead of checking bounds, the DCT uses full-circle cosine and sine tables and a fixed input permutation, and the 2D transform skips zero rows and DC-only blocks. A 1920x1080 4:4:4 photograph decodes in about 0.7 s on one cloud core (1.9 s before; 26.6 to 8.4 billion instructions). Rejected for now: SIMD lanes for CDEF and the transforms (the next step, once the per-pixel code is settled).
- 2026-12-03: CDEF of 8-wide blocks on `std.lane` (`I32x8` rows, std.lane.18 and std.lane.19, ADR 1490): the block and its two-sample border are copied into a `List[i32]`, each row is filtered eight samples at a time with the constraint written as `clamp(d, -t, t)`, and the output is unchanged. CDEF fell from 2.4 to 0.75 billion instructions on the 1080p photograph (0.66 s in all). 4-wide chroma blocks and blocks at the frame edge keep the scalar path.
- 2026-12-03: the column pass of the inverse DCT runs eight columns at a time on `I32x8` lanes (`Tx.idct_lanes`, the same butterflies). Column values are at most 18 bits by the conformance requirement of 7.13.3, so every product and sum fits 32 bits; ADST, identity and lossless columns keep the scalar path. The 1080p photograph decodes in about 0.58 s (6.1 billion instructions), output unchanged.
- 2026-12-04: CDEF of 4-wide chroma blocks on lanes too: five copies of the block, each shifted by one tap column, put two rows of four side by side, so one `I32x8` covers two rows. Found by a 1080p 4:2:0 test: with 128x128 superblocks the CDEF index table had no room for the superblock row below the last one, which 5.11.56 clears; the table has one more row and column, and `dec_fsb128e` (160x144) covers it.
- 2026-12-04: The row pass of the inverse transforms on lanes too, and the ADST and identity transforms in both passes: eight rows or columns at a time in `I32x8`, the ADST's input and output permutations and sign flips applied as the block is gathered and scattered. Lanes are used only where the intermediate values fit in 32 bits for every input the clamp allows (ADST4 sums up to 18,556 times its input, so its range must be at most 16 bits; the others at most 18).
- 2026-12-04: Intra block copy. A block that uses it is an inter block predicting from the frame being decoded: the motion vector stack of 7.10.2 (in an intra frame only other block copy blocks are candidates, and vectors are whole samples), `assign_mv` and `read_mv`, the transform split tree and the inter transform types for its residual, and the block inter prediction of 7.11.3 with the bilinear filter (half-sample phases occur in subsampled chroma). The loop filters are off in such frames, as the specification requires. libaom uses it only at `cpu-used` 1 or below on screen content, so its five test streams repeat a 16x16 noise tile; a lossless one also matched but is left out for size (14 KB).

## Amendment 2026-12-04: the rest of AV1 intra, and the HEIF transforms

Issue #1759 asked for every AVIF still image. This amendment removes the remaining `Unsupported` cases of the decoder and adds `avif.decode_upright` (std.avif.13).

- **4:2:2.** The block syntax and prediction already followed `subsampling_x` and `subsampling_y` separately; CDEF's 4-wide path held only 4x4 chroma blocks, and 4:2:2 chroma blocks are 4x8, so its shifted copies are now twelve rows of four. The colour conversion upsamples 4:2:2 chroma across rows only, as libavif does.
- **Film grain (7.18.3)** on the output picture: the grain parameters of 5.9.30 are kept in `Frame.grain` instead of skipped. 64 streams from libaom's 16 grain parameter sets in four formats matched dav1d and libaom during development; seven are kept as fixtures.
- **Superres (7.16).** The frame is decoded at its coded width; after CDEF, the deblocked and the deringed frames are upscaled into a wider buffer, and loop restoration (whose units are counted in upscaled samples, 5.11.57) runs on them. FFmpeg cannot ask libaom for superres, so its fixtures come from `aomenc` (libaom v3.9.1, built by the fixture scripts).
- **Several tile group OBUs.** `av1.parse` collects every tile group of the picture (`Stream.groups`) and the decoder takes their tiles in order.
- **Colour.** YCgCo (matrix 8, full range; limited range stays `Unsupported` as in libavif) and the chromaticity-derived non-constant luminance matrix (12, KR and KB from the colour primaries of the `nclx` box or the sequence header). The constant-luminance matrices and ICtCp stay `Unsupported`; libavif does not convert them either, so there is no reference to test against.
- **`avif.decode_upright`** applies `clap`, `irot` and `imir` in that order, as `jpeg.decode_upright` applies EXIF orientation; `avif.decode` still leaves them. The reference is libheif's `heif-convert` (libavif's `avifdec` does not apply them), on lossless 4:4:4 files so that only the geometry is compared.
- Still `Unsupported`: a frame that loads saved probabilities (`primary_ref_frame`, impossible in an intra frame), inter frames (image sequences give their first picture through the primary item only), item construction method 2. JPEG XL is a separate decoder and a separate issue.

Rejected: applying the transforms in `avif.decode` (it would change the output of an existing function and differ from `jpeg.decode`); taking 4:2:2 and grain tests from Pillow (its libavif uses libyuv, which rounds differently).
