# ADR 1879: a quarter of the clouds in each frame

- Status: Accepted
- Date: 2026-12-28
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.151, std.gfx3d.141
- Amends: [ADR 1851](1851-gfx3d-clouds-with-volume.md)

## Context

The clouds with volume of ADR 1851 cost the RTX 3070 0.5 ms a frame at 1920x1080
and the M2 3.3 ms, over the 2.0 ms they were given there. Nearly all of it is the
walk along each sight line. Clouds change slowly: what one frame worked out is
right in the next, at another place of the picture.

## Decision

**A quarter a frame, moved along.** Each frame walks along one sight line in four
and takes the others from the picture before, from where that piece of cloud was
then. The distance that asks for is a guess, 0.15 of the way through the layer.
Clouds are far away, so what a wrong guess costs stays under a texel or two in the
four frames a texel lives; when the eye moves faster than that, the frame is worked
out whole.

**The quarter has a picture of its own, and a second pass fills the whole one.**
A graphics card runs neighbouring pixels in step, so one costly pixel among three
cheap ones costs as much as four. Apart they cost a quarter.

**No older values are mixed in.** A still view is exactly the whole picture, which
tests can ask for, and nothing drags a trail.

**The picture knows nothing of the solid items**, as before, so a hill that moves
out of the way uncovers clouds that are already there.

**The renderer sees for itself when to start anew**: a cut, a flash of lightning,
another size. A game that has to say so forgets it.

**On by default, `Clouds.quarters: false` for the rest.** At 640x360, driving and
turning, a pixel differs by 1.1 of 255 on average from the whole picture; the eye
sees slightly softer edges while it turns, and none when it stands.

## Rejected alternatives

- **A sixteenth a frame**, as published engines do. Tried: it differs by 2.5 to 4,
  the far clouds turn into rows of dots while the view turns, and it saves only the
  last tenth or so of the time.
- **Fewer steps or a smaller picture.** Both show in a still view, where players
  look at clouds.
- **Walking the lines that are new in view at once.** Exact, but the frames of a
  quick turn, which are the dear ones already, would cost the most.
- **Keeping each texel's distance** instead of the guess: another picture to write
  and read for a difference that does not show.

## Consequences

Two more small pictures: 2.3 MB at 1920x1080. A frame in which everything is new
costs what every frame did before. The software renderer is as it was.

## Measured

2026-12-28, 1920x1080, the lit world of `tools/job3d/world.ail` with a walking camera, middle of three runs, ms that the
clouds add to a frame (RTX 3070: the card's time; M2: a frame in a window):

| | every frame whole | a quarter a frame |
|---|---|---|
| RTX 3070, land in view | 0.52 | 0.20 |
| RTX 3070, sky alone | 0.21 | 0.14 |
| M2, land in view | 2.7 | 1.0 |
| M2, sky alone | 0.8 | 0.6 |

One frame of 61 was worked out whole, the first.
