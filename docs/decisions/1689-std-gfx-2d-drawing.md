# 1689. `std.gfx` 2-D game drawing: shapes, alpha, sprites, clip and camera

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 17 — Standard library; GUI; GPU
- **Spec rules:** `std.gfx.12`-`std.gfx.16` ([std-gfx.md](../spec/std-gfx.md))
- **Requested by:** two of the designer's games, which could draw only rectangles, lines and text. The designer asked for real 3-D as well; that is separate work.

## Context

A `gfx.Frame` is a list of commands. The CPU draws it into the shared surface ([ADR 0957](0957-shared-surface-transport.md)); a GPU path is planned.

## Decision

- Add `Polygon` (a flat `x, y` list, non-zero winding, as `app.Op.Poly`), `Circle` and `Sprite` (a `std.image.Image`, nearest sampling, source alpha) commands.
- Add state commands `Alpha`, `Clip`, `Unclip` and `View` (a `Camera`). Existing calls keep their signatures; a frame that uses none draws as before.
- `Rect` and `Sprite` cover a pixel when its centre is inside (no seams between tiles). `Polygon`, `Circle` and `Line` are anti-aliased by exact covered area (`std.font`'s method); a GPU path may differ slightly in edge pixels.
- `Text` is rasterised by `std.font` in its place in the list. The font is the one set with `use_font`, else the system's monospace font; only with neither does the host draw it on top. `std.gfx.host` reads the system font from a fixed list of paths with the C library, outside the `fs` scopes (as certificates and time zones are read): a scoped read would trap in every `ail new` project.
- `inside` picks a polygon and `to_world` maps the pointer back through a camera, both pure.
- The rasteriser is AIL code in `std.gfx.host`; no app host and no protocol line changes.

## Rejected alternatives

- **A color or alpha argument on every shape.** Changes every signature, and `0xRRGGBBAA` would silently reinterpret existing colors.
- **Hard edges.** A map of outlines looks jagged; the designer asked for no shortcuts.
- **4x multisampling on the CPU.** No seams between shared edges, but four times the fill and memory every frame.
- **A font built into std.** A licence decision, and `use_font` covers a game that ships its own.
- **Host-side shape drawing over JSON.** 5,000 shapes a frame is the cost ADR 0957 removed.
- **A clip stack.** No use in either game needs nesting; `clip` replaces the clip.

## Consequences

- A program that matches every variant of `gfx.Cmd` needs the new arms (or `_`).
- Text looks as the font found looks; a game that wants the same pixels everywhere ships a font.
- Shared polygon edges can show a faint seam (coverage blending); border lines hide it.
