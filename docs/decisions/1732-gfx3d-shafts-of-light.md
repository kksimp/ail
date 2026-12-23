# 1732. The air shows the sun: shafts of light from the shadow map

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.62 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1729](1729-gfx3d-halos.md)

## Context

Fog (std.gfx3d.38) is one color everywhere, lit or not, and lamps have halos (std.gfx3d.59), but the sun lit only
surfaces. Light through a tree's crown, past a roof's edge or between houses left no trace in the air, which is most
of what makes a low sun look like one.

## Decision

`Light.shafts float = 0.0`. With `shadows`, each pixel's sight line is asked at 12 places whether the sun reaches
them, by one texel of the shadow map each, and the pixel gains the sun's light by the share that it does. The 12
places cover the first `shadow_reach` units of the line (60 without one), since the map knows nothing farther. Each
pixel of a 4 by 4 starts a different sixteenth of a step along (an ordered pattern), so 12 places look like 192 and
steps do not show as bands. The air shows more of the light towards the sun (`shaft_glare`). No new syntax.

It is worked out where halos are: in the lamps' fragment shader, behind a branch, added after the grade and the fog.
The sight line in the map's space runs straight from the eye's place there (three floats in the frame block) to the
fragment's own, which the shader has already, so no matrix is needed per fragment. The CPU renderer does the same sum.

## Alternatives

- **A pass of its own at a quarter of the size**, from the depth picture, blurred up. The usual way and about a
  sixteenth of the lookups, with nothing paid for hidden surfaces; it needs a pass, a picture and a blur on three
  renderers, and the blur smears shafts across edges unless it reads depth. The right step if the cost measured on
  real cards is too high; the spec's sum per pixel would stay, taken at fewer pixels. Left for then.
- **Blur the lit sky outwards from the sun's place on screen** (radial blur). Cheap and no shadow map; nothing when the
  sun is off screen, wrong through anything but a silhouette, and it cannot agree with the CPU renderer's picture
  without the same blur there. Rejected.
- **Soften each lookup** as surface shadows are (9 texels). Nine times the reads for what the 16 starts already
  smooth. Rejected.
- **Make fog itself shadowed** rather than add light. Fog here has a color of its own and no notion of where its
  light comes from; scenes without fog would get no shafts. Rejected; the two add up.
- **Random starts** (noise per pixel and frame). Needs smoothing over time, which these renderers do not have.
  Rejected.

## Consequences

- 12 shadow-map reads and their square choice per lit fragment, hidden ones too, when on; a branch when off. On a
  software rasteriser that is far more than every other effect; the cost on real cards is in
  [gfx3d-lighting-costs.md](../design/gfx3d-lighting-costs.md) once measured.
- An even haze is added where nothing shadows the air, sky included: a scene lowers its fog or exposure to taste.
- A faint 4 by 4 grain shows in shafts, without multisampling most.
- Beyond `shaft_reach` the air is not lit, so a far surface gains what one at the reach does.
- Vulkan's frame block grows by three vectors (1,376 bytes), Metal's by the same; its mesh fragment shaders read
  the fragment's place on screen.
- With shafts, or bounce or wetness, and no lamps, Vulkan now draws every item with the lamps' shader; before, only
  those that shine did and the rest missed the effect.
