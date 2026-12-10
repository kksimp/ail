# Standard library: `std.image.jxl`

Chapter key: `std`

> **Status:** Drafted. Written in AIL in `std/image/jxl.ail` (ADR 1546) and tested by `tests/cases/std_jxl_info.ail`,
> `tests/cases/std_jxl_decode.ail` and `tests/cases/std_jxl_lossy.ail`.

JPEG XL images (ISO/IEC 18181-1 codestream, 18181-2 container): what the image header says, and the picture as RGBA.
Every function is pure (`eff.infer.1`); the module is in scope without `use` and is named `jxl`. It reads no files:
pass it `fs.read_bytes(path)?`.

## The module

**std.jxl.1** — `jxl` provides `is_jxl`, `info`, `decode`, `decode_animation`, and the types `JxlError`, `JxlKind`,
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

**std.jxl.7** — *(experimental)* These give `Unsupported` for now. They are splines, noise, dequant matrices given by
parameters in modes 1 to 5 (DCT parameters, mode 6, and raw tables, mode 7, decode), an extra channel upsampled apart from
the colour with patches in an upsampled frame, chroma subsampling with extra channels, patches on a YCbCr frame, an XYB
image with the PQ or an unknown transfer, patch blend modes other than replace and add on floating-point samples, and a
restoration filter on a modular frame of floating-point samples. Blended frames are composited on a float canvas, as
libjxl's: samples a lossy frame gives beyond 0..1 keep their value until the frame is shown. Patches blend in floats over
the whole frame (18181-1 K.3: modes 1 to 7, the clamp flag clamping the upper layer's alpha, with no extra channel the
alpha modes acting as replace and add). An XYB image takes the header's opsin matrix, biases and quant biases. Extra
channels may be shifted (dim_shift) and upsampled apart from the colour, also in reference frames and under patches
(upsampled to the frame's size first). A modular frame that is not XYB takes Gaborish and the edge-preserving filter on
its samples as fractions of their maximum. A delta palette takes implicit entries for negative indices and every
predictor, the self-correcting one included. The tests compare with libjxl's float decode, rounded, on codestreams
tools/jxl/blackbox_fixtures.py writes or rewrites. *(ADR 1546)*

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
`g > 1`, else `F`, as libjxl's decoder gives it. A progressive frame's HF passes each add their coefficients shifted left by the
pass's shift. An LF frame (level 1 to 3, decoded at 1/8, 1/64 or 1/512 of the size, VarDCT or modular) is not shown;
its XYB samples, B taken relative to Y, are the LF of the next frame that names it, whose LF groups then carry no LF
coefficients and which skips adaptive LF smoothing. Custom dequant matrices in mode 6 give per channel distance bands (the first times 64) weighted as the
default DCT tables are. Extra channels (alpha)
decode as modular images beside the XYB planes. A grey image gives the green channel. Samples are rounded to the
image's bit depth; the tests require every sample within 1 of libjxl's decoder, since float rounding differs.
*(ADR 1546)*

**std.jxl.10** — *(experimental)* A YCbCr VarDCT frame, what a JPEG recompressed into JPEG XL holds (cjxl's default for
JPEG input), decodes to pixels. Its dequant matrices are raw tables (a modular image of 3 channels times a denominator);
the X and B quantization scales and chroma from luma do not apply when a channel is subsampled; chroma subsampling
(4:2:0, 4:2:2, 4:4:0, from the frame header's per-channel modes, the block grid rounded up to whole subsampled blocks)
has no LF smoothing, and the subsampled planes are upsampled vertically then horizontally, each new sample 3/4 of the
nearer and 1/4 of the farther source sample with the edge sample repeating. The planes are Cb, Y, Cr; RGB is the
JPEG (JFIF) matrix with 128/255 added to Y, in the image's own colour space. Every sample is within 1 of libjxl's.
Rebuilding the original JPEG file from the `jbrd` box is not provided. *(ADR 1546)*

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
