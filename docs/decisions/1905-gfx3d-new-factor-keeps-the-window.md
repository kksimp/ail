# 1905. A new upscale factor keeps what has the view's size

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.gfx3d
- **Spec rules:** std.gfx3d.65 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

`view.set_upscale` marked the view as `view.resize` does, so the next `show` let go of everything on screen and made it
again. On Metal with MetalFX the shared surfaces have the view's size whatever the factor is, and in a window of the
program's own (Linux, and Windows when asked for) the window, its swapchain and the overlay do too. Making them again
cost a turn with no frame, as the host is asked for its window, and a long frame after it. The Living Chronicle, which
changes the factor in play, keeps the surfaces in its own copy of `std` and proposed the same here.

Before [ADR 1902](1902-gfx3d-picture-stays-while-resized.md) the picture was also lost at each change, as at a resize,
and on Windows for good.

## Decision

A new factor makes again only what has the scene's own size: the surface of a view that copies its frames, and the
shared surfaces of a renderer that cannot enlarge. Everything else stays, and the renderer draws the next frame with the
new number of pixels. Before the first frame there is nothing to let go of, so no `viewoff` is sent.

## Measured

Linux, lavapipe, the GPU's own window, 900 x 600, a new factor every 20 frames, `show` in ms (median), about 32 changes:

| | the change | the next frame | other frames |
|---|---|---|---|
| before | 0.8, no frame | 26.7 | 16.3 |
| now | 15.8 | 15.1 | 14.8 |
| `Scene.shrink` in its place | 14.4 | 13.5 | 13.7 |

## Rejected alternatives

- **Frames copied at the view's size too, enlarged by the program.** It would keep the surface, but each frame would copy
  more pixels, for a change that is rare.
- **Only advise `Scene.shrink` (std.gfx3d.133).** It keeps a set of pictures for each of at most three factors up to 2,
  and is the better choice for a factor that changes all the time. A settings menu uses `set_upscale`.

## Consequences

The renderer's own frame-sized pictures are still made again at a new factor, so with many effects the first frame stays
longer than the others. `set_scale` changes the view's pixels and still makes everything again.
