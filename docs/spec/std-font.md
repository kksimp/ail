# Standard library: `std.font`

Chapter key: `std`

> **Status:** Drafted (ADR 1434). Written in AIL (`std/font/font.ail`). Experimental in 0.3.

Fonts read from the OpenType specification (ISO/IEC 14496-22), in AIL, with no outlines: what a
layout needs. The module reads the glyph of a character, advances, line metrics, names, pair
kerning and the advances of a variable font. `measure` adds up advances and kerning, left to
right; it is not a shaper (`std.font.8`). It reads the bytes of the file the program gives it, so
it works without a window or a host (`#1813`, `#1751`).

## The module

**std.font.1** — `font` is in scope without `use` (`std.use.4`); `use std.font` stays valid.
A function that reads a file fails with `font.FontError`: a `kind` (`NotFont`, `Truncated`,
`Corrupt` or `Unsupported`) and a `why`. A damaged table reads as zeros: no function traps on
the bytes of a font, and a table that runs past the end of the file is `Truncated` when the
font is parsed. *(ADR 1434)*

**std.font.2** — `font.parse(data) Font ! FontError` reads the first face of TrueType
(`0x00010000`, `true`) or OpenType (`OTTO`) data. A font needs `head`, `maxp`, `cmap`, `hhea`
and `hmtx`; `unitsPerEm` is 16 to 16384; a font without a `cmap` subtable of format 0, 4, 6 or
12 is `Unsupported`. `Font` has `units`, `glyphs`, `ascent`, `descent` (negative), `line_gap`
(`hhea`, font units), `weight`, `x_height` and `cap_height` (`OS/2`; the heights are 0 before
version 2) and `cff`, true for CFF outlines, which are not read. *(ADR 1434)*

```ail norun rules=std.font.2
fn main() ! font.FontError
    f := font.parse(fs.read_bytes("tests/fonts/lora-ascii.ttf") else b"")?
    print("{f.units} {f.glyphs} {f.family()} {f.ascent} {f.descent}")   # 1000 103 Lora 1006 -274
```

**std.font.3** — `font.faces(data)` is the number of fonts in a `ttcf` collection and 1 for
anything else; `font.parse_face(data, i)` reads face `i`, and `parse` is face 0. A face outside
the collection is `NotFont`. *(ADR 1434)*

```ail norun rules=std.font.3
fn main() ! font.FontError
    data := fs.read_bytes("tests/fonts/fonts.ttc") else b""
    print(font.faces(data))   # 2
    print(font.parse_face(data, 1)?.family())   # IBM Plex Mono
```

**std.font.4** — WOFF 1 (`wOFF`) is unpacked in memory (each table inflated with
`compress.unzlib`) and read as the font it holds. WOFF 2 (`wOF2`) is `Unsupported`: its `glyf`
and `hmtx` tables are transformed. *(ADR 1434)*

```ail norun rules=std.font.4
fn main() ! font.FontError
    f := font.parse(fs.read_bytes("tests/fonts/lora-ascii.woff") else b"")?
    print(f.width("AVA Test"))   # 4068
```

**std.font.5** — `f.glyph(ch)` is the glyph index of a character, 0 (the missing glyph) when
the font has none. The `cmap` subtable is the Unicode one of format 12, else 4, else 6, else the
Mac format 0. *(ADR 1434)*

```ail norun rules=std.font.5
fn main() ! font.FontError
    f := font.parse(fs.read_bytes("tests/fonts/lora-ascii.ttf") else b"")?
    print(f.glyph('A') > 0)          # true
    print(f.glyph('\u{4e2d}'))       # 0
```

**std.font.6** — `f.advance(gid)` is the advance width of a glyph in font units; a glyph past
`numberOfHMetrics` has the last advance. On a font set with `with_axes` (`std.font.9`) the
`HVAR` delta is added, at least 0. *(ADR 1434)*

```ail norun rules=std.font.6
fn main() ! font.FontError
    f := font.parse(fs.read_bytes("tests/fonts/lora-ascii.ttf") else b"")?
    print(f.advance(f.glyph('A')))   # 626
```

