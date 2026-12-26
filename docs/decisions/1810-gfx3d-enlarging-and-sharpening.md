# ADR 1810: enlarging and sharpening on every renderer

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.99, std.gfx3d.65

## Context

`Viewport.set_upscale` (ADR 1737) draws a scene with fewer pixels and
enlarges it, but only Metal with MetalFX enlarged on the GPU: on Linux and
Windows the frame was stretched, which blurs every edge, and a view shown in
a window of its own was not enlarged at all. A graphics card that cannot hold
2560 by 1440 at full size had no way to draw 1706 by 960 and still look sharp
(issue 3461). Nothing sharpened a frame, enlarged or not.

## Decision

Two passes over the finished frame, ported from AMD's FidelityFX Super
Resolution 1 (`ffx_fsr1.h`, MIT licence, notice in NOTICE and in each file):
an enlarger that follows edges (12 reads a pixel) and a sharpener that adapts
to contrast (5 reads a pixel). They need one frame's colors only: no depths,
no motion, no memory of the frame before.

- The plain forms `soft.enlarged`, `soft.sharpened` and `soft.sharpen_lobe`
  in `std.gfx3d.soft` are the reference; the SPIR-V and Metal shaders repeat
  them, reading whole pixels, and are checked against them.
- `Look.sharpen` (0 to 1, default 0) sharpens the finished frame on every
  renderer. It is in `Look` because it is a choice about the finished
  picture like the look's others, and so costs no new field of `Scene`.
- On Vulkan a window's frames are drawn smaller by `Renderer.set_upscale`,
  which `Viewport.set_upscale` now reaches, enlarged, sharpened by
  `ENLARGE_SHARPEN` (0.87, AMD's default of 0.2 stops) unless the look says
  otherwise, and the overlay is drawn last at the window's size.
- Metal keeps MetalFX where it is, and uses these passes where it is not, so
  `can_upscale()` is true on every GPU. `AIL_3D_METALFX=0` now compares the
  two enlargers and no longer the GPU against stretching.
- `Renderer.render_enlarged` gives the enlarged picture with no window, for
  tests, timings and pictures to keep.

Off by default: a scene with no `sharpen` in a view with factor 1 has no pass
and the same picture as before.

## Rejected alternatives

- **An enlarger over frames (FSR 2 and later, MetalFX temporal).** Better
  with thin things in motion, but needs motion data from every shader and a
  kept frame. Issue 3477 builds it on Metal; this one is what runs where that
  is missing, and its sharpener follows either.
- **AMD's CAS for the sharpener.** FSR 1's own sharpener (RCAS) is its
  successor: one fewer read pattern, and it holds the result in range by
  construction.
- **Using AMD's header as it is.** It is GLSL and HLSL macros; the three
  renderers here need plain AIL, hand-built SPIR-V and Metal source. Reading
  whole pixels instead of its four gathers keeps the three alike to the bit
  pattern of their inputs; a gather form can follow on the GPU if timings ask.
- **A `sharpen` field on `Scene` or on the view.** The view has no say over
  an off-screen picture, and `Scene` has a field for each pass already;
  sharpening is part of how the finished picture looks.
- **Sharpening before the enlarging.** It would sharpen the small frame's
  stair steps, which the enlarger then follows.

## Consequences

One or two more full-frame passes and one or two pictures of the window's
size when used. The enlarger shows what was not drawn only as well as edges
tell it. An overlay on an enlarged or sharpened frame is drawn after those
passes, so effects that used to draw it early leave it to them. Film grain
or dither written before these passes is enlarged and sharpened with the
frame (dither, ADR 1812, is to be written after them).
