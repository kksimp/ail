# 1546. A JPEG XL decoder for `std.image`, written from the format description

- **Status:** Accepted
- **Date:** 2026-12-07
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library, images
- **Spec rules:** std.jxl.1 to std.jxl.10 (std.jxl.8 and std.jxl.10 reserved for VarDCT and lossless JPEG recompression)
- **Issues:** ail#2312 (split from ail#1759)

## Context

Issue #2312 asks for `jxl.decode` and `jxl.info` beside `png`, `jpeg`, `webp` and `avif`: the codestream and the
ISOBMFF container, VarDCT and modular modes, 8 to 16 bits, alpha, animation and lossless JPEG recompression. JPEG XL
is larger than AV1 intra: two entropy coders, MA trees, a self-correcting predictor, VarDCT with many transform sizes,
patches, splines, noise and the XYB colour space.

## Decision

- **Write the decoder in AIL, in `std/image/jxl.ail`, from the format's description.** No libjxl or jxl-oxide code is read
  or copied. The ISO/IEC 18181 text is sold by ISO and was not available to this work; the decoder follows the format
  as it is publicly described, and every behaviour is pinned by tests against libjxl's decoder. The few constant tables
  the format needs (the prefix code of ANS log counts, the 120 LZ77 special distances, Brotli's code-length code) are
  data of the format, written out in the source.
- **libjxl is the oracle, never a source.** `tools/jxl/fixtures.py` writes the test files with libjxl (through
  `imagecodecs`) and `tools/jxl/golden.py` and `info_golden.py` take the expected output from libjxl's decoder. A
  Python prototype of the decoder was checked the same way first; it is not kept.
- **Order of work, one PR each:** (1) container, headers, entropy coding and modular frames (lossless images and
  animations), this change; (2) VarDCT and the XYB colour space (lossy images, lossy modular); (3) patches, splines,
  noise, upsampling, LF frames; (4) lossless JPEG recompression (`jbrd`), std.jxl.10.
- **Output.** RGBA at 8 bits like the other decoders; deeper samples are rounded half up. The ICC profile is read and
  not applied, as `png.decode` leaves `iCCP` alone.

## Rejected alternatives

- **Binding libjxl:** against ADR 0009 and the no-foreign-code rule of the standard library.
- **Waiting for a licensed copy of ISO/IEC 18181:** it costs money (escalation point 4 of ADR 0076); the tests against
  libjxl check the behaviour either way. Kaleb may decide to buy it for a later review.
- **VarDCT first:** most JPEG XL on the web is lossy, but VarDCT reuses the entropy coding and modular decoding (its LF
  image and side information are modular), so modular comes first.
