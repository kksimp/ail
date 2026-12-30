# 1896. More than 32 effects in the lamps' shaders of `std.gfx3d`

- **Status:** Accepted
- **Date:** 2026-12-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** none changed; it is how the renderers are built (std.gfx3d.58 and the later rules that name an `EXTRA_`)

## Context

`Scene.lit_extras` adds up what a frame uses, a bit an effect (`gfx3d.EXTRA_*`), and a frame's shaders are made with
the code of those effects alone. In AIL that is an `int` of 64 bits. Vulkan's shaders are written from it. Metal's read
it from a function constant of 32 bits, and `EXTRA_EDGE` (ADR 1836) took the last of them.

## Decision

- **A second function constant on Metal,** `fx_more`, for bits 32 to 62: 31 more effects. Bit `n` is asked for as
  `fx_more & (1 << (n - 32))`. No effect moves, and none is there yet. Bit 63 stays free, so a sum is never under 0.
- **One list,** `gfx3d.EXTRA_ALL`. Metal's set with every effect is that sum; Vulkan's is without water, which only its
  veils' shaders have, and without the probes' walls, for which it has no shader of its own. Before, each renderer
  added the effects up by hand, and branches with a new effect clashed there.
- **`tools/check-msl.py` holds the lists together:** each effect is a bit of its own and in `EXTRA_ALL`, has a name in
  `render.LATE_NAMES`, and is asked for in the shaders of both renderers, on Metal in the word that has its bit.

The vertex shaders of the meshes are loaded without constants and can't ask for either word.

Pictures and speed stay: Vulkan's 145 shaders are the same to the byte, Metal's text has one more constant, which no
shader reads yet, and as many pipelines are made. With a dithering grade moved to bit 32 and lying snow to bit 62, as a
trial, the pictures on Vulkan were the same to the last bit.

## Alternatives

- **Sharing a bit between effects that never appear together.** A set of pipelines stands in for another when it has all
  its effects (`mask & used == used`), which needs a bit each, and no two effects were found that a scene can't have
  together. Rejected.
- **One constant of 64 bits.** Every test in the shaders would change, for the same result. Rejected.
- **A true-or-false constant for each effect.** Easier to read, but it rewrites every test and clashes with each branch
  under way. Rejected.
