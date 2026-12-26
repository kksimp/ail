# ADR 1778: puddles in std.gfx3d are a pattern of whole numbers fixed to the world

- Status: Accepted
- Date: 2026-12-25
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.82

## Context

Rain (std.gfx3d.49) makes every surface that faces up equally wet, so a wet
road is an even sheen. A game asked for standing water in patches (issue
3416, part 1): flat places that mirror, the rest merely wet. It must look
the same on the CPU, Vulkan and Metal, be off by default, and cost a scene
without it nothing.

## Decision

`Scene.puddles Puddles? = none`, with `amount` and `size`. A place on flat
ground is a puddle where a pattern over the world's `x` and `z` is above
`1 - amount * wetness`; there the normal turns up, the normal map fades, and
the surface gets standing water's shine and gloss, or a material's least
roughness.

- **The pattern is whole-number work.** Each square's number comes from
  multiplies, masks and shifts that never pass 31 bits, so AIL's 64-bit
  `int` and a shader's 32-bit one give the same bits, and the three
  renderers put every puddle in the same place. Two sizes of the pattern
  are added so the patches do not look like a grid.
- **Tied to wetness.** The share under water is `amount` times the wetness,
  so puddles grow as rain goes on and dry up with it, with no second
  number to animate.
- **Flat by the surface's own normal**, before its normal map: cobbles hold
  water between them, a slope does not.
- **One more effect bit**, `EXTRA_PUDDLES`. Shaders for a scene without
  puddles do not hold the code. The two numbers travel in the frame's block:
  on Metal in floats that were free, on Vulkan in one more vector at the
  block's end, which only shaders with puddles declare.
- **Water items have none**: a veil (std.gfx3d.68) is water already.

## Rejected alternatives

- **A puddle map the game paints** (a picture over the land). The most
  control, but one more picture to make, load and bind for every game, and a
  second sampler in every renderer. The pattern needs nothing; a map can be
  added later as a second source of the same share.
- **Noise from `sin` or float hashes**, as shaders often use. The low bits
  differ between GPUs and from the CPU, so puddle edges would move between
  renderers and machines.
- **Using a height picture or the mesh to find hollows.** Right for real
  terrain, but most game ground is flat tiles with no hollows to find.
- **Wetness per item.** Does not make patches within one road mesh.
- **A new `Light` or `Instance` field.** Puddles belong to the weather, as
  `wetness` does.

## Consequences

- Raindrop rings and rain's cover under roofs (issue 3416, parts 2 and 3)
  can use the same share: rings where it is above 0.
- The pattern repeats after 1024 squares, 3 km at the default size.
- Vulkan's frame block grows by 16 bytes.
