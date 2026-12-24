# 1737. A view drawn with fewer pixels and enlarged

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.65 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1692](1692-std-gfx3d.md)

## Context

A lit scene's cost on a GPU is mostly by pixels. A game that must hold 30 frames a second at 1920 by 1080 on the
slowest Apple chip (issues 3048 and 3057) needs a way to draw fewer of them without its text and panels going soft.
`set_scale` below the screen's scale already draws fewer pixels, and every host stretches the frame over the
canvas, but stretching blurs edges, and the scale is also what a program sets for a dense screen. macOS 13 and later
carry MetalFX, whose spatial scaler enlarges a finished picture and keeps its edges.

## Decision

`Viewport.set_upscale(factor)`, 1 to 4, apart from `scale`: `pixel_size()` stays the view's size and
`drawn_size()` is what the scene is drawn at. No new syntax.

- Where the renderer can enlarge (`Renderer.can_upscale()`: Metal, MetalFX loaded at run time, its
  `supportsDevice:` true), the shared surfaces have the view's size, the frame is resolved into a small picture, bloom
  works on that, and the scaler writes the surface.
- Elsewhere the surfaces are small and the host stretches them, exactly as a smaller `scale` does today.
- The canvas's ops are the host's, so they stay sharp either way.
- Off by default; a factor of 1 is the path as it was, to the pixel. `AIL_3D_METALFX=0` forces the host's stretching.

## Alternatives

- **Link MetalFX.framework.** A program would not start on macOS 12. It is loaded with `dlopen` instead, and a missing
  framework or class means the host stretches.
- **MetalFX's temporal scaler.** Better pictures from less, and it smooths edges over time, but it needs each
  pixel's motion and a camera moved by part of a pixel each frame, which no renderer here has. Later, on top of this.
- **Reuse `set_scale`.** One number then means both the screen's density and the quality asked for, and a renderer
  cannot tell which size the surface should have. Rejected.
- **A plain enlarging pass of our own on every GPU.** The hosts already stretch; a second way to do the same adds a
  pass and nothing else. Rejected until a renderer has a better filter than the host's.
- **Enlarge a window of the program's own too** (X11, Windows direct). Its overlay is blended by the program at the
  frame's size, so text would be enlarged with the scene. Left at full size until that route draws the scene into a
  picture of its own.
- **Change the factor every frame to hold a frame rate.** The scaler is made for one input size; it can read part of
  its input (`inputContentWidth`), which is the way to do this later without remaking anything.

## Consequences

- Each change of factor remakes the view's surfaces, as a resize does.
- With MetalFX a frame costs one more pass at the view's size and one small picture; nothing is measured yet.
- The enlarged picture is not the CPU renderer's enlarged picture: tests compare at factor 1.
