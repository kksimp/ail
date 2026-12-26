# ADR 1804: skin, light that wraps past the shadow's edge

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Amended by: [ADR 1820](1820-gfx3d-finish-not-material.md) (the curve, and where the place asked of the shadow map is moved)
- Spec: std.gfx3d.92

## Context

A face lit as a plain material looks like painted plaster: light stops dead
where the surface turns from it. In skin, light travels a little way under
the surface, red farthest, so the edge of every shadow is soft and reddish.
Issue 3298 asks for it as the first finish ([ADR 1800](1800-gfx3d-finishes.md)).
The case to plan for is lower hardware, and every finish needs a far form
that costs what the plain material does.

## Decision

1. **A wrapped cosine for each channel.** `Finish.scatter` is a color; each
   channel says how far past the edge of a shadow that channel's light still
   falls. The sun's and every lamp's diffuse light uses
   `clamp((c + w) / (1 + w), 0, 1)` in place of `max(c, 0)`. It needs no
   picture, no second pass and no neighbour pixels, so the three renderers
   agree and the cost is a few operations a light.
2. **Close only.** `w` is multiplied by the finish's share of the place and
   by `finish_share`; at half of `near` and under it is 0, the formula is
   the plain cosine, and the picture is the material's to the bit.
3. **Shadowed like the rest.** The wrapped light takes the shadow map's
   share, so a face in the shade of a wall does not glow. A thing would
   shadow its own wrapped light, since past the edge the light has to pass
   through it. The place asked about is therefore moved towards the light by
   `Finish.thick` metres for each unit the cosine is under 0.15. A nose
   still shadows a cheek that faces the light.
4. **One block for the shaders.** Each finish has 8 floats in the frame's
   block (scatter, `near`, `thick`, three spare for cloth and hair), and
   one more four holds the scale for pixels a metre and the shadow map's
   depth for a metre. The effect is bit 131072 of the shader's set; scenes
   with no finish compile and run the shaders they had.

## Rejected alternatives

- **A blur of the lit frame in screen space** (separable subsurface
  scattering). The best look, but two more full-screen passes and a mask
  target, on the hardware this is planned for, and the processor renderer
  and the two graphics renderers could not be held to one picture.
- **A lookup picture by cosine and curvature** (pre-integrated skin). Needs
  the curvature at every pixel, from derivatives that the processor renderer
  lacks, or one more picture from the game.
- **The wrapped light unshadowed past the edge.** Free, but a face in cast
  shade glows red along its far side.
- **No move towards the light.** The shadow map then cuts the wrapped light
  off a few degrees past the edge, in rings.
- **One thickness for every finish.** A finger and a giant differ by more
  than the margin forgives.
- **Light through thin parts (ears, fingers) now.** It needs a thickness for
  each place, a picture or a second depth; left for a later change, and
  `Instance.through` still serves leaves.

## Consequences

- Skin costs nothing far away on Metal, which branches; the SPIR-V shader
  has no branch for it and does the arithmetic for every material pixel in
  a scene that has finishes.
- The frame's block grows by 272 bytes in both graphics renderers.
- A `scatter` near `0x591f0f` on a strongly lit ball looks sunburnt; a game
  tunes it to its skin pictures.
