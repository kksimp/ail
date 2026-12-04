# Standard library: `std.image.avif`

Chapter key: `std`

> **Status:** Drafted. Written in AIL in `std/image/avif.ail` (ADR 1408, ADR 1433) and tested by
> `tests/cases/std_avif_info.ail` and `tests/cases/std_avif_decode.ail`.

What an AVIF file says about its picture, read from the HEIF container (ISO 14496-12 boxes, ISO 23008-12), and the picture
itself as RGBA (`avif.decode`, through the AV1 intra decoder of `std.image.av1dec`). Every function is pure (`eff.infer.1`);
the module is in scope without `use` and is named `avif`. It reads no files: pass it `fs.read_bytes(path)?`.

## The module

**std.avif.1** — `avif` provides `info`, `is_avif`, `decode`, and the types `AvifError`, `AvifKind` and `Info`. `is_avif(data bytes) bool`
says whether `data` starts with an `ftyp` box whose major or compatible brands include `avif` or `avis`. *(ADR 1408)*

**std.avif.2** — `info(data bytes) Info ! AvifError` gives, for the primary item (`pitm`): `width` and `height` from its
`ispe` property, `depth` (8, 10 or 12) and `chroma` (`"4:0:0"`, `"4:2:0"`, `"4:2:2"` or `"4:4:4"`) from its `av1C` property,
`alpha` (an auxiliary image linked by an `auxl` reference whose `auxC` type names alpha) and `animated` (the brands include
`avis`; the size is the first image's). *(ADR 1408)*

```ail tool=run,FILE expect=false rules=std.avif.1,std.avif.2
fn main()
    print(avif.is_avif(b"not avif"))
```

**std.avif.3** — The boxes are read as ISO 14496-12 gives them: 32-bit sizes, 64-bit `largesize` below 4 GiB, a size of 0 for
"to the end", and versions 0 and 1 of `pitm`, `iref` and `ipma` (16- and 32-bit item ids, 7- and 15-bit property indices).
A derived image (a grid) has no `av1C` of its own; it takes the one of its first `dimg` input. *(ADR 1408)*

**std.avif.4** — `info` reads the container only. It does not check that the AV1 data decodes. Properties it does not use
(`colr`, `irot`, `clap`, `pasp`) are skipped. *(ADR 1408)*

**std.avif.5** — `AvifError` has `kind` (`NotAvif`: no `ftyp` box naming `avif` or `avis`; `Truncated`: the data ends inside
a box; `BadBox`: a box shorter than its header; `Unsupported`: a box of 4 GiB or more; `BadImage`: a required box or
property is missing, or the size is not positive) and `why`. Nothing traps. *(ADR 1408)*

## The AV1 bitstream: `std.image.av1`

**std.avif.6** — *(experimental, internal)* `av1.parse(data bytes) Stream ! Av1Error` reads a low-overhead AV1 stream (OBUs with
size fields, as an AVIF item holds them) up to the first picture: the sequence header (`Seq`), the header of the first intra frame
(`Frame`: a key frame or an intra-only frame, from a `frame` OBU or a frame header OBU) and where its tile group lies in `data`
(`tile_off`, `tile_len`). Written from the AV1 specification (5.3 OBUs, 5.5 sequence header, 5.9 frame header). `Av1Error` has `kind`
(`Truncated`: the data ends inside an OBU or a header; `BadStream`: the forbidden bit is set, a frame comes before the sequence header,
or there is no frame or tile data; `Unsupported`: an inter frame, `show_existing_frame`, a reserved profile) and `why`. It does not
trap. It is the first part of the decoder of ADR 1433 and gives no pixels yet. The tests compare every header field with FFmpeg's
`trace_headers` on nine streams written by libaom (4:2:0, 4:4:4, monochrome, 10-bit, tiles, lossless, quantiser matrices, a full
sequence header). *(ADR 1433)*

```ail rules=std.avif.6
fn main()
    _ := av1.parse(b"") else err
        print(err.kind)
        return
```

**std.avif.7** — *(experimental, internal)* The symbol decoder of the AV1 specification (8.2): `av1.symbols(data, off, size, update) Symbols`
starts it on the `size` bytes at byte `off` of `data` (`init_symbol`; `update` is `not disable_cdf_update`), `s.symbol(mut cdf, at, n)`
reads one of `n` symbols with the distribution held in `cdf[at..=at + n]` (`n + 1` entries as the spec's default tables have them, the last
counting the decodes) and adapts it unless `update` is false, `s.bool()` reads one bit at probability one half and `s.literal(n)` reads `n`
bits, most significant first. Bits past the end of the data read as zero, as the specification says. The tests decode 3,000 symbols from
four default distributions, in both modes, from streams written by an encoder derived from the specification's decoding process
(`tools/avif/symbol_fixtures.py`). *(ADR 1433)*

```ail tool=run,FILE expect=89 rules=std.avif.7
fn main()
    mut s := av1.symbols(b"\x5a\x1c\xcf", 0, 3, true)
    print(s.literal(8))
```

**std.avif.8** — *(experimental, internal)* `av1dec.decode(data bytes) Picture ! Av1Error` decodes the first picture of a
low-overhead AV1 stream: the tiles of its tile group (5.11: partitions, intra mode info, segment ids, delta q and delta lf,
CDEF indices, loop restoration units, transform sizes and types, coefficients), intra prediction (7.11.2: DC, directional with
the edge filter and upsampling, smooth, Paeth, filter intra, chroma from luma, palette), intra block copy (5.11.26: the motion
vector stack of 7.10.2, the transform split tree, the inter transform types, and the bilinear block copy of 7.11.3 from the frame
being decoded), dequantisation with quantiser matrices and the
inverse transforms (7.12, 7.13), then the loop filter (7.14), CDEF (7.15) and loop restoration (7.17: Wiener and
self-guided, by stripes). `Picture` has `width`, `height`, `bit_depth`, `mono`, `sub_x`, `sub_y`, and `planes` (Y, then U
and V unless monochrome), plane `i` being `pw[i]` by `ph[i]` samples, row-major: the decoded frame before film grain. Every tile must end as `exit_symbol` (8.2.4) requires: one bit then zeros,
at most 14 bits of padding; `av1.Symbols.exit_ok()` checks it and a tile that fails is `BadStream`. `Unsupported`: film grain, superres, 4:2:2, a frame split over several tile group OBUs, a frame that loads saved probabilities.
The tests compare every sample, by per-plane sums and hashes, with FFmpeg's dav1d and libaom decoders on 31 libaom streams:
twelve encoded with the loop filters off (4:2:0, 4:4:4, monochrome, 10-bit, odd size, 2x2 tiles, lossless, quantiser
matrices, 128x128 superblocks with delta q and delta lf, segmentation, low and high quantisers) and ten with them on (each
filter alone, then all three across the same paths, and 128x128 superblocks that reach past the bottom of the frame) four with palette blocks (4:2:0, 10-bit, 4:4:4, monochrome) and five with intra block copy (4:2:0, 4:4:4, 10-bit,
monochrome, 128x128 superblocks).
*(ADR 1433)*

```ail rules=std.avif.8
fn main()
    _ := av1dec.decode(b"") else err
        print(err.kind)
        return
```

**std.avif.9** — *(experimental, internal)* `av1tx.new_tx()` makes the workspace of the inverse transforms of the AV1
specification (7.13.2: the DCT of 4 to 64 points, the ADST of 4, 8 and 16 points, the identity transforms, the Walsh-Hadamard
transform). `tx.inverse(dq, mut res, log2w, log2h, type, lossless, bit_depth, row_shift)` runs the 2D process of 7.13.3 on the
dequantised coefficients `dq` into `res` (both `w * h`, row-major), with the intermediate clamping and rounding the specification
gives. *(ADR 1433)*

```ail tool=run,FILE expect=true rules=std.avif.9
fn main()
    mut tx := av1tx.new_tx()
    mut res := [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]
    tx.inverse([64, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0], mut res, 2, 2, 0, false, 8, 0)
    print(res[0] == res[15])
```

## Decoding: `avif.decode`

**std.avif.10** — *(experimental)* `decode(data bytes) image.Image ! AvifError` decodes the primary item to RGBA at 8 bits, as
`png.decode` and `webp.decode` do. The item's bytes come from its `iloc` extents (construction method 0, in the file, or 1, in
`idat`); an `av01` item is decoded by `av1dec.decode` (std.avif.8). The range (full or limited) is the AV1 sequence header's;
the matrix is the `colr` `nclx` property's, or the sequence header's when there is none. Conversion is libavif's reference
conversion, in single precision: each sample is normalised (limited range: Y from 16 and chroma from 128 at 8 bits, over 219 and
224, scaled by the bit depth), 4:2:0 chroma is upsampled by the 9:3:3:1 bilinear filter (the neighbour toward the pixel, the
sample itself at the picture's edges), the H.273 matrix applies (0 identity; 1 BT.709; 4 FCC; 5, 6, and the unspecified 2 and
reserved 3, BT.601; 7 SMPTE 240M; 9 BT.2020 non-constant luminance), and each channel is clamped to [0, 1], scaled to 255 and
rounded half up. Monochrome gives grey. `Unsupported`: matrix 8 (YCgCo) and 10 or more, item types other than `av01` and
`grid`, construction method 2, and what `av1dec.decode` reports as unsupported (its other errors are `BadImage`). The transforms
`irot`, `imir` and `clap` are not applied, as `jpeg.decode` leaves EXIF orientation alone. *(ADR 1433)*

