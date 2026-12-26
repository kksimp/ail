# ADR 1782: rain cover in std.gfx3d is one more square of the shadow map, seen from above

- Status: Accepted
- Date: 2026-12-25
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.85

## Context

`Scene.wetness` wets everything that faces up, also the ground under a
porch (ADR 1719 says so). A game asked for covered ground to stay dry
(issue 3416, part 2 of its list): the same on the three renderers, off by
default and free for a scene without it.

## Decision

`Scene.rain_cover`. What casts shadows is drawn once more into the shadow
map, from straight above, into a square around the camera. A wet surface
looks its place up there, and its wetness and its puddle are multiplied by
how open to the sky it is.

- **A square of the shadow map, not a picture of its own.** The map, its
  pass, its shaders for depth alone, the copy the shaders read and the
  count over 2 by 2 texels are there on every renderer; the rain's square
  is one more entry in the list of squares to draw. No new picture, pass,
  pipeline or binding.
- **The last quarter.** With no lamp casting shadows the square has the
  whole last quarter, 1024 texels: 6 cm a texel at the default size. With
  lamps' shadows it has the 256 texels in the corner their squares leave
  free: 25 cm a texel. The sun gives up its fourth square, as it does for
  lamps.
- **Needs `Light.shadows`**, as lamps' shadows do: without them no map is
  drawn.
- **Moved a whole texel at a time**, so that dry edges do not creep as the
  camera moves.
- **Wetness and puddles are multiplied**, so everything that follows from
  them follows: darkening, shine, puddles, rings and what puddles mirror.

## Rejected alternatives

- **A depth picture of its own** (the issue's proposal, after an engine
  with a "rain blocker" pass; no code of it was read or ported). One more
  picture, pass and binding on three renderers for the same result.
- **Drawn again only when something moves.** The square is drawn every
  frame, with the sun's. Keeping it needs the list of what moved, which the
  renderers keep for lamps on one of them only; left until the cost shows.
- **A height map worked out on the processor** and handed over as a
  picture. Every renderer would have the same picture and a program could
  read it, but the triangles of everything near the camera would be drawn
  on the processor whenever the camera moves.
- **Covers given by the program as boxes.** Free to draw, but a game would
  have to describe its roofs twice.
- **Per-vertex wetness that dries and wets over time.** Needs storage for
  each mesh; a program can lower `wetness` slowly instead.

## Consequences

- With one sun square and no lamps' shadows, turning the cover on makes the
  sun's square a quarter of the map instead of all of it.
- What casts no shadow gives no cover, and what is see-through does not
  either.
- An item beside the sun's map (`Light.shadow_reach`) is not drawn into the
  rain's square; a reach of at least `size` keeps every cover in it.
- A cover less than `RAIN_BIAS` above the ground does not count.
- The program cannot read the square; rain that should stop at roofs is
  still the program's to work out.
- The cost is one more square of the shadow map each frame and 9 reads of
  it for each wet pixel.
