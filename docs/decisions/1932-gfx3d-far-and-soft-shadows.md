# ADR 1932: far shadows and soft edges

- Status: Accepted
- Date: 2027-01-01
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.158, std.gfx3d.159

## Context

kksimp/ail#3466: the shadow steps end at `shadow_reach`, so far woods and hills
are evenly pale, and a shadow's edge is the same width at a pole's foot and at
its end.

## Decision

- **Far shadows are one more square of the same map** (`Light.far_shadows`, a
  reach). The shaders already pick the first square a place lies in, so no
  shader changes, and reading it costs what the last square cost. It takes a
  quarter of the map, and `shadow_steps` is one less.
- **It is drawn every 32nd frame**, and when the sun, the camera or the layout
  asks for it, not for each moved or added thing: at hundreds of units a late
  shadow is not seen.
- **Soft edges are percentage-closer soft shadows** (NVIDIA, 2005; no code
  taken): find what casts, take the edge's width from its distance, then the
  share over that width. Both lookups are regular grids, turned by the pixel's
  place in a 4 by 4 pattern, so that the CPU's and the GPUs' pictures agree.
  Where no caster is found the hard lookup answers, so nothing thin is lost.
- Both are off by default; at 0 a frame pays nothing.

## Rejected

- A separate far map of its own size, as the issue suggested: another texture,
  copy and descriptor in three renderers, and one more read in every shader,
  for sharper far shadows. A later change if a quarter proves too coarse.
- A random or rotated disc of samples: noisier, and CPU and GPU would differ.
- A mip chain or a distance field for the search: a pass per frame that a
  scene pays for even where nothing is soft.

## Costs and limits

- The edge reaches 16 texels at most each way, small near the eye.
- A penumbra pixel reads 25 texels to search and 100 for its edge; a lit one
  25 more than before. Not timed on a card yet.
- The far square's casters are culled and recorded every frame though it is
  drawn seldom.
