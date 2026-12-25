# 1740. Soft see-through things: an item drawn as a veil

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.68 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

A see-through item had one alpha for its whole mesh, showed its front faces only and used its texture's alpha to cut
holes, not to blend (std.gfx3d.11, .25). Smoke, snow, rain, rings of light, glass with soft edges and glows could
not be drawn with meshes: snowflakes near the eye were hard hexagons, a glow could not add its light, a puff of
smoke ended in a straight line where it met the ground, and weather had to keep a hole round the eye by moving its
meshes (issues 3210 items 1 to 3, 3050 item 1). Particles (std.gfx3d.40) blend and add, but are unlit squares
sorted and written on the CPU each frame.

## Decision

`Instance.veil`, the number of a `Veil` in `Scene.veils`, and `Veil(add, meet, near, far)`.

- An item with a veil is see-through whatever its alpha, shows both sides, and its share of a pixel is its alpha
  times its texture's alpha times the veil's fades: `meet` where it comes up to the opaque surface behind, `near`
  towards the eye and `far` away from it. With `add` its light is added.
- The fades are per veil, not per item, because the instance record is full: the record carries the veil's slot in
  its flags (from 1,048,576 up) and its own alpha in place of the cut-off, and the frame's block carries six veils.
- `meet` reads the frame's depths. The pass between the solid and the see-through items already writes them at
  each pixel's middle for ambient occlusion, the shafts of light and the halos; it now also runs when a veil that
  is drawn has `meet`, and the see-through items read its picture. Water will read the same picture.
- Cost when off: none. A scene with no veil builds no depths and draws with the shaders it had. Vulkan draws veils
  with two pipelines of their own, built with the lamps' full set; Metal branches in its one mesh shader.
- A veil is lit like any item (lamps, shadows, fog, a grade), so smoke is dark at night and lit by a lantern. One
  that adds fades in fog towards no color, as an adding particle does.
- `cutoff`, `layers` and `shader` are not used by a veil.

## Rejected alternatives

- **Texture alpha blended for every see-through item.** Changes pictures of scenes that exist (their textures'
  alpha is not used today, std.gfx3d.17).
- **The fades on the item.** Four more numbers in a record of 160 bytes for every item of every scene; six kinds of
  veil serve a scene's weather, smoke and glows.
- **Soft particles only** (the same fades on `Particles`). Particles are unlit and written by the CPU each frame;
  weather of thousands of flakes is cheaper as instanced meshes. Particles may take `meet` later from the same
  depths.
- **Order-independent blending** (weighted sums in a second target). Two more targets and a pass for every frame
  with a see-through item, and wrong colors for dense smoke; items stay sorted by their `at`.
- **Comparing with the multisampled depth itself.** Reading the frame's depth while it is the pass's depth
  attachment needs a read-only depth layout and a per-sample read; the copy exists already.

## Consequences

- Two see-through items that pass through each other are still not sorted within (std.gfx3d.11).
- `Instance.clear()` is the one test of "drawn after the solid items"; code that tested `alpha < 1` uses it.
- The frame's block grows by 128 bytes on both GPUs.
