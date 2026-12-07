# Standard library: `std.image.jxl`

Chapter key: `std`

> **Status:** Drafted. Written in AIL in `std/image/jxl.ail` (ADR 1546) and tested by `tests/cases/std_jxl_info.ail`
> and `tests/cases/std_jxl_decode.ail`.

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
halves up, clamped to 0 and 255; one colour channel is copied to R, G and B; alpha is the first extra channel of type
alpha, scaled the same way from its own depth, or 255. An embedded ICC profile is read and not applied: the output is the
decoded samples. The orientation is not applied. *(ADR 1546)*

**std.jxl.6** — *(experimental)* Modular frames (18181-1 H): the entropy codes of annex C (prefix codes and ANS with
alias tables, hybrid integers, context maps with move-to-front, LZ77 with the special distances), MA trees with all
16 properties and the reference-channel properties, all 14 predictors including the self-correcting predictor, the
reversible colour transforms, palettes (with implicit colour-cube entries and delta entries), squeeze (default and
explicit), global and per-group trees, LF groups and passes, the table of contents and its permutation. The tests compare
every pixel, by channel sums and a hash, with libjxl's decoder on files libjxl wrote at efforts 1 to 9: grey, RGB, RGBA,
grey with alpha, 16-bit, palettes, several groups, a container file and an animation. *(ADR 1546)*

**std.jxl.7** — *(experimental)* `Unsupported` for now: VarDCT frames, the XYB colour space (lossy modular), patches,
splines, noise, upsampled frames and extra channels, LF frames, floating-point samples, blend modes other than replace,
add and blend, and a delta palette entry with a negative index or the self-correcting predictor. *(ADR 1546)*

**std.jxl.9** — *(experimental)* `decode_animation(data bytes) Animation ! JxlError` gives every shown frame composed on
the canvas (`width` x `height`): a frame with a crop or a blend mode is drawn over the reference frame its `source`
names (transparent black if none was saved), a frame that is not last and has no duration, or saves to a slot other
than 0, is saved for later frames, and a frame is shown when it is last or has a duration. `delay_ms` is
`duration * 1000 * tps_denominator / tps_numerator`; `loops` is the header's `num_loops` (0 forever). A still image is
one frame. *(ADR 1546)*

```ail rules=std.jxl.5,std.jxl.9
fn main()
    _ := jxl.decode(b"") else err
        print(err.kind)
        return
```
