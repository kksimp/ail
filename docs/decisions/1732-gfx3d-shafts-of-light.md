# 1732. The air shows the sun: shafts of light from the shadow map

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.62 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1729](1729-gfx3d-halos.md)

## Context

Fog (std.gfx3d.38) is one color everywhere, lit or not, and lamps have halos (std.gfx3d.59), but the sun lit only
surfaces. Light through a tree's crown, past a roof's edge or between houses left no trace in the air, which is most
of what makes a low sun look like one.

## Decision

`Light.shafts float = 0.0`. With `shadows`, a sight line is asked at 12 places whether the sun reaches them, by one
texel of the shadow map each, and gains the sun's light by the share that it does. The 12 places cover the first
`shadow_reach` units of the line (60 without one), since the map knows nothing farther. The air shows more of the
light towards the sun (`shaft_glare`). No new syntax.

It is a pass of its own, between the solid items and the see-through ones, where ambient occlusion already stops the
frame and writes each pixel's depth:

1. Into a picture a quarter of the size each way: for each texel, the sum above along the sight line of the pixel at
   its middle, and how far that line goes. Each texel of a 4 by 4 starts a different sixteenth of a step along (an
   ordered pattern).
2. Onto the frame, added: each pixel takes the 5 by 5 texels around it, four texels' worth each way so that the
   sixteen starts cancel exactly, each weighed by how well its distance fits the pixel's own.

So the shadow map is read 12 times for one pixel in sixteen, and never for a hidden surface. The CPU renderer does
the same two steps. When off, nothing runs: no branch in any shader that draws items.

## Alternatives

- **In the lamps' fragment shader, per fragment** (the first version, PR 3217). No pass and no picture, and it lit
  see-through items too. 12 scattered reads for every lit fragment, hidden ones included: on a software rasteriser the
  showcase at 1280x720 went from 101 to 289 ms a frame, against 128 for this pass (shadows included in both).
  Replaced before it was measured on real cards, where the reads would cost the same sixteen times over.
- **Spread the small picture with the usual four texels** (bilinear). The 4 by 4 starts then show as a weave. The 5 by
  5 costs 25 reads of a small picture per pixel, about what ambient occlusion's blur does.
- **Spread it without regard to distance.** The sky's light runs a few pixels over every near edge. Rejected.
- **Blur the lit sky outwards from the sun's place on screen** (radial blur). Cheap and no shadow map; nothing when the
  sun is off screen, wrong through anything but a silhouette. Rejected.
- **Soften each lookup** as surface shadows are (9 texels). Nine times the reads for what the 16 starts already
  smooth. Rejected.
- **Make fog itself shadowed** rather than add light. Fog here has a color of its own and no notion of where its
  light comes from; scenes without fog would get no shafts. Rejected; the two add up.
- **Random starts** (noise per pixel and frame). Needs smoothing over time, which these renderers do not have.
  Rejected.

## Consequences

- A frame with shafts is drawn in parts as one with ambient occlusion is, and writes the picture of depths even
  without it. The cost is by pixels, not by items; numbers are in
  [gfx3d-lighting-costs.md](../design/gfx3d-lighting-costs.md) once measured on real cards.
- An even haze is added where nothing shadows the air, sky included: a scene lowers its fog or exposure to taste.
- Shafts are soft: detail finer than about 8 pixels is lost, and where a near thing covers under a texel its edge
  can take a little of the light behind.
- Glass and particles are drawn over the air's light, not lit by the air before them.
- Beyond `shaft_reach` the air is not lit, so a far surface gains what one at the reach does.
- Vulkan's frame block grows by five vectors (1,408 bytes) and Metal's by the same, read only by the shafts' shader.
- With bounce or wetness and no lamps, Vulkan now draws every item with the lamps' shader; before, only those that
  shine did and the rest missed the effect.
