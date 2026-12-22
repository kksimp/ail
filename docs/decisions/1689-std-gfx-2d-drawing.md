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
- A pixel is covered when its centre is inside the shape: the rule a GPU rasterises by, so a program draws the same on the CPU path and a later GPU path. Edges are not anti-aliased.
- `inside` picks a polygon and `to_world` maps the pointer back through a camera, both pure.
- The rasteriser is AIL code in `std.gfx.host`; no app host and no protocol line changes.

## Rejected alternatives

- **A color or alpha argument on every shape.** Changes every signature, and `0xRRGGBBAA` would silently reinterpret existing colors.
- **Anti-aliasing now.** The CPU and GPU results would differ unless both used one coverage rule; centre sampling is that rule without multisampling.
- **Host-side shape drawing over JSON.** 5,000 shapes a frame is the cost ADR 0957 removed.
- **A clip stack.** No use in either game needs nesting; `clip` replaces the clip.

## Consequences

- A program that matches every variant of `gfx.Cmd` needs the new arms (or `_`).
- Text is still drawn by the host above all shapes: the camera moves and sizes it, a clip only drops text that starts outside it, and alpha only hides it at 0. Text inside the draw order needs a rasterised font, and is not part of this.
