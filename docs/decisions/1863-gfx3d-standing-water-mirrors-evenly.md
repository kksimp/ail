# 1863. Puddles mirror the frame before the way water does

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.145 ([std-gfx3d.md](../spec/std-gfx3d.md)), amends std.gfx3d.84

## Context

A shiny surface asks for the frame before at 12 places along its mirrored line, and each pixel starts at another
place of a 4 by 4 pattern ([ADR 1781](1781-gfx3d-mirror-the-frame-before.md)). At the end of what is mirrored, and
beside anything thin, some of the 16 find it and some do not. In a puddle, which is flat and seen from close by, that
is a grid of dark dots under every post and trunk. Water had the same fault and was mended
([ADR 1828](1828-gfx3d-water-ways.md)): even places, up to 24 of them, and a fade towards a miss.

## Decision

Where water stands on a surface (`gfx3d.water_stands`), the surface asks as water does: a start of a half in every
pixel, 4 to 24 places by how long the line is in the picture, the color smoothed between four pixels, and the share
faded towards a miss. It still asks the frame before for the depths, since the depths of the frame being drawn are not
there yet. Every other surface mirrors as before. There is no setting.

On Vulkan the wet shaders hold one walk for both, a loop that ends at the first place found, in place of 12 places
written out.

## Rejected alternatives

- **The same for every polished surface.** Up to twice the places on floors and cars that showed no fault anyone
  has named; a pattern is hidden by smoothing on a surface that is not flat.
- **More places with the pattern kept.** The dots get smaller, and stay.
- **Smoothing the pattern over frames.** A frame drawn once, and a scene that does not smooth, keep it; and rings
  move under it.
- **Only the pixels of `Puddles`.** A wet street without them has water standing on all of it, with the same dots.
