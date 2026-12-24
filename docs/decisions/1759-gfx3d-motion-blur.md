# ADR 1759: motion blur comes from the camera's two views and the depths

- Status: Accepted
- Date: 2026-12-24
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.80

## Context

A game asked for light motion blur in camera turns, switchable, for where it
runs at 30 frames a second on Macs of the M1 class. Off must cost nothing
and draw the same bytes. It is a library call, not syntax.

## Decision

`Scene.motion Motion?` with `amount`, `most` and `cut`. The renderer keeps
the camera matrix of the last frame drawn with it. One pass over the whole
frame, after smoothing over frames and before eye adapting and the look, on
the CPU, Vulkan and Metal alike:

- A pixel's streak is found from its depth: the point it shows is put
  through the camera matrix of the frame before, with the 16 numbers
  smoothing over frames already works out. No item carries a place of the
  frame before, so an `Instance` and its record on the GPU do not grow.
- A pixel whose streak is under a pixel long is passed through to the bit.
  Others are the mean of themselves and 8 pixels along the streak, half
  before and half after.
- Each of the 8 counts by its own streak's length against this one's: a
  thing the camera goes about, which hardly moves on the screen, gives next
  to nothing to the streaks of the background beside it.
- When the camera matrix is the last frame's there is no pass at all, so a
  view that stands still costs nothing and is the plain frame.
- The streak is no longer than a share of the frame's height (0.03 by
  default) and 48 pixels, so 8 pixels never spread too thin and one frame of
  a sudden turn cannot smear the whole view.

## Rejected alternatives

- **A place of the frame before for every item**, to streak what moves by
  itself. Every item's record would grow by a matrix, on all three
  renderers, for an effect that was asked for camera turns.
- **Mix with the frame before** (a trail). It is nearly free but smears what
  stands still on the screen as well, lags behind the view, and it is what
  smoothing over frames takes pains to avoid.
- **Count every pixel along the streak the same.** A sharp thing in front
  would spread into the background streaking past it.
- **Streaks at half size.** The pass only runs while the camera moves and
  passes still pixels through at one depth read; to be reconsidered with a
  measured cost on an M1.
- **A new keyword or block.** Nothing here needs syntax.

## Consequences

A scene without `motion` takes no new branch in any shader and draws the
same bytes. With it and a moving camera, Vulkan and Metal resolve the solid
items' depths as for ambient occlusion and draw one more pass: 9 depth reads
and up to 9 reads of the frame a pixel. An item moving by itself is sharp,
and streaks with the background if the camera turns. A program that cuts
from one view to another sets `cut` for that frame, as for smoothing.
