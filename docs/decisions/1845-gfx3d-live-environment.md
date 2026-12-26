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
  scene's items, and in the round after a round the mix and the smaller copies of six small pictures. When it does not:
  the look through the items for a shiny one in view, or nothing past `reach`. A game that never calls it pays nothing.
- **Light past white.** A side is drawn with an exposure of an eighth and no tone curve, and what mirrors it takes it
  eight times as bright (`LIVE_RANGE`). Colors stay 8 bits a channel, so every pipeline there is draws a side. Cut at
  white, warm windows turned green and street lamps in the paint dull grey; with 8 they look as with 16.
- **Steps in the dark.** The 8 bits hold a screen value, close to the square root of the light, so an eighth of the
  light costs a factor of 2.6 in the step and not 8. A dusk sky and a dim wall in black paint show none; a chrome ball
  under the same sky shows faint ones when the picture is brightened. The dither of a graded frame evens them out.
- **A wet road takes the blurriest copy.** A picture 128 pixels a side, stretched over a flat road and seen from one
  place, showed blocks where nothing stands. So a surface mirrors live surroundings by its own dry gloss, and one with
  no shine of its own by the blurriest copy. A game says which items show the street by giving them `shine` or a
  material; the wet road's sharp mirror stays `Scene.mirror_frame`.
- **No jump when `at` moves.** A round belongs to one place, and rounds blend into each other in equal steps, a sixth
  of the difference a frame.
- **The number the shaders read for the blurriest copy** holds a quarter more for live pictures and a half more again
  for those of a graded scene, so the frame block does not grow and no effect bit is used.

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

- What is mirrored is right for a thing at `at` and shifted elsewhere, as in ADR 1724, unless the
  call names the street's box ([ADR 1850](1850-gfx3d-street-walls.md)).
- A thing that moves shows up to two rounds late: 12 frames, a fifth of a second at 60.
- On Vulkan and Metal the sides stay on the card: twelve pictures an environment (the round being drawn and the last
  whole one, by turns), and a small pass that takes each side of the shown cube a share of the way. At 128 pixels that
  is about 1.3 MB with the shown cube.
- A side has its own targets, records and hiding, swapped with the game's while it is drawn (`step_aside`), so what a
  frame keeps for the next is left alone. The lists as long as the scene are swapped in place and not copied: with
  20,000 items the copies took 6 ms a side.
- **A side lists only what it needs.** Of the items within `reach`, those that show in its quarter of a turn or throw a
  shadow into it (`gfx3d.LiveView`), and none under a pixel wide unless it gives light. With 20,000 items around and 60
  or 3,000 left on a side, the call's processor time fell to a third (6.0 to 1.9 ms and 14.4 to 5.3 ms, a slow
  four-core machine).
- **The device is changed in place.** It holds lists as long as the scene. A call on the whole renderer, or an `else`
  with a value, between taking it out and putting it back makes the compiler copy it, 2.5 ms on that machine, and once did so
  for every frame, live street or not. `draw_to`, `show` and `card_side` are written to avoid it.
- **No wait.** A side has its own command buffer, records, lamps' block and descriptor set (Metal: its own flight), so
  the call hands it over and returns, and the frame after it is written while the card draws it. A barrier at the start
  of each parts what both use, the shown pictures. A side has a shadow map of its own (32 MB): the game's keeps squares
  from frame to frame (`Light.shadow_turns`, and lamps on Metal), which a side drawn over it would have lost each frame. The wait had been 0.5 ms of a 1.3 ms call on an
  RTX 3070.
- **The map is drawn once a round.** All six sides look from one place, so the round's first side lists everything
  within `reach` for the map and the other five keep it and its matrix. The five list no item only for
  its shadow, which with 3,000 boxes takes a later side from 1,127-3,002 items to 1-831. No memory is added: the sides had that map
  already. A moving thing's shadow lags by up to a round. Rejected: a map for each environment (32 MB each) and a smaller
  map for the sides, which needs the map's size handed to every shader that reads it. On software Vulkan with 3,000 boxes
  a side fell from 25 to 14 ms (`tools/job3d/sides.ail`).
- **`reach` is 30 from the start**, not 80: on that card a side of what stands within 30 took 1.3 ms of the program's
  time with the wait, within 300 3.0 ms, and the car's paint shows little of what is farther. A game for strong machines
  raises it.
- **What a side leaves out.** Finishes, grass, rain, contact shadows and the bed of water: none can be told in a picture
  128 pixels a side, and each would give the sides larger shaders. What changes the light of the whole street stays:
  probes, lying snow and the clouds' shadows. `prepare` makes the sides' pipelines and passes with the scene's own.
- `Timings.around_ms` is the time on the card of the last side known to be done. `gpu_ms` stays the frame's.
