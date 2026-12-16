# Standard library: `std.image.jxl`

Chapter key: `std`

> **Status:** Drafted. Written in AIL in `std/image/jxl.ail` (ADRs 1546 and 1557) and tested by `tests/cases/std_jxl_info.ail`,
> `tests/cases/std_jxl_decode.ail`, `tests/cases/std_jxl_lossy.ail`, `tests/cases/std_jxl_features.ail`,
> `tests/cases/std_jxl_pq.ail` and `tests/cases/std_jxl_jbrd.ail`.

JPEG XL images (ISO/IEC 18181-1 codestream, 18181-2 container): what the image header says, and the picture as RGBA.
Every function is pure (`eff.infer.1`); the module is in scope without `use` and is named `jxl`. It reads no files:
pass it `fs.read_bytes(path)?`.

## The module

**std.jxl.1** — `jxl` provides `is_jxl`, `info`, `decode`, `decode_animation`, `to_jpeg`, and the types `JxlError`, `JxlKind`,
`Info`, `Frame` and `Animation`. `is_jxl(data bytes) bool` says whether `data` starts with a bare codestream (`FF 0A`)
or with the container's 12-byte signature box (`JXL `, 18181-2). *(ADR 1546)*

```ail tool=run,FILE expect=false rules=std.jxl.1
fn main()
    print(jxl.is_jxl(b"not jxl"))
```

**std.jxl.2** — `info(data bytes) Info ! JxlError` reads the size header and the image metadata (18181-1 A.3, A.6):
`width`, `height`, `depth` (bits per colour sample), `float` (floating-point samples), `grey` (one colour channel),
`alpha` (an extra channel of type alpha), `animated` (the metadata has an animation header), `lossy` (`xyb_encoded`:
the samples are in the XYB colour space, as VarDCT and lossy modular images are) and `orientation` (1 to 8, as Exif).
It decodes no frame. *(ADR 1546)*

**std.jxl.3** — `JxlError` has `kind` (`NotJxl`: no signature; `Truncated`: the data ends inside a header, a box or a
section; `BadStream`: a value the format forbids, such as an entropy code that does not fill its space, an ANS stream
that does not end in its final state, or a transform past the last channel; `Unsupported`: a valid file this decoder
does not handle yet, std.jxl.7) and `why`. Nothing traps. *(ADR 1546)*

**std.jxl.4** — In the container, the codestream is the body of the `jxlc` box, or the bodies of the `jxlp` boxes joined
in the order of their indices (the top bit, "last part", ignored). Box sizes are 32-bit, 64-bit with size 1, or "to the end"
with size 0. Other boxes (`Exif`, `xml `, `jumb`, `jbrd`, `brob`) are skipped. *(ADR 1546)*

## Decoding

**std.jxl.5** — *(experimental)* `decode(data bytes) image.Image ! JxlError` gives the first shown frame of the image as
RGBA at 8 bits, as `png.decode` and `webp.decode` do. Integer samples of `n` bits become `round(v * 255 / (2^n - 1))`,
halves up, clamped to 0 and 255. Floating-point samples (16 or 32 bits, as HDR and EXR pipelines write them)
become `round(v * 255)`, halves up, after clamping `v` to 0..1 (NaN gives 0). One colour channel is copied to R, G and B; alpha is the first extra channel of type
alpha, scaled the same way from its own depth, or 255. An embedded ICC profile is read and not applied: the output is the
decoded samples, and an XYB image described by one comes out in linear sRGB, as libjxl's decoder gives it with no
colour management. The orientation is not applied. *(ADR 1546)*

