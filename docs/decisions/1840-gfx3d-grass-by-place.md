# ADR 1840: one picture says what kind of grass grows where

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.132
- Amends: [ADR 1807](1807-gfx3d-grass.md), [ADR 1822](1822-gfx3d-ground-under-grass.md)

## Context

The Living Chronicle wants lush grass by streams and dry grass on slopes in
one meadow, following water, shade, trodden ground and season. A field had
one kind of grass; two fields side by side meet in a line. It also asked for
no soil at the feet of someone looking down.

## Decision

- **A second picture on the ground, `growth`,** beside the cover: tufts,
  density, dryness, height, a byte each. The game paints it from what it
  knows. The cover keeps its meaning.
- **A blade reads one pixel, moved aside by its own hash,** not a mean of
  four: a border is a mix of two kinds of blades, not blades of a middle kind.
  It reads up to 1 unit aside, most blades much less, so the border of a
  coarse picture looks as natural as a fine one's. Half a pixel aside, as
  first drawn, left a hard line.
- **Dry grass is more than a colour:** seed heads on the tallest blades close
  by, straw and more soil on the ground, both from the same picture. Close
  by straw looked like strips of paper: its blades are a third narrower,
  differ two and a half times as much in brightness, and three in eight are
  broken half the way up.
- **The ground's part is worked out once,** in `Ground.state`, when the
  ground is made, so a pixel reads one picture and not two.
- **Dry ground ends sharply at a path.** With a soft edge the item's green
  showed between straw and path, or the straw turned the path red.
- **`blend` comes in with distance, from `reach` on.** Taken from half the
  reach on, the ground just past the last blade was browner than the blades:
  a step.
- **Low blades at the feet** are extra blades with their own numbers after
  the square's, within 3.5 units.
- **Short grass shades its ground less and lies over more,** so a mown place
  does not open into dark gaps.

## Consequences

Pictures made at new places cost a new ground (`renderer.set_ground`); the
512 by 512 pictures of the demo take 53 ms.

## Rejected alternatives

- **A field for each kind.** Borders are lines, and each costs its squares.
- **More channels in the cover.** Its colour is in use as a tint.
- **Kinds as numbered settings (a table of eight, an index a pixel).** Kinds
  would not grade into each other, and dryness in summer is a grade.
