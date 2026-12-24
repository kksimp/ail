# 1723. The surroundings can be drawn as the sky

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.56 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1720](1720-gfx3d-environment.md)

## Context

Surroundings (ADR 1720) light and are mirrored by a scene, and were never seen: behind the items was one flat
`background` color. A steel ball showed a dusk horizon that the picture itself did not have.

## Decision

`Scene.sky`, false by default. With it and an `environment`, every pixel no item covers shows the surroundings'
sharpest copy along its line of sight, graded as light is under a grade and clear of fog. No new syntax.

The CPU renderer paints it before the items. The GPUs draw one item more, which `Renderer` appends: a square
(`gfx3d.sky_square`) set across the view at depth `SKY_DEPTH` (0.9999) by `Camera.sky_place`, marked
`Instance.backdrop`. Its record's cut-off is -1, and the lamps' fragment shader then gives the cube along the line of
sight in place of the lit color. The lines of sight are three vectors from the camera's matrix
(`Camera.sky_rays`), so no inverse matrix is needed.

## Alternatives

- **A pass of its own on each GPU** (a full-screen triangle before the items). The usual way, and no item. It needs
  a new pipeline and shader pair on Vulkan, written out as SPIR-V words, and three more vectors in the frame block;
  the item reuses the pipeline, the cube binding and the depth test that are there, and pixels that items cover are
  never shaded for the sky. Rejected for now.
- **A cube mesh around the camera.** Needs depth writes off and a draw order of its own, or a far plane the camera
  does not tell. The square at a fixed depth needs neither. Rejected.
- **Let the program add the item.** No hidden mesh handle, but every game would write the same lines and a CPU
  fallback would differ. Rejected.
- **Fog over the sky.** A horizon should fade into fog, but fog here grows with distance and the sky has none. A
  program gives the fog the horizon's color to make them meet, as it did with `background`. Left out.
- **A blurred copy for the sky** (a choice of level). Nobody asked; a program can add softer pictures. Left out.

## Consequences

- The first `add_environment` takes one mesh handle of the renderer for the square, on every backend so that
  handles agree. A scene with a sky is copied once a frame to add the item; one without is drawn with no copy.
- On a GPU the frame has one draw and four triangles more, and the scene draws with the lamps' pipelines.
- `Instance.backdrop` is public because the renderer lives in another module; programs leave it false.
