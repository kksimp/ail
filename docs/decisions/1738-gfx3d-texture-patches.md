# 1738. Far ground detail: a texture also in patches eight times its size

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.66 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

Ground is a small picture repeated many times. Near the camera the repeats show as a grid; far away the picture's
smaller copies average to one flat color, so the land a game sees most of, the far land, has no detail at all. Art
for one game (a bigger picture, hand-placed decals) is not the renderer's answer; a setting every textured surface
can use is.

## Decision

`Instance.patches`, 0 to 1 and 0 by default. The texture's color at a pixel is multiplied, per channel, by
`1 + patches * (wide / mean - 1)`, where `wide` is the same texture read 8 times larger (`PATCH_SPAN`) and `mean` is
its smallest copy. The picture so shades itself in large patches: where it has a dark corner, eight repeats are
darker together. No second picture is needed, the average color is unchanged, and far away, where the repeats have
become one color, the patches are what is seen.

- Cost: two more texture reads for an item with patches. Vulkan builds the lamps' shaders with the code only when
  some item has patches (`EXTRA_PATCHES`), Metal reads behind a branch, so a scene without them pays nothing.
- An item with patches is drawn with the lamps' shaders (it counts in `Scene.needs_lamps`).
- CPU, Vulkan and Metal use the same formula (`gfx3d.patch_tint`); the wide read uses the texture's own sampler, so
  its smaller copies and anisotropy apply.

## Rejected alternatives

- **A second, large picture per item** (a macro texture). More control, but one more handle and binding per item and
  art to make; the item's own picture already holds variation enough.
- **Noise worked out in the shader.** No texture reads, but the three renderers would have to agree on a noise
  function to the last bit, and it would not take the picture's colors.
- **Turning each repeat by a random quarter.** Hides the grid near the camera, does nothing for the far land, and
  shows seams unless the picture is made for it.
- **For ground layers (std.gfx3d.34) too.** Eight more reads for four layers; left until a scene needs it.
- **A span per item.** One more number in the instance record, which is full; 8 suits pictures repeated every few
  metres.

## Consequences

- `patches` rides in the instance record's flags, from 4096 up, in 255 steps.
- A picture whose smallest copy is nearly black in a channel is brightened strongly there; the result is kept under 1.
