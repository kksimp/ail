# ADR 1781: shiny surfaces in std.gfx3d mirror the frame before, found in the main pass

- Status: Accepted
- Date: 2026-12-25
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.84

## Context

A wet street mirrors the sky and one picture of surroundings (ADRs 1719 and
1720), not the lit window above the puddle or the lamp post beside it. A
game asked for reflections of what is on the screen (issue 3415): the same
on the three renderers, off by default, free for a scene without them, and
within the frame's time on a mid-range card at 1080p.

## Decision

`Scene.mirror_frame`. While a surface is shaded, a smooth, shiny pixel
follows its mirrored line of sight through the depths of the frame before
and, where the line meets something that frame showed, takes that frame's
color in place of the mirrored sky.

- **In the main pass, not a pass over the screen.** The shader already has
  the pixel's normal after bumps, puddles and rings, its gloss after rain
  and its material. A pass over the finished frame would need them kept in
  pictures of their own (a wider frame for every scene that asks, on three
  renderers), and would have to take out the sky the surface already
  mirrored before putting the scene in.
- **The frame before.** The frame being drawn is not finished while its
  surfaces are shaded, and reading a picture being drawn into is not
  allowed. The frame before is whole, with its see-through items and its
  bloom, and is found with the camera matrix it was drawn with, so a moving
  camera still finds the right pixel of a still world.
- **Twelve places, four halvings.** The places lie closer together near the
  surface, where contact matters, and each pixel starts at its own offset,
  so too few places show as noise, not bands, which smoothing over frames
  (ADR 1745) takes away.
- **A thickness**, `MirrorFrame.thick`: a line that passes well behind what
  the frame showed is taken to pass behind it, not to hit it.
- **Fades** at the frame's edges and at the end of the reach, so that what
  is mirrored does not end in a line.
- **Fallback is what was there**: the sky or the surroundings, by the share
  not found.
- **One more effect bit**, `EXTRA_FRAME`, one more picture bound and 24
  floats in the frame's block.

## Rejected alternatives

- **A pass over the screen after the frame** (the issue's proposal). See
  above: more pictures to keep, more memory traffic, and it mirrors only
  what the kept pictures say. It would show this frame, not the one before.
- **Drawing the scene again from under each mirror** (planar reflections).
  Exact for one flat floor, but a second pass over the whole scene for each
  plane, and puddles on uneven ground are no plane.
- **Following the line in the world** (ray tracing against the meshes).
  Shows what is off the screen too, but needs a structure over the scene
  kept current each frame and its own shading of what is hit.
- **Blurring what rough surfaces mirror.** Would let rougher surfaces take
  part. It needs smaller copies of the frame made each frame; left until a
  scene asks.
- **Water veils mirroring too.** They are drawn after the solids and would
  best follow this frame's depths; a change of its own.

## Consequences

- What is mirrored lags one frame. Where things move fast across a mirror
  it trails by that frame; a program sets `MirrorFrame.cut` for the frame
  after its camera jumps.
- Only what the frame before showed can be mirrored: nothing off the
  screen, nothing hidden behind what is nearer, and the far side of nothing.
  Such lines fall back to the sky.
- The first frame, and the first after a change of size, mirror the sky
  alone.
- A scene with `mirror_frame` is drawn in parts with its depths kept, as a
  scene with ambient occlusion is, and one copy of the frame is made each
  frame.
- The cost is at most 17 reads of the depths and one of the colors for
  each smooth, shiny pixel facing the eye; other pixels pay a test.
