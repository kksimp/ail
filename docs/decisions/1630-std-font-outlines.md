# 1630. `std.font`: TrueType outlines, text masks, strokes and painting

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator (Lyric Studio's port to AIL)
- **Topic:** 17 — Standard library
- **Rules:** std.font.12 to std.font.15
- **Amends:** [ADR 1434](1434-std-font.md) ("metrics, not outlines")

## Context

Lyric Studio letters its album covers (the exact artist and title, as Amuse requires) and draws
TikTok caption frames with Pillow: text in Arial Black with a black stroke round it. Its port to
AIL (kksimp/music, `claude/ail-port`, lane 18) keeps those as Python programs because `std.font`
reads metrics only (ADR 1434). The designer's bar for the port is "looks identical or better and
performs identical or better", and missing std features go to AIL as pull requests, not app
workarounds.

## Decision

`std.font` (still one file, `std/font/font.ail`) gains:

- `Font.outline(gid)`: the `glyf` shape (simple and composite glyphs, transforms, 8 levels) as
  TrueType points: `xs`, `ys`, `on`, `ends` in font units. Bounds-safe like the rest of the module:
  a damaged glyph is empty, never a trap.
- `Font.mask(text, size)` / `mask_at(text, size, x)`: coverage of the laid-out text (the same
  advances and kerning as `width`), by an exact-area accumulation rasterizer after Raph Levien's
  font-rs (Apache-2.0): each line adds its signed area per pixel, a running sum along each row is the
  winding, clamped to 0 to 1. Quadratic pieces are flattened within a third of a pixel.
- `stroke(mask, width)`: a round-joined stroke from an exact Euclidean distance transform
  (Felzenszwalb and Huttenlocher) of the half-covered pixels, anti-aliased by distance.
- `paint(img, mask, x, y, color)`: source-over, straight alpha, rows in parallel, onto a
  `std.image` image.

Against Pillow (FreeType) on Lora at 64 px with a 4 px stroke the two renderings match by eye;
the mean channel difference is 2.6 of 255, from FreeType's hinting moving stems by a fraction of a
pixel. Unhinted coverage has about 5% less ink than FreeType's hinted coverage at 40 px.

## Rejected alternatives

- **A new module (`std.font.raster`) or more files in `std/font`.** The loader maps one std module
  to one file (`compiler/load/load.ail`); a new module means a compiler table line (a hot file) for
  no gain, since the drawing needs the parsed `Font`'s private offsets.
- **Drawing in `std.image.ops`.** That would make the image module depend on fonts; the mask is a
  font concept and `paint` is ten lines over it.
- **Scanline with supersampling.** Slower for the same quality, and its coverage depends on the
  sample count.
- **Stroking the outline geometrically (offset curves, round joins).** Exact, but far more code
  (offsetting quadratics, joins, self-overlap); the distance transform gives the same round stroke
  to within the anti-aliased edge.
- **Hinting (the TrueType interpreter).** Large, and covers at poster sizes don't need it.
- **CFF outlines.** No current user; the fonts the port needs (Arial Black, Arial Bold Italic) are
  TrueType. Left for a later rule.
