# ADR 1809: the gusts of the wind are settings of the scene

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.42
- Amends: [ADR 1692](1692-std-gfx3d.md)

## Context

Rule std.gfx3d.42 fixed how the wind gusts: 2.5 radians a second, 1.5
radians a unit along the wind, 35% of the push coming and going. That puts
gusts 4.2 units apart, which suits a potted plant and not a meadow: a game
with trees and fields wants about 18. Grass
(ADR 1807), moving cloth (`std.chains`, ADR 1803) and wind for each vertex (issue 3470) all
need the same gusts as swaying items, or a coat and the grass beside it lean
at different moments.

## Decision

- **`Scene.gusts`, a `Gusts(speed:, ripple:, share:)`,** `none` by default,
  which is the numbers the rule had. A scene without it draws the pictures
  it drew before, to the bit where the clock is 0 or more.
- **`Scene.gust(p)`** is the gust at a place, a share without a unit. What
  the wind moves reads it, or the three numbers, and nothing keeps its own.
- **`ripple` counts in tenths (up to 6.3) and `share` in hundredths,** on the
  CPU too, so that every renderer draws one thing.
- **No new place in an item's record.** A GPU's vertex shader has the
  record's clock and nothing of the frame (Vulkan's push constants are full
  with two matrices). The clock's float carries the two numbers when they
  are not the usual ones: it is then under 0, less the clock's place in its
  turn and less 8 times a code (`Scene.gust_clock`). At the largest code the
  phase is still held to 0.004 radians.

## Consequences

- With gusts of its own, or with a time under 0, a swaying point may differ
  from before in the last bits; nothing else changes.
- The shaders decode the clock for every vertex of every item: a floor, two
  divisions and four mixes more. Not measurable beside the rest.

## Rejected alternatives

- **A frame block for the vertex shader on Vulkan.** A new binding in every
  mesh pipeline and its shadow twin, for three numbers.
- **Three more floats in each item's record.** 12 bytes an item every frame
  for numbers that are the scene's.
- **Leaving the numbers fixed and scaling the world.** A game cannot scale
  its meadow.
