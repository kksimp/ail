# 1546. A JPEG XL decoder for `std.image`, written from the format description

- **Status:** Accepted
- **Date:** 2026-12-07
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library, images
- **Spec rules:** std.jxl.1 to std.jxl.10 (std.jxl.10 reserved for lossless JPEG recompression)
- **Issues:** ail#2312 (split from ail#1759)
- **Amended by:** [1557](1557-jxl-oxide-may-be-ported.md) (jxl-oxide may be read and ported; libjxl stays the oracle)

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
  animations); (2) VarDCT and the XYB colour space with patches, 2x upsampling and alpha (std.jxl.8); (3) splines,
  noise, 4x and 8x upsampling, LF frames, progressive passes, custom dequant matrices; (4) lossless JPEG recompression
  (`jbrd`), std.jxl.10. Done on 2026-12-07 for pixels: a recompressed JPEG's YCbCr frame decodes (std.jxl.10), tested
  on JPEGs from libjpeg-turbo that libjxl transcoded (`tools/jxl/jpeg_fixtures.py`, within 1 of libjxl's decode). The
  chroma upsampling filter, the padded block grid and the absent X/B scales were settled by black-box comparison. Giving
  back the original JPEG bytes from `jbrd` is left for later.
- **Colour encodings (2026-12-07).** XYB decodes to linear sRGB; an image tagged with other enum primaries, white point
  or transfer is converted to them (XYZ, Bradford adaptation, the transfer's own curve), as libjxl's decoder does by
  default, so the output is in the image's own colour space like the other decoders. An XYB image described by an ICC
  profile comes out in linear sRGB, which is what libjxl's decoder gives with no colour management (applying the
  profile needs a colour management module). PQ stays `Unsupported`: it was tried, and libjxl's output
  fits linear 1.0 = 255 nits whatever the intensity target, but differs by up to 13 levels near black on saturated
  colours: there a channel is the small difference of large terms, and libjxl's 32-bit rounding, which PQ's steep
  slope near black magnifies, decides the level. It is not yet matched (rechecked 2026-12-07 against libjxl's float
  output: up to 4 levels on 32-bit input, 13 on 8-bit). HLG decodes (2026-12-07): fitted against
  libjxl's float output on files written at intensity targets 300 to 4000 nits, libjxl takes linear 1.0 as 255 nits,
  scales it to the target as the display peak, and applies the BT.2100 inverse OOTF with the extended gamma
  `1.2 * 1.111^log2(target / 1000)` before the HLG curve (within 1 level on 10 files, BT.2100, sRGB and P3
  primaries). Rejected: the plain `1.2 + 0.42 log10` gamma (off by 2 levels on average at 300 and 4000 nits).
- **Blend modes 3 and 4 (2026-12-07).** Alpha-weighted add and multiply, settled against libjxl's decode of
  two-frame animations (`tools/jxl/blend_fixtures.py`): alpha-weighted add leaves the canvas alpha as it was (adding
  the frame's alpha times itself, or the alpha alone, was off by up to 255). The blending info of a multiply frame
  with extra channels carries the clamp bit but no alpha channel; reading neither misparsed such frames (reported as
  a restoration filter on a modular frame or a truncated header), reading both failed the same way.
  Known gap: frames are composed from 8-bit samples, while libjxl blends the decoded floating-point samples. On
  lossy frames whose samples go outside 0 to 1, alpha-weighted add and multiply can therefore differ by up to about
  25 levels (seen on random-noise layers in a sweep). Replace, add and blend matched on 40 random lossy and lossless
  animations. Closing the gap means composing in floating point.
- **Extra channels upsampled apart (2026-12-07).** libjxl's extra-channel resampling codes alpha at 1 / (its factor
  / the frame's) of the frame's size, as a modular channel with that shift. It is upsampled from there by its own
  factor with the frame's weights. Within 1 on 3 fixtures and 14 sweep files.
  libjxl also adds patches to frames it upsamples by itself at high distances. They go on before upsampling, at the
  coded size. Adding them after upsampling, at full size, was off by up to 70 levels. Within 1 on 2 fixtures and 5
  sweep files.
- **No LF smoothing after an LF frame (2026-12-07).** A frame whose LF comes from an LF frame skips adaptive LF
  smoothing in libjxl's decoder. Smoothing it was off by up to 18 levels at distances of 3 and more, which a random
  sweep of encoder options found. The distance-1 fixtures had hidden it.
- **Filters and upsampling on lossy modular frames (2026-12-07).** libjxl upsamples XYB modular frames 2x at
  high distances and applies Gaborish and the edge-preserving filter to them when asked. They decode as VarDCT frames
  do, with every block of the filter given the header's modular sigma. This was the first guess, and it matched
  libjxl within 1 on 11 files from a random sweep of its encoder options and 5 fixtures.
- **Progressive (2026-12-07).** HF passes and LF frames decode. imagecodecs does not expose libjxl's progressive
  options, so `tools/jxl/libjxl_enc.py` calls libjxl's documented encoder API through ctypes to write those test files
  (`tools/jxl/progressive_fixtures.py`); the library stays the oracle. That an LF frame's B is taken relative to Y
  before chroma from luma, and that mode-6 dequant bands scale the first band by 64, were settled against its decode.
- **4x and 8x upsampling (2026-12-07).** The public description gives the 2x weights but not the 55 and 210 default
  weights of 4x and 8x. They were measured black-box: 16-bit frames coded at 1/4 and 1/8 size were decoded by libjxl
  and the weights fitted to its output by least squares, which recovers the known 2x weights and fits 4x and 8x to
  about 1e-6, far below one level at 16 bits. Weights given in the header are read and used. Files with the default
  and custom weights, alpha and a modular frame (`tools/jxl/ups_fixtures.py`) decode within 1 level of libjxl.
- **Encoder sweep (2026-12-07).** About 450 files from libjxl's own settings (efforts 1 to 10, several distances,
  grey, alpha, text, lossy modular) were decoded and compared. It found lossless text and screenshots, for which libjxl
  writes patches at every effort, and lossy modular files, whose MA tree leaf multipliers were wrongly refused. Both
  now decode: patches on integer samples replace or add, and an XYB modular frame is shown through the same XYB to RGB
  as VarDCT.
- **Fuzzing (2026-12-07).** `tools/jxl/fuzz.py` feeds damaged copies of the test files to the decoder. About 15,000
  cases found five traps: a hybrid-integer configuration past its bounds, a patch at a negative position, more nonzero
  coefficients than places left in a block, an extension length past 2^63 (read as negative), and a white point or
  primaries value the format does not name. Each is now an error, as libjxl rejects the same files, and they are kept
  in `tests/data/jxl/bad/` (std.jxl.3). A further 8,000 cases gave no trap and no hang.
- **Floating-point samples (2026-12-07).** Lossless images with 32-bit or 16-bit floating-point samples (HDR, EXR)
  store each sample's bits as an integer. With 32 bits these fill the whole 32-bit range, and libjxl's files decode only
  when the decoded sample, the properties and the self-correcting predictor's errors wrap as 32-bit integers (unsigned
  for the error sums); that was settled black-box on 77 files libjxl wrote at efforts 1 to 9. The wrapping runs only
  for images with 32-bit floating-point channels. The output rounds the samples, clamped to 0..1, half up to 8 bits,
  as for deep integer samples; the tests compare with libjxl's floating-point output rounded the same way
  (`tools/jxl/float_fixtures.py`). libjxl's own 8-bit output dithers, so it is not the reference.
