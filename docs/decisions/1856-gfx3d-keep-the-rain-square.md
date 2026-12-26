# ADR 1856: keep the rain's square of the map

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)

## Context

The square from above that keeps rain off (std.gfx3d.85) was drawn every frame
and followed the eye a texel at a time. A game measured it at 0.36 ms a frame
on an Apple M2 in its rainy scene. Most of what casts into it is houses and
trees, which stand still.

## Decision

The square's middle moves in steps of 4 m (less for a small square), a
renderer draws it again only when what casts into it changed, and posed bodies
are left out unless `RainCover.bodies` is true (std.gfx3d.143).

## Reasoning

- A change is seen, so a door or a cart is right at once and a still scene
  pays nothing.
- People walk in every frame of a town. Leaving them in would redraw the square
  every frame for a dry patch few notice.
- Rejected: drawing it again after a number of frames (a moved door stays
  wrong until then, and a still scene still pays); a second square for what
  moves (one more read for every wet pixel).
- Cost: the square no longer centres on the eye, so it covers up to 2 m less on
  one side; a swaying crown keeps the dry patch it had.
