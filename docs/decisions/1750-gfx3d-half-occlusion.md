# 1750. Ambient occlusion at half size

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.71 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

Ambient occlusion is the dearest effect on an integrated GPU: on an M2 at 1080p it adds 2.39 ms to a frame of about
2.0 ms, and 3.37 ms with the contact shade, of 7.39 ms with everything on. Each pixel reads 16 depths for the wide
ring, 16 more for the contact ring, and then the mix reads 16 shares. On an RTX 3070 the same costs 0.30 ms, so the
full size stays worth having.

## Decision

`Occlusion.half bool = false`. With it the shares are worked out for every second pixel each way (a quarter of the
ring work) and each pixel takes the four nearest shares, counted by how well their distance from the eye fits its
own (`shaft_fit`, as the shafts of light spread theirs): 4 shares and 5 depths in place of 16 shares.

- The ring takes one of four turns a quarter apart, each once in any 2 by 2 shares (`occlusion_turn_half`), so the
  four shares a pixel takes have every turn there is. With the sixteen turns of the full size the four held only a
  quarter of them and the shade came out grainy (2026-12-23).
- A share whose pixel shows no surface counts for nothing, and a pixel with no surface is left alone, so the shade
  does not run over an edge onto the sky or from a near thing onto a far one.
- The three renderers do the same sums; `tools/job3d/gpu.ail` compares them, and the CPU picture stays within 1 of
  255 of the full size's in the mean.
- Off by default: the picture of scenes that do not ask for it does not change, and full size costs what it did.
  Vulkan makes the two extra pipelines only when a scene first asks.

## Alternatives rejected

- **Half size always.** Changes every existing picture, and the gain on a discrete GPU is a fifth of a millisecond.
- **The mean of 4 by 4 shares by four filtered reads**, at full size. Exact and cheaper for the mix alone, but the
  rings are most of the cost.
- **Depths at smaller sizes for the far taps.** Cuts cache misses on the wide ring; changes the shade everywhere
  and needs the smaller depth pictures made each frame.
- **Spreading over 4 by 4 half-size shares**, to keep all sixteen turns. Four turns that the four shares cover cure
  the grain at no cost. Sixteen shares and sixteen depths a pixel:
  the mix would cost more than it does now.

## Consequences

- The occlusion block carries 1 for `half` at float 22 and the camera's depth curve at 24 and 25.
- Vulkan keeps a second layout of two pictures for the mix; Metal's mix shader always has the depths bound.
- Changing `half` between frames remakes the picture of shares (and on Vulkan the depths' picture with it).
