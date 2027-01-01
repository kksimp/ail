# 1926. Particles may fade where they meet a surface

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.gfx3d
- **Spec rules:** std.gfx3d.156 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Amends:** [ADR 1692](1692-std-gfx3d.md)

## Context

A particle is a flat square, so where smoke or dust entered a floor or a wall it was cut off along a straight line
(issue 3050). Veils already fade where they meet a surface, but a program that emits particles had no such setting.

## Decision

`Particles.soft` is a length; 0, the default, changes nothing. A particle's alpha is multiplied by how far the surface
behind the pixel lies from it, over `soft`, held to 0 to 1, with both distances along the view from the camera's
`depth_curve`. All three renderers do the same sum. On a GPU the soft groups have their own fragment shader and
pipelines, made when first asked for, and the frame keeps the solid items' depth as it does for a veil that meets the
surfaces; particles without `soft` are drawn by the shader they had.

## Rejected

- **A branch in the one particle shader**: every particle would pay for a setting most do not use.
- **A fade by the particle's center**: one value a particle cannot soften a line that crosses it.
- **A length in `Particle`**: groups already share their texture and blending, and a value a particle would grow every
  record sent to the GPU.
- **Fading against see-through surfaces too**: their depths are not kept, and sorting already places particles among
  them (std.gfx3d.152).
