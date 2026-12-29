# ADR 1882: a picture reads the rain's cover as the picture before drew it

- Status: Accepted
- Date: 2026-12-28
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.85
- Amends: [ADR 1782](1782-gfx3d-rain-cover.md), [ADR 1884](1884-gfx3d-grass-worked-out-once.md)

## Context

An Apple chip works on the points of one picture beside the pixels of the
picture before, unless the points, or a compute pass before them, read what
their own picture draws. [ADR 1884](1884-gfx3d-grass-worked-out-once.md) took
the shadow map out of the way for grass in clear weather. In rain and snow the
wait stayed: falling drops, their rings and the pass that works out blades
read the cover, a square of the same picture's map, because it says where they
are or how tall. They can't hand that on to their pixels.

On an M2 at 1080p, from picture to picture, a version that read no cover at
all took 3.99 ms in place of 4.68 in a street with rain and grass, 3.39 in
place of 4.19 with falling and lying snow, and 5.06 in place of 5.50 in a field
under snow. That is the most there is to save.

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

The cover ends where this picture's own square ends, not where the older one
does (`ShadowStep.ahead_x`), as long as the camera went no more than 3 texels
(0.19 of a unit with a square of 64) in a picture: a walk looks the same.

All three renderers follow the rule, so they still agree with each other. On
Metal the drawings are two textures, since the order Metal keeps is by the
whole texture; on Vulkan they are places in the buffer its map is copied to;
the processor's renderer keeps the square's depths. They are made with the
first cover that is on, 8 MB on a GPU. So on Metal no point and no blade of
any picture that follows another waits for what its own picture draws
(`tools/check-msl.py`). Snow without a `rain_cover` has no cover to read and
waits for nothing either.

## Consequences

- With nothing moving, a picture is the same as with its own cover: to the bit
  on Metal by its sums and on the processor; on Vulkan one pixel in 65,536 of
  a snowy scene was one level off, since the two drawings lie at different
  places in one buffer and the place asked for rounds differently.
- With only the camera walking through a street under roofs and trees, none of
  230,400 pixels differs, in rain or in snow. Before the cover ended at the
  picture's own edge a camera's larger step changed 43 to 57 of 57,600.
- With a gate 4 units wide sliding half a unit in a picture, 1,340 of 65,536
  pixels differ for that one picture in rain, the most by 47 levels of 255, and
  1,377 in snow, the most by 181: the strip that was covered and is no longer.
- On an M2 at 1080p, middle of seven rounds, from picture to picture: a street
  with rain and grass 4.68 to 4.00 ms, with falling and lying snow and grass
  4.20 to 3.58, with rain and no grass 1.19 to 1.03, a field under snow 5.45 to
  5.04; in dry weather nothing (3.71 and 3.70). That is all there was to save
  in rain and grass, and most of it in snow. At that size 4 to 17 of 2,073,600
  pixels of the street are one level off while the camera walks.
  `AIL_LATE=0` in `tools/job3d/rain.ail` draws the same scene with each
  picture's own cover.

## Rejected alternatives

- **The pixels look the cover up**, as for a blade's shadow: a drop's point
  must know where the drop lands, and a blade's how tall it is.
- **The whole shadow map a picture late**: the sun's shadows would trail what
  moves, which shows far more than a dry place does.
- **Three drawings**, for a picture two behind: the one before is done by the
  time the points of the next start.
- **Draw the cover only when something moved.** Most of what reading no cover
  at all saves is saved without it.
