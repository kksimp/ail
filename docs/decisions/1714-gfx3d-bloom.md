# 1714. Bloom on the tone-mapped frame, from a picture an eighth the size

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.46 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1692](1692-std-gfx3d.md), [ADR 1713](1713-gfx3d-ambient-occlusion.md)

## Context

A lit window at night, a lamp or a spark is a flat patch of bright pixels. Games want it to glow. It must cost little
on an integrated GPU, cost nothing when off, and be the same picture on the CPU rasteriser, Vulkan and Metal.

## Decision

`Scene.bloom = Bloom(threshold:, strength:, radius:)` turns it on. After the items and the particles:

1. Each pixel gives what its brightest channel has above `threshold`, in its own hue. The mean over 8 by 8 pixels
   goes into a picture an eighth the size each way (`gfx3d.BLOOM_SHRINK`).
2. That is blurred along x and then y with 25 weights (`gfx3d.bloom_weights`), a bell curve `radius` times the
   picture's height wide, held to between 0.5 and 6 texels.
3. The result is stretched back with a hand-written blend of the four nearest texels and added `strength` times.

On the GPUs the small pictures are RGBA16 float, so a faint glow has no steps, and the CPU keeps floats. The frame's
four samples are averaged before the threshold, which is what the CPU's one sample is away from edges. The last pass
adds to all four samples with blending. On Vulkan a window's overlay is drawn after it, so the interface does not
glow; the frame's render pass is now made of parts (`Vulkan.part`), each compatible with the one pass, cut at ambient
occlusion and at bloom. On Metal the last pass also resolves.

## Alternatives

- **A float frame, tone mapped at the end.** Light above white would glow more than white, which is the real thing.
  It means an RGBA16 float frame of four samples, tone mapping moved out of every fragment shader into a new last
  pass, and the same on the CPU. Rejected for now for its cost on integrated GPUs and its reach; this decision does
  not block it, since the threshold would then simply move above 1.
- **A chain of ever smaller pictures.** Wider, softer glows. Five more passes and pictures on each renderer; the cap
  of 48 pixels has been enough in the test scenes. Rejected until a game asks.
- **RGBA8 small pictures.** Half the memory, visible steps in a dim glow on a dark sky. Rejected.
- **Letting the GPU's sampler stretch the small picture.** One read instead of four, but not the same on every
  device, and the CPU could not match it to the bit. Rejected.
- **Thresholding each channel.** Shifts a warm light's glow towards red. Rejected for the brightest channel.

## Consequences

- With bloom on: four small passes, 4 reads of the frame's color for each pixel in the first, and two small pictures.
- Off, the color image has one more usage bit and nothing else changes.
- The glow is at most 48 pixels wide, so at 4K it is narrower in proportion.
