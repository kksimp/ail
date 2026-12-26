# 1803. `std.chains`: coats, capes, long hair and ropes as chains of points

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.chains.1-12 ([std-chains.md](../spec/std-chains.md)), std.gfx3d.97, std.gfx3d.98 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

A character's coat, cape, skirt or long hair that is part of the body's mesh moves as a board. A game written in AIL
asked for garments that lag behind a walker, swing past when they stop and catch the wind, for crowds, with more of it
near the camera than far away. `std.gfx3d` already skins a mesh by joints (`Instance.pose`), so the missing piece is
what moves the joints.

## Decision

A module of its own, `std.chains`, that knows nothing of pictures. A garment is a set of chains of points below
roots; a program says every frame where the roots are, where each point would be with no movement, and which
capsules the cloth lies against, and reads the points back. No new syntax.

- **One `Chains` for a scene, flat lists of numbers.** A crowd is no more objects for the collector than one coat,
  and a step is one loop. Measured on a cloud x86-64 core: 200 coats of 18 points with two legs each, 0.47 ms a
  frame; 0.26 ms with no legs.
- **Fixed steps of 1/120 s**, at most 4 a call, with what `set` gave spread over them. Cloth moves alike at 30 and
  60 frames a second, and a long frame does not make it race.
- **Lengths are put right last**, after bodies. Cloth that stretches is seen at once; cloth 5 mm inside a leg is
  not. A body never pushes a point farther out than its place at rest lies, so a garment posed close to the body
  stays there.
- **The wearer's movement is partly taken along** (`free`, `follow`): with all of it felt, a runner's coat streams
  out flat, which cloth on a body does not do.
- **A place that jumps, or a number that is no number, puts the garment at rest** instead of whipping or spreading.
- **Wind is a speed in metres a second with the gust of std.gfx3d.42**, one gust a chain, so cloth and leaves move
  in time. `scene.air(speed)` makes it from the scene's wind.
- **`gfx3d.pose_chains` writes the joints in place, in a fixed order**: joint `first + chain * points + link`, at
  the top of its link, turned by the shortest way from the link's direction at rest. The matrices passed already
  hold the rest pose, so no bind shape is given twice. `pack_chains` writes the same into packed bytes.
- **Levels:** `effort` (full, one cheap step, asleep) and `fade`, which gives the share to pass as the writers'
  `mix`. At share 0 the joints are as with no chains, so a far figure can be a mesh without them and changing
  between the two shows nothing. Which garment is at which level is the caller's choice, from distance or size
  on screen.
- **`linked`, `ring`, `tied`** for skirts that keep their width and ropes held at both ends.

Off unless used: a program that does not import the module is unchanged, and pictures of scenes without it are the
same.

## Alternatives

- **A mass-and-spring cloth of triangles.** Folds and collisions of cloth with itself, but ten to a hundred times
  the points for a coat and a solver that needs many rounds to stay stiff. Chains with skinning give the lag and
  swing that is seen at a few metres for a few microseconds a garment. Rejected for now; nothing here is in its way.
- **Inside `std.gfx3d`, working on matrices.** One import fewer, but a server or a test that only wants where a rope
  is would pull in the renderer, and matrices made each frame are garbage (`Mat4` holds a list). Rejected: numbers in
  the solver, one writer beside the renderer.
- **Bodies before lengths.** Nothing ever inside a leg, but links stretch by centimetres when a leg swings fast.
  Rejected after trying both in pictures.
- **A step as long as the frame.** Half the cost at 60 frames a second, but a garment that swings differently at 30,
  and one that explodes after a long frame. Rejected; `LIGHT` is that step for far garments, by choice.
- **The gust at every point.** Ripples along a chain, which is not seen under 1 m of cloth, for a sine a point.
  One a chain measured 13% cheaper. Rejected.
- **The solver decides the level from the camera.** It would need the camera and the screen; the detail system of
  `std.gfx3d` is the one place for that. Rejected.
