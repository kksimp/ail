# 1724. Shiny things can mirror the scene, from pictures drawn at a place

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.57 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1720](1720-gfx3d-environment.md), [ADR 1723](1723-gfx3d-sky.md)

## Context

Shiny surfaces mirrored the sky's two colors or six pictures a program supplied (ADR 1720), never the scene: a steel
ball on a lit street showed a horizon and no lamps, trees or walls.

## Decision

The renderer draws those six pictures itself. `Renderer.capture(scene, at, size, near)` renders the scene from `at`
towards each side of a cube (`gfx3d.cube_camera`) and returns the pictures `add_environment` takes;
`Renderer.update_environment` replaces them later. `Scene.reflections` names surroundings to mirror in place of
`environment`, which stays what the sky shows, since a picture of the scene from one place is not a sky. No new
syntax.

Mirroring itself is unchanged: the blurred copies, the Fresnel term and wetness of std.gfx3d.48 to .50 apply. A
frame costs what it did with surroundings, plus one cube lookup for the sky on Vulkan. The cost of the reflection is
the six small frames of a capture, and the game decides when to pay it: once after loading, when a door opens, or
every so many frames.

On Vulkan the sky's cube is one more binding (6) of the frame's set; on Metal the cube is bound for each draw and
the sky's item gets `environment`. The CPU renderer reads the two pictures where it did one.

## Alternatives

- **Reflections from the finished frame** (march each shiny pixel's mirrored line through the depth). Exact where it
  works and right for every surface, with no capture. It cannot show what is off screen or behind something, which
  is most of what a ball or a puddle mirrors, so it needs surroundings as a fallback anyway; it is a pass of its own
  on both GPUs and the CPU with a march per pixel, each frame, the dearest effect in the module. Rejected for now;
  it can be added on top of this, which is its fallback.
- **Flat mirrors** (the scene drawn again, flipped, for a floor or a lake). Exact for one plane; one more whole frame
  per mirror per frame, and nothing for a ball. Left out.
- **Capture inside `render`, every frame.** No call for the game to make, and six more frames per frame. Rejected:
  the limit should be the game's, as with lamps' shadows.
- **Several capture places blended by distance.** What large scenes need; `reflections` is one handle for now and a
  game can switch it as the camera moves. Left out.
- **Correct the shift** by assuming the surroundings are a box of a given size. One more setting and right only in
  rooms. Left out.
- **Reuse `environment` for both.** The sky would then show the scene's near things at no distance. Rejected.

## Consequences

- What is mirrored is seen from `at`: right there and for far things, shifted for surfaces away from `at` mirroring
  near things. A wet road mirrors lamps roughly where they are, not exactly.
- A capture on a GPU draws and reads back six frames; at 128 pixels a side that is under one full-screen frame of
  pixels. Things that move are mirrored where they were at the last capture.
- The capture draws what the scene draws, the sky, halos and lamps' shadows included, without ambient occlusion and
  bloom.
- Six frames at once are a visible hitch (166 to 611 ms measured on an RTX 3070, most of it building again what
  the full-size frames had made, because the renderer kept one size's targets). Amended 2026-12-23:
  `Renderer.capture_side` draws one side, so a game spreads the six over six frames, and Vulkan keeps the targets,
  ambient occlusion and bloom of the size drawn before the current one, so two sizes taking turns build nothing.
  Rejected: a capture that runs itself over later frames inside the renderer (the game could not say which frames
  may carry it, and the pictures would arrive through a callback or a poll), and drawing the six sides in one pass
  with layered rendering (a second set of pipelines and not on Metal as written).
- Vulkan's frame set has five bindings.
