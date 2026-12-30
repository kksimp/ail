# ADR 1851: clouds with volume

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.141, std.gfx3d.124
- Amended by: [ADR 1879](1879-gfx3d-clouds-a-quarter-a-frame.md)

## Context

The clouds of [ADR 1832](1832-gfx3d-cloud-shadows.md) shade the land but are not
in the sky. The sky's own clouds (std.gfx3d.72) are painted once: they are flat,
stand still, and lie elsewhere than the shadows (issue 3464).

## Decision

**One new number, `Clouds.thick`, on the clouds that are there.** The picture,
the cover and the drift that shade the land also say where the heaps stand, so
each shadow lies under its own cloud.

**The shape is the picture, a height and a noise.** The picture gives the ground
plan and how high each heap rises; one noise with depth, 0.25 MB, made once on the
processor, eats at the edges. Both are read twice at most for each place.

**A small picture, a third of the width.** Clouds are soft, so a ninth of the
sight lines is enough once 3 by 3 texels are smoothed together. It is worked out
without the solid items, so their edges stay sharp: each pixel of the frame
decides by its own depth how much of the clouds lies before it.

**Long steps in clear air, short ones in a cloud.** Forty even steps left a
weave of dots, since a step was longer than the lumps. The walk goes on in long
steps until there is cloud, goes back to where it began and takes short ones.
With 72 as the most the picture does not differ visibly from one with 600.

**`cover` means the same share of sky as for flat clouds.** A thick layer seen at
a slant hides far more than its ground plan. With `thick` the plan shrinks, for
the shadows too, so a game that turns the volume on does not retune.

**A low sun colors the ambient light on the clouds.** A game's ambient light is one
color, mostly blue, and in the evening it left the clouds mauve in a golden sky.

**Toned and dithered as the frame is**, or the soft sky would show steps.

## Rejected alternatives

- **Several noises with depth and a weather map**, as in published game engines:
  more memory and more reads for detail the small picture does not hold.
- **Half the width.** More than twice the work for no gain that shows in motion.
- **Drawing them into the surroundings' picture.** No drift, no mountain in a
  cloud, and all six sides are made again when they move.
- **Reading the frame's depths in the small picture.** Halos around items against
  the sky, and the walk could not be spread over frames later.
- **Working out one pixel in 16 a frame.** Left for later, if the times ask for
  it: it needs the frame before and shows trails behind what moves.

## Consequences

Any scene with `thick` runs the frame in parts, with the depths kept, as ambient
occlusion does. Particles and other see-through items are drawn over the clouds.
On the RTX 3070 the clouds cost a frame 0.3 to 0.4 ms at 1920x1080 and 0.7 ms at
2560x1440.
The sides of a live environment ([ADR 1845](1845-gfx3d-live-environment.md)) hold
them too, so a car mirrors them: at most 0.1 ms a side there on the same card.
Published values for the light through clouds (two lobes of scattering, more
light than the straight way lets through) are used as formulas; no code is
taken from elsewhere.