**std.font.7** — `f.kern(left, right)` is the adjustment between two glyphs in font units,
negative to bring them closer. It sums the pair adjustments (the x advances of both value
records) of the GPOS lookups of every `kern` feature, in lookup order (the first matching
subtable of a lookup, formats 1 and 2, extension lookups followed). Without GPOS `kern`, it is
the format 0 horizontal subtable of the `kern` table. Contextual kerning and the variation
deltas of a GPOS value are not read. *(ADR 1434)*

```ail norun rules=std.font.7
fn main() ! font.FontError
    f := font.parse(fs.read_bytes("tests/fonts/lora-ascii.ttf") else b"")?
    print(f.kern(f.glyph('A'), f.glyph('V')))   # -39
```

**std.font.8** — `f.width(text)` is the sum of the advances of the characters of `text` and the
kerning between each pair, in font units; `f.measure(text, size)` scales it to `size` (the em,
in the unit the result is wanted in); `f.line_height(size)` is `ascent - descent + line_gap`
scaled the same way. Nothing else is done: no ligatures, marks, contextual forms, bidirectional
text or grapheme clusters, a character without a glyph has the missing glyph's advance, and a
line break is a character. A program that needs more shapes the text elsewhere and reads the
advances here. *(ADR 1434)*

```ail norun rules=std.font.8
fn main() ! font.FontError
    f := font.parse(fs.read_bytes("tests/fonts/lora-ascii.ttf") else b"")?
    print(f.width("AVA Test"))            # 4068
    print(f.measure("Typography", 16.0))  # 88.992
```

**std.font.9** — `f.axes` lists the variation axes (`fvar`) as `Axis(tag, min, default, max,
name_id)`. `f.with_axes({"wght": 650.0})` gives the font set to those values: each is clamped
to its axis, an axis not named stays at its default, a tag the font has no axis for is ignored,
and the value is normalized and mapped through `avar`. Advances follow `HVAR` (item variation
store, with or without an advance mapping), rounded to the nearest unit; a font without `HVAR`
keeps its default advances, and kerning and line metrics do not vary. *(ADR 1434)*

```ail norun rules=std.font.9
fn main() ! font.FontError
    f := font.parse(fs.read_bytes("tests/fonts/lora-var.ttf") else b"")?
    print(f.axes[0].tag)   # wght
    bold := f.with_axes({"wght": 900.0})
    print(bold.advance(bold.glyph('A')))   # 636
```

**std.font.10** — `f.name(id)` is the text of `name` record `id` (1 family, 2 style, 4 full name,
6 PostScript name), or `""`. A Windows record (UTF-16BE, surrogates joined) is preferred to a
Mac one (read as Latin-1). `f.family()` is `name(1)` and `f.axis_label(axis)` is the record named
by the axis. *(ADR 1434)*

```ail norun rules=std.font.10
fn main() ! font.FontError
    f := font.parse(fs.read_bytes("tests/fonts/lora-var.ttf") else b"")?
    print(f.axis_label(f.axes[0]))   # Weight
```

**std.font.11** — `font.measure_runs(names, files, runs) List[float]` is the widths of `std.app`
`Measure` runs (`std.app.13`) in points without a host: run `i` is `measure(text, size)`
(`std.font.8`) in the font file `files[k]` for the first `k` with `names[k] == runs[i].font`.
`names` and `files` have the same length (else it traps, `contract.req.1`); a run whose font is not in
`names`, or whose file does not parse, measures `-1.0`. `bold` and `italic` do not change a font:
give the file of the face wanted. The result is what `App.measured` takes, so a test, a headless
render or a PDF lays out on the font's own advances. A host shapes (ligatures, marks, fallback
fonts), so its widths can differ. *(ADR 1434)*

```ail norun rules=std.font.11
use std.app

fn main()
    lora := fs.read_bytes("tests/fonts/lora-ascii.ttf") else b""
    run := app.Measure(text: "AVA Test", font: "web:lora", size: 16.0, bold: false, italic: false)
    print(font.measure_runs(["web:lora"], [lora], [run]))   # [65.088]
```

## Not in this module

Outlines and rasterizing (`std.ui` has a TrueType rasterizer), WOFF 2, `gvar` (a variable font
without `HVAR` keeps its default advances), GSUB, mark positioning, system-font discovery, and a
text shaper. *(ADR 1434)*