**std.avif.11** — *(experimental)* Alpha is the auxiliary image linked to the primary item by an `auxl` reference whose `auxC`
type names alpha, decoded the same way and the same size as the colour image. Its Y plane is the alpha channel: limited range is
stretched to full first (`((v - 16) * max + 109) / 219` at 8 bits, clamped), and 10- and 12-bit values are scaled to 8 bits
and rounded half up. With a `prem` reference from the colour image to the alpha image the colour is premultiplied, and each
channel is divided by alpha (in [0, 1], capped at 1) before rounding; zero alpha gives black. Without alpha, alpha is 255.
*(ADR 1433)*

**std.avif.12** — *(experimental)* A `grid` item (ISO 23008-12 6.6.2.3) is `rows x columns` input images, its `dimg`
references in order, placed left to right and top to bottom and cut to the output size; the inputs are `av01` items of one
size and format, and the columns and rows must cover the output with no input wholly outside it. The grid is assembled in YUV,
then converted, so chroma upsampling crosses the joins. An alpha grid works the same way. The tests compare every pixel with
libavif's own decoder (`avifdec`, built without libyuv) on 17 files written by Pillow, FFmpeg and `avifenc`: 4:2:0, odd size,
4:4:4, limited range, monochrome, alpha, premultiplied alpha, 10 and 12 bits, BT.709, BT.2020, FCC, SMPTE 240M, the identity
matrix, grids with and without alpha, and 10-bit alpha (`tools/avif/rgba_fixtures.sh`). *(ADR 1433)*

```ail tool=run,FILE expect=NotAvif rules=std.avif.10,std.avif.11,std.avif.12
fn main()
    _ := avif.decode(b"not avif") else err
        print(err.kind.name())
        return
```
