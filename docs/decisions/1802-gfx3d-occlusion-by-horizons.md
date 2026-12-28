# ADR 1802: ambient occlusion by horizons in std.gfx3d, opt-in, in the pass that is there

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.91

## Context

The ring of std.gfx3d.45 counts every place that rises in front of a pixel's
surface, by how near it is. A chin 5 cm in front of a neck, a brow over an
eye socket, counts as a wall, and a game turned `Occlusion` off because faces
at 1 m went black there (issue 3304). Issue 3460 asks for XeGTAO's method,
which follows the horizon around each pixel, in its place.

## Decision

`Occlusion.horizon bool = false`. With it the wide shade is found from
horizons: along two lines through the pixel, the highest thing within
`radius` each way, and from the two the share of the sky's light that still
reaches the surface, weighted by the cosine (Jimenez, Wu, Pesce and Jarabo,
"Practical Real-Time Strategies for Accurate Indirect Occlusion", 2016).

- **In the pass that is there.** The same push block (one float more), the
  same depths, the same share picture, the same 4 by 4 mean, `half` and the
  contact shade. One shader holds both and branches on the block, so no
  pipeline is added and a scene without it runs the code it ran.
- **As many reads**: 2 lines, 4 places each way, 16 depths, as the ring has.
  The 16 turns of a 4 by 4 block give 32 directions after the mean.
- **Places closer together near the pixel**, at the square of their share
  of the reach, where creases are.
- **Divided by the open value.** A line's light with nothing above the
  surface is more than 1 for a surface that leans from the eye; only the
  mean over every direction is 1. With two lines a pixel that sum is not 1,
  and a share cannot be kept above 1 in the picture, so each pixel's lines
  are divided by what they would give when open. A flat surface then has no
  shade at all, at any angle.
- **Opt-in.** Pictures of scenes that use the ring stay as they are.
- **A colour can be gathered on the same walk.** The near bounce of
  ADR 1805 follows the same horizons; `crease_horizon`, `horizon_shade` and
  the Metal loop read one place a step, where a colour read can be added.

Written from the paper's formulas. XeGTAO (Intel, MIT) was read as a
reference; none of its code is used, and it has no noise removal pass here:
the 4 by 4 mean does that.

## Rejected alternatives

- **In place of the ring.** Changes every picture with occlusion; the ring
  is stronger in tight creases, which some scenes want.
- **XeGTAO as published**: its own depth pyramid, three passes and a
  spatial filter, 9 to 18 reads times 2 to 9 lines. More passes than the
  three the frame has, and its filter does what the 4 by 4 mean does.
- **The plain sum of the lines** (the paper's form). Right in the mean,
  but with two lines a pixel a leaning floor lost 1.5 percent of its light
  everywhere, since shares above 1 cannot be stored.
- **A thickness guess for thin things** (the paper's and XeGTAO's). Needs
  a tuned constant a scene; left until a scene shows the need.
- **A switch a face** (issue 3304's opt-out). Later, with the finishes
  table.

## Consequences

- A thing within `radius` in front of a wall still shades the wall beside
  it: the depths do not say how thick it is.
- The shade is lighter than the ring's in shallow folds by design, and
  about as strong in a square corner.
- Cost is that of the ring plus about 40 arithmetic operations a line. What
  the shade adds to the test world, in milliseconds of the card's time:

  | | RTX 3070, 1920x1080 | RTX 3070, 2560x1440 | M2, 1920x1080 | M2, 2560x1440 |
  |---|---|---|---|---|
  | Ring | 0.40 | 0.71 | 1.88 | 3.81 |
  | Horizons | 0.42 | 0.71 | 2.30 | 4.46 |
  | Ring, `half` | 0.19 | 0.31 | 0.75 | 1.73 |
  | Horizons, `half` | 0.19 | 0.31 | 0.80 | 1.87 |

- **Which to use** (2026-12-28, after a game's six villagers at 1 and 4 m):
  the ring for wide scenes seen from afar, `horizon` for faces and anything
  close. The ring still darkened eye sockets, necks and hairlines at 1 m with
  a `radius` of 0.14; `Occlusion(radius: 0.5, strength: 0.6, horizon: true)`
  left them clean.
