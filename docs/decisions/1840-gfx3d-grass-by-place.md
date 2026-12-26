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
- **Grass far off and straw lie over the ground by share** (`GroundColor`):
  they take the brightness of the ground's lit colour, not its hue. As a
  multiple of the ground, which ADR 1822 used, the colour was right only on
  ground of the colour `far`; on brown or grey ground straw turned violet.
  Light of a lamp's own colour is lost on what lies there; that is rare.
- **Only a blade's foot reads the ground's colour,** at its two lowest
  points, four words of the state picture. The rest of the blade goes by the
  one pixel of `growth` it has read. The pixel shader reads the state in
  place of the cover, as many words as before.
- **The ground's part is worked out once,** in `Ground.state`, when the
  ground is made, so a pixel reads one picture and not two.
- **Dry ground ends sharply at a path.** With a soft edge the item's green
  showed between straw and path, or the straw turned the path red.
- **`blend` comes in with distance, from `reach` on.** Taken from half the
  reach on, the ground just past the last blade was browner than the blades:
  a step.
- **Low blades at the feet** are extra blades with their own numbers after
  the square's, within 3.5 units.
- **Two blade shaders on the card.** One for fields whose ground has a
  `growth`, and one without that code, both made when a scene first has grass. A
  field without a picture paid 0.07 to 0.10 ms at 1440p on an RTX 3070 for the
  code it skipped.
- **Short grass shades its ground less and lies over more,** so a mown place
  does not open into dark gaps.
- **Each ground has its own place in the buffer.** A world of plots that
  follow the player sent all 16 again, 5.3 MB, for each new one: 3.9 ms of the
  frame on a cloud box, 0.14 ms with only the new plot's 321 KB
  (`tools/job3d/plots.ail`). A place let go rests two frames, so the frame
  the GPU still draws keeps its words and nobody waits.

## Consequences

Pictures made at new places cost a new ground (`renderer.set_ground`); the
512 by 512 pictures of the demo take 53 ms.

## Rejected alternatives

- **A field for each kind.** Borders are lines, and each costs its squares.
- **More channels in the cover.** Its colour is in use as a tint.
- **Kinds as numbered settings (a table of eight, an index a pixel).** Kinds
  would not grade into each other, and dryness in summer is a grade.
