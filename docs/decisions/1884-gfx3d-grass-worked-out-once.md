# ADR 1884: on Metal a blade of grass is worked out once, not for each of its points

- Status: Accepted
- Date: 2026-12-28
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.95 (no change: the picture is the same)
- Amends: [ADR 1807](1807-gfx3d-grass.md), [ADR 1881](1881-gfx3d-grass-in-a-few-draws.md)

## Context

On an M2 at 1080p, a field with shadows took 6.3 ms from picture to picture,
4.4 of it for its blades: 2.9 in the vertex stage, 1.2 in the pixels and the
rest idle. Each of 2.7 million points worked out its whole blade again:
place, ground, tuft, light, colors. A third of them belong to blades that then
draw nothing. The points also read the shadow map, so they waited for it, and
it for the pixels of the picture before.

## Decision

Where the sun has shadows, a compute pass before the main pass works out each
blade once and writes those that are drawn. A blade is 10 words and 3 for each
pair of its points: root, tip, side, width, its place in the shadow map, and
each pair's color in the sun and out of it. The vertex stage bends the blade;
the pixels look up the root's shadow. Three indirect draws take the counts from
the card.

Each square's blades have their own part of the buffer. A short step then
counts the blades of the squares before each one, and a point finds its blade
from these counts. So blades are drawn in the program's order: of two equally
far the first is seen, and it must be the same one in every picture.

Only weather that differs by place (`Scene.grass_weathered`) makes the compute
pass read the shadow map, for what lies under a roof.

Without shadows each point works out its blade, as before, with the same code.

## Consequences

- On the M2 at 1080p, from picture to picture: 6.3 to 5.7 ms; with a growth
  picture 7.3 to 6.0; looking down from near by 6.1 to 4.9; in snow 6.4 to 5.5.
  One picture alone is 0.5 to 1.1 ms faster.
- About 2,200 of 2 million pixels are another color, some 120 by more than one
  level of 255. Nothing changes in a view at rest.
- The compute pass and the vertex stage work while the picture before is still
  in its pixels. So the card's time, which adds the shadow map's and the main
  part's, counts that twice: compare pictures by the pace.
- The words take up to 45 MB for 660,000 blades, on the card alone, in one
  buffer.
- `AIL_3D_STAGES=1` prints the pass as `work`.

## Rejected alternatives

- **Fewer words**: height and lean in 16 bits moved points by a hundredth of a
  pixel, and with colors of 10 bits one pixel in ten changed, one in forty by
  more than a level.
- **The shadow looked up in the compute pass or by the points**: both wait
  for this picture's map again.
- **The pixels looking up the shadow with each point working out its blade**
  (ADR 1880's plan): the points then have two colors to work out. 0.3 ms better
  in one field, 0.3 ms worse with a growth picture; one game gained 2 ms.
- **Blades one after the other as the card finishes them**: 10 to 33 pixels of a
  view at rest changed from one picture to the next, and the same frame drawn
  twice was up to 20 levels apart.
- **A list of the blades drawn**, written by a third step: up to 0.1 ms more.
- **Two buffers in turn**, so that a picture's blades wait for none: 0.03 ms
  less at most, for 45 MB.
- **32 blades that count themselves**, not 256 that wait for each other: less
  work, but a picture then began only when the one before was done, and the pace
  was 0.3 to 0.9 ms worse. Why is not known.
- **The compute pass without shadows too**: 2.9 to 3.1 ms from picture to
  picture, though one alone took 4.0 ms and not 4.8.
- **Mesh shaders**: no buffer to write, but each blade would still be worked out
  while the main pass runs.
- **The same on Vulkan**: not measured; an RTX 3070 draws the field in about 1 ms
  at 1440p.
