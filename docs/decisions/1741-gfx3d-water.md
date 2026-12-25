# 1741. Water: a veil that hides by depth, mirrors at a glance and ripples

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.69 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

Water was a see-through box of one alpha: the same from above and along the surface, a hard line at the shore, and
flat. It is the largest thing a current game draws that std.gfx3d could not. Shiny surfaces already mirror the sky,
the surroundings or the scene (std.gfx3d.48, .50, .57), and the see-through pass reads the frame's depths since
veils (ADR 1740).

## Decision

Three settings on `Veil`, so water is an item with a veil and nothing else is new:

- `deep`: the veil's share starts from `1 - exp(-gap / deep) * (1 - glance)`. `gap` is how far behind the surface
  the bed lies, so shallow water is clear, deep water has the water's color, and the shore fades to nothing.
  `glance`, the fifth power of one less the cosine to the eye, makes the surface a full mirror along it.
- `waves`, `span`, `speed`: four fixed sine ripples over the world's x and z turn the normal before lighting, so the
  sun's highlight, the lamps and the mirrored sky break up and move with `Scene.time`.
- The item's own `color`, `shine` and `gloss` are the water's; what it mirrors is what any shiny item mirrors.

Worked out from numbers alone (no texture), the three renderers agree; `gfx3d.ripple`, `rippled` and `glance` are
the formulas. Cost when off: none (veils have their own Vulkan pipelines; Metal branches on the veil's slot). The
frame's block grows by another 128 bytes for the second half of each veil.

## Rejected alternatives

- **Bending what is seen through the water** (refraction). Needs the frame's color copied before the see-through
  pass, on every backend and at four samples a pixel on the GPUs; the largest cost for the smallest part of the
  look. Left for a later rule, which can read the same depths.
- **Ripples from a normal map that scrolls.** Art the scene has to bring, and the repeat shows on a lake; `normals`
  still works on a water item and the ripples turn the result.
- **Waves that move the mesh** (vertex displacement). Changes the outline only close by, and the shore fade would
  need the moved depth; wind (std.gfx3d.42) already sways meshes where that is wanted.
- **A `Water` struct beside `Veil`.** The instance record has room for one slot number; one table serves both.
- **Mirroring by a second drawing of the scene upside down.** Exact for one flat water level, at the cost of the
  whole frame again; `Renderer.capture` gives the surroundings once.
- **Foam at the shore.** Wants a noise texture or art; the fade to nothing is what the depth gives for free.

## Consequences

- A veil's share with `deep` depends on the normal, so ripples also break up how much of the bed shows.
- Ripples assume a surface that lies flat; on a wall they still turn the normal over x and z.
- `Scene.veil_block` is 64 floats: the time rides in its first vector.
