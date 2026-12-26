# ADR 1832: clouds throw drifting shadows on the land

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.124, std.gfx3d.14, std.gfx3d.42

## Context

A wide landscape under one even sun looks flat. Real land is patched with the
shadows of clouds that move (issue 3464). The drawn sky (std.gfx3d.72) has
clouds, but they shade nothing.

## Decision

`Scene.clouds` names a picture that repeats, and four numbers say how much of
the land it covers, how dark, how large and how high. **The sun is dimmed once,
where the shadow map is read**: the place in the picture is two dot products
with vectors worked out once a frame, then one smoothed read. Lamps' shaders
without clouds do not hold the code.

**Cover is a number of the scene, not of the picture.** The picture holds for
each place at which cover cloud comes there, and `cloud_picture` makes every
grey as common as the next, so half cover is half the land. A game clears the
sky or draws it over without making a picture.

**The clouds drift with the wind that sways the grass**, `Scene.wind`, without
its gusts, which would make them stagger.

**Lighter than an item's shadow, and soft.** A cloud takes half of the sun by
default and its edge lies over almost half of the pattern: much of the light
under a real cloud still comes through it, and its edges are metres wide.

## Rejected alternatives

- **Noise worked out in the shader.** Five sizes of lumps cost far more than
  one read, on every pixel of the land.
- **Drawing the clouds into the shadow map.** Its squares end at
  `shadow_reach`, and clouds matter most beyond it; its edges are hard.
- **Taking the shadows from the drawn sky's clouds.** That sky is a picture
  made once from one place. A sky with clouds that move and shade is a plan
  of its own, with volume.
- **A picture made anew for each cover.** A new texture in every frame while
  the weather changes.

## Consequences

The drawn sky's clouds and these are not the same ones, and shafts of light and
particles do not see them yet. Clouds with volume will take these fields as
where they lie. The frame block is 3 vectors longer and the lamps' shaders
have one more picture.
