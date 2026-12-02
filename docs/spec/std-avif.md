# Standard library: `std.image.avif`

Chapter key: `std`

> **Status:** Drafted. Written in AIL in `std/image/avif.ail` (ADR 1408) and tested by `tests/cases/std_avif_info.ail`.

What an AVIF file says about its picture, read from the HEIF container (ISO 14496-12 boxes, ISO 23008-12) without
decoding the AV1 data. Every function is pure (`eff.infer.1`); the module is in scope without `use` and is named `avif`.
It reads no files: pass it `fs.read_bytes(path)?`. There is **no pixel decoder**: AV1 intra decoding (entropy coding,
intra prediction, transforms, loop filter, CDEF, loop restoration) is a separate piece of work (issue 1759).

## The module

**std.avif.1** — `avif` provides `info`, `is_avif`, and the types `AvifError`, `AvifKind` and `Info`. `is_avif(data bytes) bool`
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
