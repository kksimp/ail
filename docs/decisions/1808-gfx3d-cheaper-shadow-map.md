# ADR 1808: the shadow map draws less

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.96, std.gfx3d.103, std.gfx3d.104

## Context

kksimp/ail#3479: in a wooded view on an M2 the shadow map takes 2.6 ms of a
frame. With `shadow_steps` (std.gfx3d.43) every square was drawn with every
caster within `shadow_reach`, so a tree 30 m away went through the vertex
shader once for each square, though only the farthest one shows it.

## Decision

- **Each square draws only what lies over it** (std.gfx3d.96). A caster is
  over a square when its box, seen along the light, reaches into it, so what
  stands between the square and the sun counts however far off it is. The
  casters of a draw are ordered by the nearest square they reach, and each
  square draws the first of them: one set of records, no more draws. The
  cells of items (std.gfx3d.11) answer for a cell wholly beside a square.
- No setting: the picture is the same.
- **`Instance.shadow_mesh`** (std.gfx3d.103): the map draws that mesh in
  place of the item's, always solid. A wood's cut-out leaves are the dearest
  thing in the map and a shadow's edge is several texels soft, so a few
  closed lumps give much the same shadow for a fraction of the triangles.

- **`Light.shadow_turns`** (std.gfx3d.104): the farther squares are drawn in
  turn, each held one read as drawn by scaling and moving the farthest
  square's place, so no shader changes. The map's direction of the sun is
  held for about 0.05 degrees under a high sun (less by the square of the sine of
  its height, since a low sun's long shadows would jump), so a slowly moving sun
  still saves; off by
  default, since a mover's shadow far off is late.

Timed with `tools/job3d/woods.ail` 500 (shadow map / whole card, ms):

| | M2, 1920x1080 | RTX 3070 |
|---|---|---|
| no squares' own casters (`AIL_3D_SQUARE_CULL=0`) | 2.41 to 2.53 / 4.76 to 4.99 | 0.70 / - |
| this | 1.41 / 3.75 | 0.61 / - |
| with lumps | 0.14 to 0.15 / 2.47 to 2.55 | 0.47 / - |
| with turns | 0.82 to 0.91 / 3.20 to 3.67 | 0.52 / - |
| lumps and turns | 0.17 / 2.50 | 0.44 / - |

The pictures with and without the squares' own casters are the same on both.
At 2560x1440 on the M2: plain 1.41, sun moving by day 1.53, the same with
turns 1.02, a low sun moving (5 degrees) with turns 2.32. The low sun's cost
is its long shadows: each square then holds many more casters (at 5 degrees
173, 401 and 864 of the 500-tree wood's, against 23, 153 and 837 at 45), and
the far squares are held for less.

What turns change in a picture, measured on the CPU-run GPU (lavapipe), 320 by
320, every frame against the same frame with no turns: a walking or running
figure in the farthest square leaves at most 12 pixels of 102400 different, by
up to 63 levels, on the edge of its shadow. A creeping sun leaves up to 1181
(about 0.6% on average) different, by up to 50 levels, along shadow edges,
which is the held direction.

## Rejected

- **An item that only casts** (the smaller step the issue offered): the
  program would keep twice the items in step, and each is placed and culled.
- **Cut-outs in the shadow mesh:** the see-through test is the cost this is
  there to drop.
- **A list of draws for each square:** records written up to once a square,
  for the same triangles drawn.
- **A sun direction for each held square:** reading it needs a rotation per
  square in every shader that reads the map; one held direction for the map
  needs none.
