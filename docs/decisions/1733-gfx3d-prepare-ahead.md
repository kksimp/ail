# 1733. Shaders and passes made ahead: `Renderer.prepare`

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.63 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

Vulkan builds the lamps' shaders for each set of effects a scene uses, so that an effect that is off costs nothing
(a 20,576-item world went from 5.82 back to 3.96 ms of GPU time). Built at the first frame that asks, a set made that
frame wait: single frames of 100 to 300 ms were measured on an RTX 3070 when an effect was first turned on. The
passes over the frame (ambient occlusion, bloom, shafts, halos) are made at their first frame too. A game should not
have to know which combination of settings makes a new shader.

## Decision

- `Renderer.prepare(scene, w, h)` makes everything the first `w` by `h` frame of `scene` would make: target, passes,
  shaders for its set of effects. A game calls it while loading, once for each set of settings it will use. It reads
  only the scene's settings.
- Without the call no frame waits long either. The set with every effect is made with the lamps' first pipelines
  (the first frame with lamps or shadows, which is loading). A frame whose own set is not whole draws with that full
  set, the same picture at the full shader's cost, and one pipeline of its own set is made each frame until it is
  whole.
- Metal has one shader that skips effects by branches, and the software renderer has none: `prepare` makes Metal's
  nothing yet and is a no-op in software.

## Rejected alternatives

- **Build on another thread while the old shader draws.** No frame would pay even one pipeline, but a Vulkan device
  shared between tasks needs external locking of the pipeline cache and of the renderer's own lists, which the
  renderer (a value held by one task) does not have. One pipeline a frame is the same idea without the sharing; if
  one pipeline proves too slow on a driver, this is the next step.
- **Build every combination at start.** Eight sets of five pipelines and four more per custom shader today, doubling
  with each new effect: seconds of loading for sets most games never use.
- **A list of masks as the argument.** The masks are the renderer's business; a scene with the settings on says the
  same and also covers the passes.
- **Keep the full shader only.** That is the 2 ms this was built to remove.

## Consequences

- The first frame with lamps or shadows makes one more set of pipelines than before.
- For about five frames after an unprepared change of effects, the frame costs what the full shader costs.
- A new effect in the lamps' shader needs its bit in `Scene.lit_extras` and in `LIT_FULL`.
