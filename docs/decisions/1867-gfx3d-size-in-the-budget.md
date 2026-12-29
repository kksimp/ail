# 1867. Late frames cost the picture's size first, then its detail

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.148, std.gfx3d.107 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

The budget of `std.gfx3d.detail` ([ADR 1815](1815-gfx3d-detail.md)) lowers the detail quality when frames run late.
That makes fewer points. On a weak card at a large window it is mostly the pixels that are slow, and less detail saves
little. Since [ADR 1841](1841-gfx3d-smaller-picture-in-turns.md) a frame can be drawn smaller and enlarged without making anything in
play.

## Decision

`d.set_sizes(factors)` gives the budget the sizes it may use, and the program writes `d.shrink()` to `Scene.shrink`.
There is one budget and one judgement every half second, as before; it now has a ladder:

1. Detail above what the scene asks for (quality over 1) goes first. The player loses nothing that was asked for.
2. Then the size, one factor at a time.
3. Then the detail under 1, down to 0.5.

Up goes the same way in reverse. Three rules keep it from going to and fro:

- **A smaller size that shortens the work by less than a tenth is given back**, and the detail is next: the points or
  the program are what is slow. The size is left alone for 30 seconds, doubled each time up to 300.
- **A larger size is tried after 10 seconds with room**, not 3, since the eye sees it more than a change of detail. With
  the work known it is not tried at all while what it cost when it was left says that it will not fit.
- **One that does not hold is taken back** and not tried for 30 seconds, doubled each time up to 300.

`d.at_least()` says that frames are late with nothing left that helps. The game may offer a lower level or a slower
pace; AIL changes neither.

This found that the budget's own wait after a rise that failed was never doubled, against std.gfx3d.107: ten minutes at
the edge tried a finer detail every 30 seconds. It now waits 30, 60, 120, 240 and 300.

## Rejected alternatives

- **A second controller for the size.** Two that judge the same frames answer each other's changes, and both swing.
- **Detail first, then size.** Lost detail is seen for as long as it is gone. A picture 1.25 times smaller and enlarged
  with sharpening is hard to tell from the full one, and gives a third of the pixels back.
- **Any size in between.** Each size keeps pictures of its own, made while loading. A size nobody prepared would stop
  the game to make them.
- **On by default.** A program that does not write `Scene.shrink` would wait for a saving that never comes.
- **Lowering the level.** It changes shaders and the look at once ([ADR 1864](1864-gfx3d-quality-levels.md)).
