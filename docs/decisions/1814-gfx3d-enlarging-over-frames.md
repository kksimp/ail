# ADR 1814: enlarging over frames

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.105

## Context

`view.set_upscale(f)` (std.gfx3d.65, ADR 1737) draws fewer pixels and lets
the GPU enlarge each frame alone. An enlarger that also reads the frames
before can rebuild detail a single small frame does not hold, and smooth
edges while it does: MetalFX's temporal scaler on Apple GPUs. It needs what
the single-frame one does not: a camera shaken by part of a pixel each
frame, the depths, and for every pixel how far its surface moved since the
frame before. Issue 3477 asks for it on the M2.

## Decision

- One call: `view.set_upscale(f, over_frames: true)`, off by default, with
  `renderer.can_upscale_frames()`; where that is false the view enlarges as
  without. `view.cut()` makes the next frame take nothing from the ones
  before. `renderer.render_enlarged` gives the enlarged picture with no
  window, for checks and timings.
- What every such enlarger shares is in `std.gfx3d` with no GPU in it: the
  shake (`shake_at(count, places:)`, `shake_places(factor)`: 8 places for each
  view pixel under a drawn pixel), and the motion picture's meaning
  (`Scene.moved_block`, `moved_by`): two numbers a pixel, how far the surface
  there moved since the frame before, in pixels of the drawn size, right and
  down, without the shake.
- First step (this ADR's code): the motion picture holds the camera's own
  motion, worked out from the depths in one pass over the screen. A thing
  that moves by itself is not followed yet and can leave a trail. The frame
  goes to the scaler as the single-frame one gets it: finished, 8 bits a
  colour, 4 samples resolved.
- Smoothing over frames (std.gfx3d.70) is not done in a frame enlarged over
  frames: the scaler does that work.

## Rejected alternatives

- **A setting on the scene, as smoothing has:** the factor is the view's, and
  a second place for the same choice would let them disagree.
- **Turning it on wherever it can be:** it can smear what moves; a game
  chooses it after looking.
- **The motion of every item drawn in the main pass into a second colour
  picture:** every lit shader version and vertex function would carry last
  frame's matrices for every scene. Only what moved will be drawn again, into
  the motion picture alone (next step).
- **A scaler of our own in place of MetalFX:** the enlarger for all cards is
  FSR 1 (ADR 1810), which reads one frame; a temporal one of our own is a
  large piece of work that Apple's already does on its GPUs.

## Consequences

- Still to come, each measured first: the motion of things that move, and a
  frame drawn with one sample a pixel for the scaler, which is where the time
  comes back.
- MetalFX is told the shake as the place the frame was sampled at, to the
  right and down (the camera's shift to the right as it is, its shift up
  with the other sign), and the motion as where the surface came from (the
  motion picture times -1): the M2 showed these to be its meaning, the only
  signs of five tried that beat the single-frame enlarger standing and
  turning. `AIL_3D_TEMPORAL_SIGNS` (three of `+` and `-`) tries others.
