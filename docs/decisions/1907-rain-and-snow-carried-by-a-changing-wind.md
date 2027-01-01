# 1907. Rain and snow drift by the way a changing wind has come

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** standard library, std.gfx3d
- **Spec rules:** std.gfx3d.155 ([std-gfx3d](../spec/std-gfx3d.md))

## Context

Drops and flakes are made from their numbers each frame, and their place was
`wind * time`. A wind that changes moves all of them by the change times the
whole of `time`: ten minutes in, a small gust throws the snow metres sideways
(kksimp/ail#3588).

## Decision

One field, `Scene.blown Vec3?`: how far the air has gone since `time` was 0, in
the wind's own units. Rain and snow take their share of it as they take their
share of the wind. `none` keeps `wind * time`, so a program with a steady wind
changes nothing.

## Rejected alternatives

- A field each for rain and snow: a program would have to know each one's share.
- The renderer adding up the wind itself: a scene is a plain value and a frame
  would then depend on the frames before it, which `render_to` and tests rely on
  not happening.