**std.jxl.6** — *(experimental)* Modular frames (18181-1 H) decode in full. That covers the entropy codes of annex C (prefix codes and ANS with
alias tables, hybrid integers, context maps with move-to-front, LZ77 with the special distances), MA trees with all
16 properties and the reference-channel properties, all 14 predictors including the self-correcting predictor, the
reversible colour transforms (samples, properties and the self-correcting predictor's errors are 32-bit integers
that wrap, which 32-bit floating-point samples reach), palettes (with implicit colour-cube entries and delta entries), squeeze (default and
explicit), global and per-group trees, LF groups and passes, the table of contents and its permutation, patches from a
reference frame (libjxl's choice for text and screenshots), and XYB (lossy) modular frames, shown through the same
XYB to RGB as VarDCT. The tests compare
every pixel, by channel sums and a hash, with libjxl's decoder on files libjxl wrote at efforts 1 to 9: grey, RGB, RGBA,
grey with alpha, 16-bit, palettes, several groups, a container file, an animation and text with patches. *(ADR 1546)*

**std.jxl.7** — *(experimental)* These give `Unsupported`: an extra channel upsampled apart from the colour with
patches in an upsampled frame (libjxl's decoder refuses it too), and patches, splines or noise on a YCbCr VarDCT frame
(libjxl's encoder never writes them, so no reference exists). An XYB image with an unknown transfer function comes out
linear, as jxl-oxide gives it (libjxl's decoder refuses it). Blended frames are
composited on a float canvas, as libjxl's: samples a lossy frame gives beyond 0..1 keep their value until the frame is
shown. Patches blend in floats over the whole frame (18181-1 K.3: modes 1 to 7, the clamp flag clamping the upper layer's
alpha, with no extra channel the alpha modes acting as replace and add). An XYB image takes the header's opsin matrix,
biases and quant biases. Extra channels may be shifted (dim_shift) and upsampled apart from the colour, also in reference
frames and under patches (upsampled to the frame's size first). A modular frame that is not XYB takes Gaborish, the
edge-preserving filter, splines and noise on its samples as fractions of their maximum, integer or floating point,
rounded back to samples; splines and noise draw on three planes, so a grey frame with them comes out in colour, as
libjxl gives it. Patches blend floating-point samples in every mode, the result rounded to the samples' format. A
modular YCbCr frame has Cb, Y and Cr as fractions of their maximum and gives RGB as std.jxl.10 does; a reference
frame saved before its colour transform keeps them for patches. An upsampled XYB modular frame may be a reference
frame. A delta palette takes implicit entries for negative indices and every predictor, the self-correcting one
included. The tests compare with libjxl's float decode, rounded, on codestreams tools/jxl/blackbox_fixtures.py and
tools/jxl/more_fixtures.py write or rewrite. *(ADRs 1546, 1557)*

**std.jxl.8** — *(experimental)* VarDCT frames (18181-1 I, J, K) decode. That covers the LF image and the block layout, quant field,
sharpness and chroma-from-luma maps (modular), adaptive LF smoothing, the block context map, coefficient orders with
their permutations, the 27 transforms (DCT from 2x2 to 256x256, identity, the AFV corner transforms), dequantization
with the default tables, chroma from luma, Gaborish, the edge-preserving filter at 1 to 3 passes, 2x, 4x and 8x upsampling
(K.2: the default or the header's weights, with extra channels and on modular frames; an extra channel upsampled by
more than the frame is coded that much smaller in the modular image and upsampled by its own factor; patches are
added before upsampling, in the frame's coded size),
patches from an XYB modular reference frame, and XYB to RGB through the default opsin matrix. A lossy (XYB)
modular frame takes Gaborish, the edge-preserving filter (every block with the header's sigma for modular frames),
upsampling and XYB to RGB as a VarDCT frame does. The linear sRGB this
gives is converted to the image's colour encoding: its primaries (sRGB, Display P3, Rec.2020 or custom) and white point
(D65, DCI, E or custom) through XYZ with a Bradford adaptation from D65, then its transfer (sRGB, linear, BT.709,
DCI gamma 2.6, the header's gamma, or HLG). For HLG the linear light, 1.0 being 255 nits, is scaled by
255 / the intensity target and taken through the BT.2100 inverse OOTF, `E = F * Y^((1 - g) / g)` with `Y` the
luminance of the image's primaries and `g = 1.2 * 1.111^log2(target / 1000)`; a pixel with `Y <= 0` gives 0 when
`g > 1`, else `F`, as libjxl's decoder gives it. For PQ the linear light, 1.0 being 255 nits, is scaled by
255 / 10000 and encoded with libjxl's rational approximation of the PQ curve. Splines (K.4: centripetal Catmull-Rom
curves sampled by arc length, each sample a Gaussian of the curve's colour and width, added to the XYB planes after
patches) and noise (K.5: XorShift128+ per group seeded by the frame's shown and hidden counts, the 5x5 filter, the
intensity-dependent strength from the header's 8 points, added after upsampling) are drawn as libjxl's decoder draws
them (ADR 1557). A progressive frame's HF passes each add their coefficients shifted left by the
pass's shift. An LF frame (level 1 to 3, decoded at 1/8, 1/64 or 1/512 of the size, VarDCT or modular) is not shown;
its XYB samples, B taken relative to Y, are the LF of the next frame that names it, whose LF groups then carry no LF
coefficients and which skips adaptive LF smoothing. Custom dequant matrices in mode 6 give per channel distance bands (the first times 64) weighted as the
default DCT tables are; modes 1 to 5 (Hornuss, DCT2, DCT4, DCT4x8, AFV; allowed on the six 8x8 tables only) give
their parameters (the first ones times 64) and bands in the shapes of the default tables of those transforms. The 17
tables come in libjxl's order, DCT4x8 and AFV before the large DCTs (ADR 1557). Extra channels (alpha)
decode as modular images beside the XYB planes. A grey image gives the green channel. A VarDCT frame of an image that
is not XYB (libjxl's lossy mode in the original colour space) has the colour channels as its three planes, fractions
of their maximum, with no colour transform; its X and B scales are 1, except that an all-default frame header keeps
the X scale field's default 3 (a factor 0.8), as libjxl's decoder does. A grey image coded that way keeps its three planes, as libjxl gives
it. Its LF frames are modular images of the colour channels (a grey one copied to three), as fractions of their
maximum. Samples are rounded to the
image's bit depth; the tests require every sample within 1 of libjxl's decoder, since float rounding differs.
*(ADR 1546)*

**std.jxl.10** — *(experimental)* A YCbCr VarDCT frame, what a JPEG recompressed into JPEG XL holds (cjxl's default for
JPEG input), decodes to pixels. Its dequant matrices are raw tables (a modular image of 3 channels times a denominator);
the X and B quantization scales and chroma from luma do not apply when a channel is subsampled; chroma subsampling
(4:2:0, 4:2:2, 4:4:0, from the frame header's per-channel modes, the block grid rounded up to whole subsampled blocks)
has no LF smoothing, and the subsampled planes are upsampled vertically then horizontally, each new sample 3/4 of the
nearer and 1/4 of the farther source sample with the edge sample repeating. The planes are Cb, Y, Cr; RGB is the
JPEG (JFIF) matrix with 128/255 added to Y, in the image's own colour space. An extra channel beside subsampled
chroma (libjxl's JPEG with an alpha channel) decodes at the full frame size. Every sample is within 1 of libjxl's.
std.jxl.11 rebuilds the original JPEG file. *(ADR 1546)*

**std.jxl.11** — *(experimental)* `to_jpeg(data bytes) bytes ! JxlError` gives back, byte for byte, the original JPEG
file of a JPEG recompressed into JPEG XL: libjxl's `jpegxl_decode_jpeg`, cjxl's `--lossless_jpeg` read back by
djxl. The `jbrd` box (18181-2 9.1, also inside a `brob` box) holds what the coefficients do not say: the markers in
order, the Huffman and quantization tables, the scan layout (sequential, progressive and refinement scans, restart
intervals, end-of-band runs, extra zero runs and reset points), the padding bits, and the bytes of APP markers,
comments, gaps between markers and the tail after EOI, Brotli-compressed. The frame gives the quantized LF and HF
coefficients (no dequantization or transform), with chroma from luma undone in integers as libjxl does; Exif and XMP
APP1 markers come from the `Exif` and `xml ` boxes, and ICC APP2 markers from the image's ICC profile (decoded per
18181-1 B.3, split over as many markers as the original). `BadStream` for a file with no `jbrd` box or one that does
not match its frame (an XYB image, a transform other than DCT8, an LF frame, scaled chroma from luma). *(ADR 1557)*

```ail rules=std.jxl.11
fn main()
    _ := jxl.to_jpeg(b"") else err
        print(err.kind)
        return
```

**std.jxl.9** — *(experimental)* `decode_animation(data bytes) Animation ! JxlError` gives every shown frame composed on
the canvas (`width` x `height`). A frame with a crop or a blend mode is drawn over the reference frame its `source`
names (transparent black if none was saved) with its blend mode: replace, add, alpha blend, alpha-weighted add
(each colour sample plus the frame's times the frame's alpha, the canvas alpha kept) or multiply (each sample times the
frame's), in samples from 0 to 1 rounded to 8 bits. The blending info of a multiply frame with extra channels has a
clamp flag and no alpha channel. A frame that is not last and has no duration, or saves to a slot other
than 0, is saved for later frames, and a frame is shown when it is last or has a duration. `delay_ms` is
`duration * 1000 * tps_denominator / tps_numerator`; `loops` is the header's `num_loops` (0 forever). A still image is
one frame. *(ADR 1546)*

```ail rules=std.jxl.5,std.jxl.9
fn main()
    _ := jxl.decode(b"") else err
        print(err.kind)
        return
```
