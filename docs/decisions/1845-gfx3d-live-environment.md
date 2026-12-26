# 1845. Car paint and windows mirror the street as it is now

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.136 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1720](1720-gfx3d-environment.md), [ADR 1724](1724-gfx3d-scene-reflections.md)

## Context

A town's car paint and shop windows should show the street: house fronts, lamps, people walking by (#3458). The
mirrored frame (std.gfx3d.84) knows only what was on the screen, and a car's side mirrors what is beside or behind the
eye. `capture_side` with `update_environment` (std.gfx3d.57) can show it, but the game has to keep the round, each new
picture jumps, a graded scene is graded twice, and bright lamps are cut at white.

## Decision

`Renderer.add_live_environment` makes surroundings and `Renderer.refresh_environment`, one call a frame, keeps them
fresh: one side a call, the last whole round fading in over the next. The game names the handle in
`Scene.reflections`. No new syntax and no new field of the scene.

- **What a call costs.** When it draws: one frame of `size` by `size` pixels of the items near `at`, one pass over the
  scene's items, and while something changed the mix and the smaller copies of six small pictures. When it does not:
  the look through the items for a shiny one in view, or nothing past `reach`. A game that never calls it pays nothing.
- **Light past white.** A side is drawn with an exposure of an eighth and no tone curve, and what mirrors it takes it
  eight times as bright (`LIVE_RANGE`). Colors stay 8 bits a channel, so every pipeline there is draws a side. Cut at
  white, warm windows turned green and street lamps in the paint dull grey; with 8 they look as with 16.
- **The number the shaders read for the blurriest copy** holds a half more for such pictures, so the frame block does
  not grow and no effect bit is used.

## Alternatives

- **A field of the scene** (`Scene.mirror_round`). The renderer would have to put its own picture into the scene, which
  copies a large scene each frame, and a frame would draw more than it says. Rejected.
- **16-bit float pictures.** Exact, but a target of another format needs every pipeline a second time, on Vulkan and
  Metal. Rejected while 8 times white is enough.
- **All six sides each frame.** No lag, six times the cost. `cut` does it for a jump of the camera.
- **Show each side as it is drawn.** No lag of a round, but a moving thing breaks at the cube's edges and jumps ten
  times a second. Rejected.
- **Find the shiny thing's own items by `near` alone.** A long car sticks out of any ball that leaves the street's
  curb in, and tinted the road red in the first picture. `leave_out` names them.

## Consequences

- What is mirrored is right for a thing at `at` and shifted elsewhere, as in ADR 1724. A box for the street is the next
  step (#3458).
- A thing that moves shows up to two rounds late: 12 frames, a fifth of a second at 60.
- On Vulkan and Metal a side is read back and handed to the card again, which is right but slow, and a change of size
  makes the renderer let go of the frame it mirrors or smooths with. Both end when the sides stay on the card, in the
  change this one lands with.
