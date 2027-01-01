# 1919. Smoothing over frames stays sharp in motion

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.gfx3d
- **Spec rules:** std.gfx3d.70 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Amends:** [ADR 1745](1745-gfx3d-smoothing.md)

## Context

`Smoothing` made the whole picture soft while the view moved, so The Living Chronicle had it off and its far trees,
fences and grass flickered on a walk (issue 3657). The frame before was read as the plain mean of the four nearest
pixels, and that again in every frame, so each blurred the last a little more. Things that move by themselves left a
pale copy, as only the camera's own movement is followed.

## Decision

1. **The frame before is read by Catmull and Rom's curve**, twelve of the sixteen pixels around the place (the four
   corners weigh next to nothing). This changes what `Smoothing()` draws in motion, for everybody who uses it.
2. **`Smoothing.still_within`**, 0 by default (no change): `keep` falls evenly to nothing as a pixel's place moves up to
   this share of the frame's height in one frame.
3. **`Smoothing.beyond`**, 0 by default (no change): nothing nearer than this many metres is mixed, all of `keep` from
   twice as far.

Metal writes the depths this needs out of its tiles, one sample a pixel, and grades a smoothed frame in the same pass.
Not with `Look.fringe`, which reads the finished pixels beside its own, so that it stays the same picture as the others'.

A walk past planks, a fence and thin trees, software Vulkan, 480 by 270, 12 frames, against the same frames drawn four
times as large each way and brought down. Root mean square in levels of 255; "flicker" is how that error changes from
frame to frame; sharpness 1 is the large picture's:

| | off the truth | flicker | sharpness |
|---|---|---|---|
| no smoothing | 2.65 | 3.32 | 1.02 |
| `Smoothing()` before | 8.11 | 4.81 | 0.67 |
| `Smoothing()` now | 7.87 | 4.77 | 0.77 |
| `keep: 0.85, shake: false, still_within: 0.004` | 5.05 | 2.76 | 0.91 |
| the same with `beyond: 10.0` | 4.90 | 2.68 | 0.94 |

So it takes some of the flicker for some of the truth, and is a choice for each game, not a default. The game's own
timing of this code: 0.5 to 0.6 ms at 1080p on an M2, 0.26 ms at 1440p on an RTX 3070.

## Rejected alternatives

- **All sixteen pixels.** The same picture to the eye; without the corners a GPU has the rest in five blended reads.
- **Movement of each item, kept in a picture.** It would follow people and doors too, for one more picture written in the
  main pass and the last frame's place of every item and joint. `beyond` cures what showed, for nothing.
- **`still_within` on by default.** It changes pictures of still views with `shake` least and fast ones most; a program
  that turned smoothing on to hide edges in motion would get less of it.

## Consequences

Rain and other see-through things have no depth and are still mixed with the solid surface behind them: streaks of rain
nearly vanish. A program turns smoothing off while rain falls.
