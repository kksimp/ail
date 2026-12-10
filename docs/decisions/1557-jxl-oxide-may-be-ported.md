# 1557. JPEG XL: jxl-oxide may be read and ported; libjxl stays the oracle

- **Status:** Accepted
- **Date:** 2026-12-10
- **Decided by:** Kaleb (designer), decision card of 2026-12-10, 11:05 AM ET; licence check and details by AI (delegated, ADR 0076)
- **Topic:** Standard library, images
- **Spec rules:** std.jxl.7, std.jxl.8, std.jxl.10, std.jxl.11
- **Issues:** ail#2509 (leftovers of ail#2312)
- **Amends:** [1546](1546-jpeg-xl-decoder.md) (its "no libjxl or jxl-oxide code is read" rule)

## Context

ADR 1546 wrote `std.image.jxl` from the format's public description, with libjxl only as a black-box oracle. Four
features were left because the description is too thin to rebuild them by experiment alone: splines (K.4), noise
(K.5), the PQ transfer on XYB images, and rebuilding the original JPEG bytes from the `jbrd` box (18181-2 9.1), whose
layout of markers, Huffman tables and scan details is not publicly described at all.
[jxl-oxide](https://github.com/tirr-c/jxl-oxide) is a complete JPEG XL decoder in Rust, licensed MIT OR Apache-2.0.

## Options considered

### Option A — read and port jxl-oxide, test against libjxl (chosen)
- **Pros:** every algorithm comes from a working decoder; the licence is compatible; tests still pin the behaviour to
  libjxl, the reference.
- **Cons:** the port must be credited; jxl-oxide's own bugs could come along (the tests catch them, see below).

### Option B — keep reverse-engineering from libjxl's output only
- **Pros:** no third-party source in the tree.
- **Cons:** `jbrd` cannot be rebuilt byte for byte by trial; splines and noise would take many times the work.

### Option C — read libjxl's source
- **Pros:** the reference itself.
- **Cons:** BSD-3 with a patent grant of its own; the designer kept libjxl an oracle only.

## Decision

`std/image/jxl.ail` may port jxl-oxide's algorithms (taken under its Apache-2.0 licence, which is compatible with
AIL's Apache 2.0 with the Runtime Library Exception, ADR 0510; its MIT alternative is compatible too). Ported code is
credited in `NOTICE`. libjxl stays the oracle only: every ported feature is tested against libjxl's output
(imagecodecs or ctypes, `tools/jxl/`), never against jxl-oxide.

## What was ported (2026-12-10)

- **Splines and noise** (std.jxl.8), from jxl-oxide's `jxl-frame` and `jxl-render`: tested on 12 files that splice
  seeded splines into libjxl files or set libjxl's photon noise (`tools/jxl/feature_fixtures.py`), and on the
  conformance files `noise` and `animation_spline`; all within 1 level of libjxl's float output.
- **PQ** (std.jxl.8): libjxl's rational approximation of the PQ curve, linear 1.0 = 255 nits. Within 1 on sRGB
  primaries; on Rec.2020 and P3 primaries 0.4 to 0.8% of samples, all dark ones beside a saturated channel, differ by
  up to 19 levels, where libjxl's single precision decides the sign of a tiny difference (the same cause as ADR 1546's
  first attempt). Accepted and counted in `tests/cases/std_jxl_pq.ail`. The unknown transfer stays `Unsupported`:
  libjxl will not write it.
- **JPEG rebuild** (std.jxl.11), from jxl-oxide's `jxl-jbr` and its ICC stream decoder (`jxl-color`): byte for byte on
  16 JPEGs (`tools/jxl/jbrd_fixtures.py`), the same bytes libjxl's `jpegxl_decode_jpeg` gives. One fix to jxl-oxide:
  a scan of one component counts its blocks as libjxl does, `ceil(width * h / (8 * hmax))`; jxl-oxide used the luma
  block count, which runs past a subsampled chroma plane in progressive JPEGs. jxl-oxide also requires the frame
  flag "skip adaptive LF smoothing"; libjxl's recompressed JPEGs leave it clear and the quantized LF is used as coded,
  so it is not required.

- **Dequant modes 1 to 5** (std.jxl.8), from jxl-oxide's `jxl-vardct`: libjxl's encoder writes only default
  tables, so `tools/jxl/dequant_fixtures.py` rewrites the HF global section of libjxl files to give tables in each mode
  (on their own tables, and modes 2 to 4 on the DCT8 table, since libjxl picked no DCT4 blocks), checks that each
  rewrite changes libjxl's decode, and takes libjxl's decode as the reference: 8 files within 1. Swapping the AFV or
  DCT4x8 parameter positions puts them 34 to 134 levels off, so the tests pin the layout. This also fixed the table
  order: the bitstream gives DCT4x8 and AFV before the large DCTs, which mode-6 and mode-7 tables past the ninth had
  read in the wrong place.
- **Chroma subsampling with extra channels** (std.jxl.10): no port needed. libjxl's encoder writes a JPEG with an
  alpha channel (`JxlEncoderAddJPEGFrame`, then `JxlEncoderSetExtraChannelBuffer`), and the extra channel, coded at the
  full frame size, decoded within 1 once the `Unsupported` check was taken out (4 files, `tools/jxl/jpeg_fixtures.py
  --alpha`).

## Rejected alternatives

- Option B: `jbrd` has no public description to work from; the result could not be exact.
- Option C: the designer's 2026-12-10 card kept libjxl an oracle only.

## Consequences

- `jxl.to_jpeg` (std.jxl.11) is new; std.jxl.7 loses splines, noise and PQ.
- Splines on an upsampled frame stay `Unsupported` (no test file from libjxl's encoder).
