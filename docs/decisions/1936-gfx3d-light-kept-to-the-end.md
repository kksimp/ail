# ADR 1936: light kept to the end of the frame

- Status: Accepted
- Date: 2027-01-01
- Decided by: AI (delegated, ADR 0076)
- Topic: graphics
- Spec: std.gfx3d.162 ([std-gfx3d.md](../spec/std-gfx3d.md))
- Extends: [ADR 1714](1714-gfx3d-bloom.md)

## Context

Colors are tone-mapped as each surface is drawn, so nothing in the finished frame is brighter than white: bloom cannot
tell a lamp from a white wall, and a blurred lamp turns grey (kksimp/ail#3419). The issue asks for an option that keeps
linear light in `R11G11B10_FLOAT` and applies the tone curve in a last pass.

## Decision

`Grade.hdr` keeps the light in the frame's own four 8-bit channels, shaped by an invertible curve (Reinhard and a gamma
of 2.2), and applies the grade's tone in the pass that already grades colors.

- **No new frame format.** The mesh shaders, their pipelines, the see-through passes and the read-back stay as they
  are, in all three renderers, and alpha stays. Only the passes that average light (bloom, depth of field, motion blur,
  the eye) learn to turn the curve round.
- **Edges are smoothed in the stored curve**, which weighs a bright sample by about `1 / (1 + brightness)`, as the issue
  asks of the resolve.
- **Off by default.** The Living Chronicle and Unseen depend on today's pictures.
- **The cost is range and steps.** Light above 99 times white is cut. The largest step of a channel after the tone is
  1.8 levels of 255 for Filmic and 2.7 for Clamp and AgX, against about 1.1 red and green and 2.1 blue with
  `R11G11B10_FLOAT`. Dithering hides it.

## Alternatives

- **`R11G11B10_FLOAT` frames.** True linear mixing of fog, glass, halos and particles, and less banding. Rejected for
  now: every mesh, sky, particle and see-through pipeline would need a second copy in three renderers, the processor
  renderer a float frame, and frames with alpha a further format. It remains possible behind the same `Grade.hdr`.
- **A 10-bit frame (`RGB10_A2`).** The same second set of pipelines, and alpha falls to 2 bits.
- **Laying the glow over the stored color.** It lifts the middle tones, and the renderers disagreed; the glow is added
  to the light instead.
