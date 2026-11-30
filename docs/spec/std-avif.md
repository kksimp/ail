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
