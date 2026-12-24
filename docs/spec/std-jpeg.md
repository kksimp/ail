# Standard library: `std.image.jpeg`

Chapter key: `std`

> **Status:** Drafted. Written in AIL in `std/image/jpeg.ail` (ADR 1301) and tested by `tests/cases/std_image_jpeg.ail`,
> `std_image_jpeg_progressive.ail`, `std_image_jpeg_scaled.ail` and `std_image_jpeg_info.ail`.

JPEG decoding (ITU-T T.81, JFIF, Adobe and EXIF markers) into the `image.Image` of [std-image](std-image.md). Every
function is pure (`eff.infer.1`); the module is in scope without `use` and is named `jpeg`. It reads no files: pass it
`fs.read_bytes(path)?`. `encode` writes a baseline JPEG (`std.jpeg.8`).

## The module

**std.jpeg.1** — `jpeg` provides `decode`, `decode_scaled`, `decode_upright`, `encode`, `info` and `orient`, and the types `JpegError`,
`JpegKind` and `Info`. It reads baseline and extended Huffman frames (SOF0, SOF1) and progressive frames (SOF2) with
8-bit samples: 1 component (gray), 3 (YCbCr or RGB) or 4 (CMYK or YCCK), each sampled by whole factors 1 to 4 of the
largest, with restart intervals and at most 1000 scans that code at most `image.MAX_PIXELS / 2` blocks in all, 32 of the largest pictures (`Unsupported` past either, ADR 1706). Markers it does not use (comments, other APP segments) are skipped. *(ADR 1301)*

**std.jpeg.2** — `info(data bytes) Info ! JpegError` reads the headers up to the frame header and gives `width`,
`height`, `components`, `progressive` and `orientation`: the EXIF orientation tag (0x0112) of an APP1 `Exif` segment
before the frame, 1 to 8, or 1 when there is none. *(ADR 1301)*

```ail tool=run,FILE expect=2x1 rules=std.jpeg.1,std.jpeg.2
fn main() !
    b := sample()
    i := jpeg.info(b)?
    print("{i.width}x{i.height} {i.components} {i.progressive} {i.orientation}")

fn sample() bytes
    return bytes.from_hex("ffd8ffdb00430001010101010101010101010101010101010101010101010101010101010101010101010101010101010101010101010101010101010101010101010101010101ffc0000b080001000201011100ffc40014000100000000000000000000000000000009ffc4001a1000010501000000000000000000000000080006073878b7ffda0008010100003f0068021a5c21e5f8079434d7ffd9") else b""
```

**std.jpeg.3** — `decode(data bytes) image.Image ! JpegError` gives the pixels as stored, without the EXIF
orientation. Its output equals libjpeg-turbo's default decode to RGBA byte for byte: the integer inverse DCT (the
13-bit Loeffler-Ligtenberg-Moschytz factorization of libjpeg's `islow`), triangle-filter ("fancy") upsampling of
components sampled 2x1, 1x2 or 2x2 when they are wider than 2 samples and repeated samples otherwise, and JFIF's
YCbCr matrix in 16-bit fixed point. Gray is repeated into red, green and blue. Three components are RGB when an
Adobe marker says transform 0, or when there is no Adobe marker and they are named `R`, `G`, `B`; otherwise YCbCr.
Four components are YCCK when an Adobe marker says transform 2, else CMYK; with an Adobe marker the inks are stored
inverted, as Adobe writes them. CMYK becomes RGB as Pillow converts it: `r = (255 - k) - (c * (255 - k)) / 255`,
rounded. Alpha is 255. A missing end-of-image marker is accepted when the scans read so far make every coefficient whole. A progressive file that ends (with its end-of-image marker) before every coefficient is whole decodes what it has; libjpeg smooths such blocks and this decoder does not, the one case where the outputs differ. *(ADR 1301)*

```ail tool=run,FILE expect=3368601855 rules=std.jpeg.3
fn main() !
    b := sample()
    img := jpeg.decode(b)?
    print("{img.pixel(0, 0)} {img.pixel(1, 0)}")

fn sample() bytes
    return bytes.from_hex("ffd8ffdb00430001010101010101010101010101010101010101010101010101010101010101010101010101010101010101010101010101010101010101010101010101010101ffc0000b080001000201011100ffc40014000100000000000000000000000000000009ffc4001a1000010501000000000000000000000000080006073878b7ffda0008010100003f0068021a5c21e5f8079434d7ffd9") else b""
```

