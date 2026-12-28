# ADR 1882: a picture reads the rain's cover as the picture before drew it

- Status: Accepted
- Date: 2026-12-28
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.85
- Amends: [ADR 1782](1782-gfx3d-rain-cover.md), [ADR 1880](1880-gfx3d-grass-shadow-by-the-pixels.md)

## Context

[ADR 1880](1880-gfx3d-grass-shadow-by-the-pixels.md) took the shadow map out
of the points of a clear picture's blades, so that on Apple's chips the main
pass need not wait for it. In rain and snow the wait stayed: falling drops,
their rings and blades under snow read the cover, a square of the same
picture's map, by point, because it says where they are or how tall. They
can't hand that on to their pixels.

## Decision

The cover is drawn into one of two drawings in turn, and a picture reads the
other, which the picture before made, with the place its square had then
(`Scene.turn_cover`). What stands still is covered the same; what moves takes
its dry place with it one picture later. A picture reads its own:

- when no picture before made one: the first with rain, snow or wetness;
- when the square's size or shape changed;
- when its middle went more than `COVER_STRIDE`, a sixteenth of its width (4
  units of 64), since: a camera's jump;
- with `RainCover.late` false, for single pictures of unlike scenes.

All three renderers follow the rule, so they still agree with each other. On
Metal the drawings are two textures, since the order Metal keeps is by the
whole texture; on Vulkan they are places in the buffer its map is copied to;
the processor's renderer keeps the square's depths. They are made with the
first cover that is on, 8 MB on a GPU. With the cover out of the way, the
points of blades in rain and snow leave the sun's shadow to the pixels too,
so on Metal no point of any picture that follows another reads what its own
picture draws (`tools/check-msl.py`).

## Consequences

- With nothing moving, a picture is the same as with its own cover: to the bit
  on Metal by its sums and on the processor; on Vulkan one pixel in 65,536 of
  a snowy scene was one level off, since the two drawings lie at different
  places in one buffer and the place asked for rounds differently.
- With only the camera walking through a street under roofs and trees, 43 of
  57,600 pixels differ in rain, the most by 7 levels, and 57 in snow, by 14.
- With a gate 4 units wide sliding half a unit in a picture, 1,340 of 65,536
  pixels differ for that one picture in rain, the most by 47 levels of 255, and
  1,377 in snow, the most by 181: the strip that was covered and is no longer.
- What it saves on an M2 isn't measured yet; `AIL_LATE=0` in
  `tools/job3d/rain.ail` draws the same scene with each picture's own cover.

## Rejected alternatives

- **The pixels look the cover up**, as for a blade's shadow: a drop's point
  must know where the drop lands, and a blade's how tall it is.
- **The whole shadow map a picture late**: the sun's shadows would trail what
  moves, which shows far more than a dry place does.
- **Three drawings**, for a picture two behind: the one before is done by the
  time the points of the next start.
- **Draw the cover only when something moved.** A step of its own, if one
  drawing proves dear on the M2.
