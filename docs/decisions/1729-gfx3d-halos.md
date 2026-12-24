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

- As first built (see the amendment below for what replaced these): a scene with a halo drew one item more on a
  GPU and was copied once a frame to add it, every pixel paid two arctangents per lamp, the first frame with a halo
  took one mesh handle, and a see-through item's own halo was laid over the halo behind it.
- A camera that sees along parallel lines has no halos.

## Amended 2026-12-23: a quarter-size pass

Measured on an RTX 3070 in a 20,576-item world at 1920x1080 with 16 lamps, the halos in the lamps' fragment shader
cost 2.0 ms of GPU time and 4.2 ms of the frame: the two arctangents ran for every lamp at every lit pixel, and the
background item made the renderer copy the scene every frame. Decided by: AI (delegated, ADR 0076), on the
coordinator's request to make them as cheap as the shafts of light (ADR 1732).

- The halos are a pass of their own, as the shafts are: summed for one pixel in each 4 by 4 into a small picture
  with the sight line's length, then spread over the frame by the four texels around each pixel, weighted by
  `shaft_fit`, and added. The CPU renderer does the same, so the pictures still match.
- A lamp is worked out only where the sight line enters its reach (a branch before the arctangents), and not at all
  when its strength times `halo` is under `HALO_LEAST`.
- The line ends at the solid surface the pixel shows or at the far end of sight, so the pass covers the background
  and the sky: the extra item, its mesh handle and the scene copy are gone, and so is the halos' code in the lamps'
  shaders.
- They are added after ambient occlusion, which no longer darkens the glowing air, and before the see-through
  items, which no longer gain a halo of their own for the air in front of them.
- A lamp's size in the glow is at least half a texel of the small picture at its distance, with its middle as much
  dimmer: without that a far halo, narrower than a texel, flickers as the camera moves.

Rejected: keeping the sum per pixel and only skipping lamps (still every lamp near the line at every pixel, and the
copy stays); the shafts' 5 by 5 spread for halos too (it blurs a small halo over 16 pixels); one small picture for
shafts and halos (they need different spreads, and four numbers do not hold a color, a share and a distance).
