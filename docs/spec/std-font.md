# Standard library: `std.font`

Chapter key: `std`

> **Status:** Drafted (ADR 1434). Written in AIL (`std/font/font.ail`). Experimental in 0.3.

Fonts read from the OpenType specification (ISO/IEC 14496-22), in AIL: what a layout needs, and
TrueType outlines drawn as anti-aliased text on a `std.image` image (`std.font.12`-`15`). The module reads the glyph of a character, advances, line metrics, names, pair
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
`compress.unzlib`) and read as the font it holds. A file of no tables or of more than 4095, and a
compressed table that is not as long as its directory states, is `Corrupt`; tables that unpack to
more than 256 MiB together are `Unsupported`. WOFF 2 (`wOF2`) is `Unsupported`: its `glyf` and
`hmtx` tables are transformed. *(ADR 1434)*

```ail norun rules=std.font.4
fn main() ! font.FontError
    f := font.parse(fs.read_bytes("tests/fonts/lora-ascii.woff") else b"")?
    print(f.width("AVA Test"))   # 4068
```

**std.font.5** — `f.glyph(ch)` is the glyph index of a character, 0 (the missing glyph) when
the font has none. The `cmap` subtable is the Unicode one of format 12, else 4, else 6, else the
symbol one of format 4 (a code under 256 is also looked up at U+F000 above it), else the Mac format 0
(Mac Roman). *(ADR 1434)*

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
deltas of a GPOS value are not read. So that a damaged font cannot make each pair slow, a feature
table is read once, at most 65536 lookup indexes are read, and lookups are taken, in order, while
they hold at most 4096 subtables together. *(ADR 1434)*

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
keeps its default advances, and kerning and line metrics do not vary. A font that states more
than 256 axes is read as having none; an item variation store whose axis count is not the font's,
or of more than 4096 regions, changes no advance. *(ADR 1434)*

```ail norun rules=std.font.9
fn main() ! font.FontError
    f := font.parse(fs.read_bytes("tests/fonts/lora-var.ttf") else b"")?
    print(f.axes[0].tag)   # wght
    bold := f.with_axes({"wght": 900.0})
    print(bold.advance(bold.glyph('A')))   # 636
```

**std.font.10** — `f.name(id)` is the text of `name` record `id` (1 family, 2 style, 4 full name,
6 PostScript name), or `""`. A Windows record (UTF-16BE, surrogates joined) is preferred to a
Mac one (read as Latin-1), and among either the English one, the United States' first. `f.family()` is `name(1)` and `f.axis_label(axis)` is the record named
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

**std.font.12** — `f.outline(gid) Outline` is the TrueType `glyf` shape of glyph `gid` in font
units, y up: `xs`, `ys` and `on` per point and `ends`, the last point of each closed contour. An
off point (`on` false) is a quadratic control point, and two in a row have an on point halfway
between them. A composite glyph is resolved: each part through its offset and its scale, `x`/`y`
scale or 2x2 transform, nested up to 8 deep (a deeper part is left out); a part placed by point
matching is placed with no offset. The outline is empty for a glyph with no shape, a glyph id
outside the font, a CFF font (`f.cff`) and a damaged glyph; it never traps. One outline reads at
most 262144 points and composite parts together, and what is past that is left out. `gvar`
variations are not applied. *(ADR 1627)*

```ail norun rules=std.font.12
fn main() ! font.FontError
    f := font.parse(fs.read_bytes("tests/fonts/lora-ascii.ttf") else b"")?
    o := f.outline(f.glyph('A'))
    print("{o.xs.len()} points, {o.ends.len()} contours")   # 42 points, 2 contours
```

**std.font.13** — `f.mask(text, size) Mask` is `text` at `size` pixels to the em as coverage:
`width` x `height` values from 0 to 1 in `cover`, rows from the top. Glyphs are placed as
`width` places them (advances and kerning, `std.font.8`) and filled by the nonzero rule, each
pixel covered by the exact area of the shape in it (curves cut into lines within a third of a
pixel). The pen origin, the left end of the baseline, is at column `-left`, row `-top`; `top` is
negative for text above the baseline. A mask that would have more than
67108864 pixels, or start further than that from the origin, is empty (0 x 0). `f.mask_at(text, size, x)` starts the pen `x` (0 to 1) into
the first pixel. Text with no shape gives a 0 x 0 mask. *(ADR 1627)*

**std.font.14** — `font.stroke(m, width) Mask` is the shapes of `m` grown by `width` pixels, round
at every corner: what a text stroke of that width draws under the text. A pixel's coverage is
`width + 1 - d`, clamped to 0 to 1, where `d` is the distance from its center to the nearest pixel
at least half covered in `m` (an exact Euclidean distance transform), and never less than its
coverage in `m`. The mask grows by `ceil(width) + 1` on every side and keeps the same pen origin.
A `width` of 0 or less gives `m`. *(ADR 1627)*

**std.font.15** — `font.paint(img, m, x, y, color) image.Image` is `img` with `color`
(`0xRRGGBBAA`) painted through `m` with the pen origin at column `x`, row `y`: each pixel is the
source-over blend, straight alpha, of the color with its alpha times the pixel's coverage. The part
outside the image is dropped; the result has the size of `img`. A stroke is painted first and the
text over it. `font.paint_into(mut px, width, m, x, y, color)` does the same in place on a `List[u8]`
of RGBA bytes, rows of `width` pixels (`img.pixels.to_list()`): it reads and writes only the pixels
under the mask, so several layers cost one copy of the image. `bytes.from_list(px)` gives the pixels
back. *(ADR 1627, ADR 1668)*

```ail norun rules=std.font.13,std.font.14,std.font.15
use std.image

fn main() ! font.FontError
    f := font.parse(fs.read_bytes("tests/fonts/lora-ascii.ttf") else b"")?
    m := f.mask("Hi", 40.0)
    print("{m.width}x{m.height} at {m.left},{m.top}")   # 41x32 at 1,-31
    img := image.solid(80, 60, 0x000000ff) else return font.FontError(kind: font.FontKind.Corrupt, why: "image")
    out := font.paint(font.paint(img, font.stroke(m, 3.0), 10, 45, 0x000000ff), m, 10, 45, 0xffffffff)
    print(out.width)   # 80
```

## Not in this module

CFF outlines, hinting, `gvar` (a variable font without `HVAR` keeps its default advances and
outlines), WOFF 2, GSUB, mark positioning, system-font discovery, and a text shaper. *(ADR 1434,
ADR 1627)*
