# 1719. Shiny surfaces mirror the sky's light, and rain is one number

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.48, std.gfx3d.49 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1692](1692-std-gfx3d.md)

## Context

A shiny surface mirrored the sun and the lamps only (std.gfx3d.22), so water, wet ground and polished floors were
dark wherever no highlight fell. Issue 3050, item 3, asks for surfaces that mirror the world by roughness and for a
wetness value "that makes ground darker and shinier in rain".

## Decision

Two fields, both off at 0, no new syntax.

`Light.mirror` adds to a shiny surface the ambient light from where the mirrored line of sight points: the sky's
color above the horizon and the ground's below (std.gfx3d.44), by the surface's shine, more at a flat angle
(a Schlick term from 0.25 to 1), with a horizon that is sharper for a glossier surface. It reads no texture and no
other pixel, so it costs a few multiplications and the three renderers agree as closely as for any highlight.

`Scene.wetness` darkens what faces up by up to 30% and raises its shine to at least 0.5 and its gloss to at least 48,
by `wetness` times the normal's height. With `Light.mirror` a wet street then shows the sky.

`gfx3d.sky_mirror` and `gfx3d.soaked` are the arithmetic, public so a program's own shader (std.gfx3d.41) or a test
can use the same numbers.

## Alternatives

- **A cube map of six pictures first.** What the issue names, and still wanted for interiors and for mirroring
  things; ADR 1720 is kept for it, where the cube map replaces the two colors as what is mirrored. It needs a new
  texture kind on three renderers and a CPU sampler that matches the GPUs' filtering across faces. The two-color sky
  is what most outdoor scenes would bake into such a map anyway, and it costs nothing to draw. Deferred.
- **Mirroring the screen (screen-space reflections).** Shows the scene's own items, but only what is on screen, at
  the cost of a march through the depth picture for each pixel; too dear for an integrated GPU as a default and
  hard to match on the CPU. Rejected for now.
- **Drawing the scene again from under the water.** Exact for one flat mirror, doubles the draws. Rejected as a
  general answer.
- **Wetness for each instance.** A program can already set an instance's shine and color; the scene's number is
  for weather, which is the same everywhere. A porch that must stay dry is the known gap (stated in the rule).
- **`mirror` on `Scene`.** It scales the sky's light, whose colors are `Light`'s. Kept beside them.

## Consequences

- The frame block of the GPUs carries two more numbers (Vulkan: the free half of the flags vector; Metal: one more
  vector).
- Pictures with both at 0 are unchanged to the bit.
