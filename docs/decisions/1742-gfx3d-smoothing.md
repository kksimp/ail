# 1742. Smoothing over frames: the frame before, found again by depth

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.70 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

Four samples a pixel smooth an outline, but thin things far away (fences, wires, leaves, bright highlights) still
flicker from frame to frame as the camera moves, and that flicker is what most tells a drawn picture from a filmed
one. Current games mix every frame with the one before. The renderers already keep the solid items' depths as a
picture when a pass over the frame reads them (ADR 1740).

## Decision

`Scene.smoothing Smoothing?`, off by default, with `keep` (0.9) and `cut`. After everything else of the frame and
before the overlay, each pixel that shows a solid item is taken back by its depth and the two cameras' matrices to
where the frame before showed it, and keeps `keep` of that frame's color there, held between the least and the most
of its nine neighbours in this frame. It does so only where the frame before showed a surface at the expected
distance (within a twentieth and 0.02); elsewhere the pixel stays as drawn.

- The three renderers work it out the same way from the same 24 numbers (`Scene.smooth_block`); `smooth_from`,
  `smooth_same` and `smooth_mix` are the formulas, and the CPU and GPU pictures are compared in `tools/job3d/gpu.ail`.
- No per-item movement is recorded. The depth test stands in for it: what an item uncovers or covers is a surface
  at another distance, so it is this frame's pixel and nothing trails.
- `shake` (on by default) moves what is drawn by part of a pixel each frame, eight places in turn (`shake_at`),
  and the mixing puts the frames back together: a view that stands still comes to what many samples a pixel show,
  so edges are clean and a wire thinner than a pixel is whole (a still slanted wire a third of a pixel wide is less
  than half as far from the picture drawn four times as large as the plain frame is). The count of frames is the
  renderer's, so two renderers given the same frames shake alike and their pictures can still be compared.
  Without `shake` only movement is smoothed, and a still view is unchanged.
- Only the items and particles are shaken. The sky, the shadows and the passes that read the depths use the camera
  as given; what they are off by is under a pixel and smoothed with the rest.
- A pixel with no surface (depth 1) is the same only as another such, so the background behind an edge takes part.
- Cost when off: none, no pass and no picture is made. When on: one pass over the frame and two copies; on Vulkan
  and Metal the frame is resolved into a picture of its own first.

## Behaviour on fast things

- A thin bright thing moving fast (a pole crossing a tenth of the picture a frame): as sharp as without smoothing.
  Before the depth test it faded to a third of its brightness, held down by the neighbours' clamp.
- Worst case left: a patterned surface sliding along its own plane, such as a striped panel moving sideways. The
  frame before has the same surface at the same distance but another stripe, and the clamp only holds the color
  between the two stripes' colors, so stripe edges smear while it moves (at `keep` 0.9 about 3,500 of 230,400
  pixels differ by more than a tenth; at 0.8 slightly fewer). It clears in a few frames once it stops. A lower
  `keep` on scenes with such things, or `cut` when the scene jumps, are the handles.
- See-through items and particles are not in the depths: they are smoothed with the solid surface behind them,
  which is right for the camera's movement and wrong for their own.

## Alternatives rejected

- **A picture of every pixel's movement** (motion vectors) written by the main pass. Cures the sliding pattern, at
  a second color attachment, the previous matrix of every item in its record, and a second set of bones. Too dear
  for what is left; the block's layout leaves room to add it.
- **No shake.** The first version: only movement was smoothed, and a still picture gained nothing over the four
  samples a pixel the GPUs already take. Kept as `shake: false`.
- **A sharpening pass after the mixing.** Textures soften slightly under the shake; not yet worth a pass.
- **No depth test, the neighbours' clamp alone.** Simpler by one picture; thin fast things nearly vanished.
- **Mixing without the clamp.** Trails behind everything that moves.

## Consequences

- A renderer with smoothing on holds two more pictures of the frame's size and one of its depths.
- `Renderer.capture` and `capture_side` draw without smoothing.
- A frame drawn without smoothing leaves the kept frame alone, so two scenes drawn in turn by one renderer smooth
  only where each sets it; a scene that jumps should set `cut` for one frame.
