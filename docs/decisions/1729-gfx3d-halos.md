# 1729. Lamps can have halos

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.59 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1723](1723-gfx3d-sky.md)

## Context

A lamp lit surfaces and nothing else: against a night sky it was a bright box. Fog (std.gfx3d.38) dims what is far
and never lights up around a light, which is what makes a lamp in mist read as a lamp. Bloom (std.gfx3d.46) spreads
only pixels that are already bright, by the same width wherever they are.

## Decision

`PointLight.halo float = 0.0`. Each pixel gains, for each lamp with a halo, the light the air scatters into its line
of sight: the glow `1 / (d² + c²) - 1 / (reach² + c²)` summed along the line from the eye to the surface the pixel
shows, which has a closed form with two arctangents (`gfx3d.halo_share`). `c` is 0.05 of the reach, the lamp's own
size, which keeps a line through the lamp finite. The sum times `c / pi` is about 1 for such a line, so `halo` reads
as a share of the lamp's light. No new syntax.

Because the sum stops at the surface, a wall in front of the lamp hides its halo and a wall behind it is glowed
over, with no depth lookup. The lamps' fragment shader adds it for every pixel it draws, the CPU renderer in the same
place. Where nothing is drawn there is no fragment, so the GPUs draw the square of ADR 1723 with the background
color (its record's cut-off is -2) when no sky is drawn.

The halo is added to the finished color, after the grade and fog, like bloom: it is not exposed or tone mapped.

## Alternatives

- **A sprite at each lamp** (a soft disc, added). One quad and no shader work, but it is cut in a straight line where
  it meets the ground or a wall, shows through walls unless tested against the lamp's middle alone, and then pops.
  Rejected.
- **A pass over the finished frame that reads the depth.** The same sum, once per pixel instead of once per
  fragment. It needs a third chain of passes beside ambient occlusion and bloom on both GPUs and the depth of
  see-through items, which is not kept. Rejected for now; it is the way to go if overdraw makes the sum dear.
- **Marching the fog** (steps along each line, with the lamps' shadows, for shafts of light). The real thing and many
  times the cost. Left out; the closed form is what it would give in even air with nothing in the way.
- **Tie the halo to the fog's density.** Physically one thing, but a scene may want fog and plain lamps, or a halo in
  clear air around a magic light. Rejected; a program multiplies if it wants.
- **Add it in linear light, before the grade.** More correct under a filmic tone, and the background, which is not
  graded, would then need grading or differ from surfaces at the halo's edge. Rejected.
- **A reach of its own for the halo.** One more number; the lamp's reach is where its light ends. Left out.

## Consequences

- A scene with a halo draws one item more on a GPU and is copied once a frame to add it; every pixel pays two
  arctangents per lamp with a halo that its line passes.
- The first frame with a halo takes one mesh handle of the renderer when no surroundings were added before.
- A see-through item's own halo is laid over the halo behind it by its alpha, as fog is.
- A camera that sees along parallel lines has no halos.
