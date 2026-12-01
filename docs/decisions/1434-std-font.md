# 1434. `std.font`: font metrics, cmap, kerning and variable advances in std

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 17 — Standard library
- **Rules:** std.font.1 to std.font.11
- **Issue:** #1813 (std.font), the module under #1751 (headless text measuring)

## Context

A program that lays out text without a running `std.app` host has to read the font itself. Garlic carries a
TrueType-only copy (`vendor/image/font.ail`); it needs `glyf`, rejects CFF fonts and does no kerning, so its
word positions miss a browser's.

## Decision

A std module `std.font` (`std/font/font.ail`, experimental in 0.3) reads **metrics, not outlines**:

- sfnt (TrueType, `OTTO` with a stub for CFF outlines), TTC faces, WOFF 1 (zlib through `compress.unzlib`);
- `cmap` formats 12, 4, 6 and 0, `head`, `hhea`, `hmtx`, `OS/2` (weight and heights), `name`;
- pair kerning: GPOS `kern` lookups type 2 (formats 1 and 2, extension) and the format 0 `kern` table;
- variable fonts: `fvar`, `avar` and `HVAR` advances (with and without an advance index map);
- `width`, `measure` and `line_height`: advances plus kerning, left to right. This is the whole shaper.

Every read is bounds-safe (a damaged table reads as zeros), so the module cannot trap on font bytes; a 300-round
random byte corruption of a variable font parses or is refused with no trap. Widths equal HarfBuzz's with only `kern`
on, for the TrueType, legacy `kern`, TTC, CFF-metrics and variable (`set_variations`) fixtures in `tests/fonts`.

## Amendment: headless measuring (#1751)

`font.measure_runs(names, files, runs)` (std.font.11) gives the widths of `std.app` `Measure` runs from font files with
no host: the same shape `App.measured` takes, so a test or a headless render lays out on the file's own advances. A host
shapes, so its widths can differ; a font missing from `names`, or not a font, measures -1.0 rather than a guess. It
lives in `std.font`, not `std.app`: the compiler is built by the published seed, which does not know `std.font`, so
`std.app` (which the compiler uses) cannot import it until a seed has it; the lists are parallel `List[str]` and
`List[bytes]` because a `Map` or `List` of `Font` structs as a parameter is outside the seed's native subset. A
`register_font` is not added: `Op.Font` already takes the bytes (std.app.3). Rule std.app.38, reserved for this, is unused.

## Rejected alternatives

- **A full shaping engine** (GSUB, mark and cursive positioning, Indic and Arabic): large, and the designer scoped
  this out; a program that needs it shapes elsewhere and reads advances here.
- **WOFF 2 now:** the `glyf` and `hmtx` transforms plus Brotli (already in std as `compress.unbrotli`); a second step,
  reported `Unsupported` meanwhile.
- **`gvar` phantom-point advances for fonts without `HVAR`:** needs the glyph data and the delta decoder; the default
  advances are the documented fallback.
- **Outlines in this module:** `std.ui` has a TrueType rasterizer, and CFF charstrings are out of scope for metrics.
- **System-font discovery:** per-OS tables; left to a host or a program.