**std.jpeg.7** — `decode_scaled(data bytes, denom int) image.Image ! JpegError` decodes at 1/`denom` of the size, `denom` 1, 2, 4 or 8
(any other value fails with `Unsupported`). The IDCT itself is scaled, so a large picture decodes in a fraction of the
time and memory of a full decode followed by a downscale. The size is each side divided by `denom`, rounded up. The pixels
equal libjpeg-turbo's with `scale_num = 1`, `scale_denom = denom` byte for byte: libjpeg's reduced 4x4, 2x2 and 1x1 inverse
DCTs (`jidctred.c`), subsampled components decoded at a larger DCT size where the sampling allows so they need no upsampling
(`jdmaster.c`), and fancy upsampling only when the scale is above 1/8. `denom` 1 is `decode`. The orientation is not applied;
turn the result with `orient`. *(ADR 1407)*

**std.jpeg.8** — `encode(img image.Image, quality int = 90) bytes ! JpegError` writes a baseline JFIF file: an APP0
JFIF segment, two quantization tables, a SOF0 frame of three components (Y sampled 2x2, Cb and Cr 1x1, that is 4:2:0),
the four Huffman tables of T.81 Annex K.3, a restart interval of one MCU row (DRI, with RST0 to RST7 between rows) and
one interleaved scan. The tables are those of Annex K.1 scaled by
`quality` as libjpeg scales them (`quality` is clamped to 1 to 100; below 50 the scale is `5000 / quality`, else
`200 - 2 * quality` percent, each entry clamped to 1 to 255). Colors go to YCbCr by JFIF's matrix, chroma is the mean of
each 2x2, edge blocks repeat the last row and column, and the forward DCT is the exact separable one in floating point,
rounded after quantization. Alpha is not written: the color is kept as it is. A side over 65535 pixels fails with
`Unsupported`. `decode` reads the result back. *([ADR 1626](../decisions/1626-std-jpeg-encode.md))*
`200 - 2 * quality` percent, each entry clamped to 1 to 255). Colors go to YCbCr by JFIF's matrix in 16-bit fixed point, chroma is the
mean of each 2x2, edge blocks repeat the last row and column, and the forward DCT is the Arai-Agui-Nakajima flow in
floating point (libjpeg's float DCT), rounded half up after quantization. MCU rows are encoded on all cores
(`conc.par.8`); the bytes do not depend on how many. Alpha is not written: the color is kept as it is. A side over 65535 pixels fails with
`Unsupported`. `decode` reads the result back. *([ADR 1626](../decisions/1626-std-jpeg-encode.md))*

```ail tool=run,FILE expect=2x2 rules=std.jpeg.8
use std.image

fn main() !
    img := image.solid(2, 2, 0x336699FF)?
    back := jpeg.decode(jpeg.encode(img)?)?
    print("{back.width}x{back.height}")
```

**std.jpeg.4** — `decode_upright(data bytes) image.Image ! JpegError` decodes like `decode` and then applies the EXIF
orientation with `orient`, giving the picture as a photo viewer shows it. *(ADR 1301)*

**std.jpeg.5** — `orient(img image.Image, orientation int) image.Image` turns an image by an EXIF orientation: 1 leaves
it, 2 mirrors it left to right, 3 turns it 180 degrees, 4 mirrors it top to bottom, 5 mirrors it about the
top-left to bottom-right diagonal, 6 turns it 90 degrees clockwise, 7 mirrors it about the other diagonal and 8 turns it 90
degrees counterclockwise. 5 to 8 swap the width and height. Any other value leaves the image. *(ADR 1301)*

```ail tool=run,FILE expect=287454020 rules=std.jpeg.4,std.jpeg.5
fn main() !
    img := image.solid(2, 1, 0x11223344)?
    t := jpeg.orient(img, 6)
    print("{t.width}x{t.height} {t.pixel(0, 1)}")
```

**std.jpeg.6** — A failure is a `JpegError` whose text starts `jpeg:`, with `why` and an enum `kind` (`type.enum.7`):
`NotJpeg` (no start-of-image marker), `Truncated` (the file ends inside a marker segment or inside a scan's data, or before any
scan), `Corrupt` (a bad
table, header, Huffman code or coefficient run, a scan before the frame, a missing table) and `Unsupported`
(arithmetic, lossless and hierarchical coding, 12- and 16-bit samples, 2 components, fractional sampling factors, a
height given by a DNL marker, more than `image.MAX_PIXELS` pixels). Decoding never traps. *(ADR 1301)*

```ail tool=run,FILE expect=NotJpeg rules=std.jpeg.6
fn main()
    img := jpeg.decode(b"GIF89a") else err
        print(err.kind.name())
        return
    print(img.width)
```
