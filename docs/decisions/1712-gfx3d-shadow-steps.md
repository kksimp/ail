# 1712. Shadows in distance steps share one shadow map

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.43 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1692](1692-std-gfx3d.md)

## Context

One 2048 by 2048 shadow map over a `shadow_reach` of 200 has texels of 20 cm: a fence post has no shadow, and a
short reach leaves the far village unshadowed. An open-world game needs both. The CPU rasteriser and the GPUs must
keep drawing the same picture, and the map is read as plain texels on all three for that reason.

## Decision

`Light.shadow_steps` (1 to 4) splits the one map into quarters of 1024 by 1024, a square each, all centered near the
camera's eye and facing along the light. The last reaches `shadow_reach`, each one before it a third as far. A surface
reads the first square it lies in. `Scene.shadow_squares` gives each square's matrix and place in the map, and
`gfx3d.shadow_slots` the 12 floats a shader needs for each; the three renderers share both.

Each square has its own depth range, over what casts into it, and the bias is a texel of the square in the world (up
to five on a grazed surface), not a share of the depth range. Otherwise a pebble's shadow starts 30 cm from it when a
hill is also in the map.

One square (the default) draws exactly the picture it drew before.

## Alternatives

- **A texture array, one full map a step.** Sharper far steps, but four times the memory and, on Vulkan, four times
  the 16 MB copy a frame that keeps the pictures the same. Can follow as an option.
- **Squares fitted to slices of the view.** Wastes nothing behind the camera, but the squares turn with the camera and
  shadow edges crawl; around the eye they only move by whole texels.
- **Split distances given by the program.** More to get wrong; thirds suit 4 steps over 50 to 500. Can be added
  as a field without breaking programs.
- **Blending two squares at their border.** Hides the change in softness, for two lookups there. Not done yet.

## Consequences

- The far square has half the texels across that a map of one square has at the same reach.
- Casters are drawn once a square, so the shadow pass costs up to four times the vertex work. Leaving out what lies
  outside a square is a follow-up.
- A frame with steps uses the lamp pipelines on Vulkan (its frame block holds the slots).
