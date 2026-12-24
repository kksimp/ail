# 1730. Surroundings can light surfaces: bounced light

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.60 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1720](1720-gfx3d-environment.md), [ADR 1724](1724-gfx3d-scene-reflections.md)

## Context

Ambient light was two colors, the sky's and the ground's (std.gfx3d.44). A wall beside a lit window, the grass under
a street lamp and the shadowed side of a house all got the same light, so shade looked flat and nothing colored
anything near it.

## Decision

`Light.bounce float = 0.0`. A surface gains `bounce` times the blurriest copy of the mirrored surroundings towards
its normal, as ambient light. The blurriest copy is at least 4 pixels a side, about a quarter of the sphere per
lookup with the smoothing between texels, which is close to what a matte surface gathers. With surroundings drawn
by `Renderer.capture` (ADR 1724) this is the scene's own light coming back. No new syntax.

One cube lookup in the lamps' fragment shader, taken only when `bounce` is above 0 and there are surroundings; the
CPU renderer does the same. Nothing is worked out per frame beyond that: the cost of gathering the light was paid
when the surroundings were drawn.

## Alternatives

- **Gather light per pixel from the finished frame** (screen-space global illumination). Local and exact for what is
  on screen; many samples per pixel each frame, noise to filter, nothing from off screen. Far over the budget of a
  world that must stay under 16.7 ms. Rejected.
- **Light probes on a grid**, blended by place. The answer to "the same for every surface that faces the same way":
  light would differ across a scene. It needs storage per probe, a lookup of eight probes per pixel or per item, and
  captures for each. The natural next step on top of this; `bounce` and the lookup stay. Left out for now.
- **A separate, properly blurred picture** (the cosine-weighted sum per direction, or nine numbers of spherical
  harmonics). Smoother than the smallest copy; one more thing to make at every capture. The smallest copy is already
  there on every renderer. Rejected until its blockiness shows.
- **Replace `ambient` by the surroundings.** Scenes without surroundings need `ambient`, and a program may want
  both. Rejected; a program lowers `ambient` when it raises `bounce`.

## Consequences

- Light is as seen from the capture place: a surface far from it is lit by what the place sees, not what it sees.
- Bounced light passes through walls: only ambient occlusion shades it.
- Each capture of a scene with `bounce` includes the bounce of the capture before, so light gains a bounce per
  capture; with `bounce` under 1 that settles.
- Vulkan's frame block no longer holds how many lamp squares lie in a row; the shader divides.