- **Lossy output is compared within 1 level.** libjxl reconstructs in 32-bit floats with its own rounding; this decoder
  uses 64-bit floats. `tools/jxl/lossy_fixtures.py` stores libjxl's decode of each lossy test file as a lossless JPEG
  XL beside it (decoded by the modular path, itself pixel-exact against libjxl), and the test requires every sample
  within 1. Where the public description left a constant or an order open, it was settled by black-box comparison
  with libjxl's output on files whose header was rewritten to switch single filters on and off (the edge-preserving
  filter's distance scale, its passes for 2 iterations, the default of 2 iterations, chroma from luma before LF
  smoothing), never by reading libjxl. DCT4X4 blocks (rare in libjxl's output) follow the transposed layout the AFV
  corner's 4x4 DCT was shown to use; no test file contains one.
- **Speed (2026-12-07).** The pixel stages (reconstruction, Gaborish, the edge-preserving filter, XYB to RGB, RGBA
  packing) and the HF groups, when each has its own section, run on all cores with `par`; the rest is in order. XYB to
  sRGB maps linear values to codes through a table of thresholds instead of a `pow` per sample, with the same codes. A
  1600x1200 lossy photo decodes in about 0.18 s on 4 cores (1.25 s before); libjxl takes 0.03 s on 4 cores, 0.09 s on
  one. A still 8-bit image goes from XYB straight to RGBA bytes, without the integer planes the general path keeps.
  Each band of blocks reuses its scratch lists, small transforms write straight into the band, the edge-preserving
  filter mirrors each band's border itself, and the three planes are joined on their own cores. Modular
  groups with their own sections decode on all cores too, and the self-correcting predictor runs only when the MA tree
  uses it: a 1600x1200 lossless photo takes 0.42 s at effort 3 and 0.31 s at effort 7 (1.2 s and 0.87 s before);
  libjxl takes 0.2 s and 0.16 s.
- **Output.** RGBA at 8 bits like the other decoders; deeper samples are rounded half up. The ICC profile is read and
  not applied, as `png.decode` leaves `iCCP` alone.

## Rejected alternatives

- **Binding libjxl:** against ADR 0009 and the no-foreign-code rule of the standard library.
- **Waiting for a licensed copy of ISO/IEC 18181:** it costs money (escalation point 4 of ADR 0076); the tests against
  libjxl check the behaviour either way. Kaleb may decide to buy it for a later review.
- **VarDCT first:** most JPEG XL on the web is lossy, but VarDCT reuses the entropy coding and modular decoding (its LF
  image and side information are modular), so modular comes first.
