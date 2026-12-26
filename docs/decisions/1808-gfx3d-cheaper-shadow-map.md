# ADR 1808: the shadow map draws less

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.96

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

## Rejected

- **A list of draws for each square:** records written up to once a square,
  for the same triangles drawn.
