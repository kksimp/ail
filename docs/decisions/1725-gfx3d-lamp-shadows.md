# 1725. The nearest lamps can cast shadows

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.58 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1712](1712-gfx3d-shadow-steps.md)

## Context

Only the sun cast shadows. A lamp lit the far side of a wall and the floor under a table, which is most of what makes
a night street or a room look flat. A game has many lamps and can afford shadows for a few.

## Decision

`Light.lamp_shadows int = 0`: how many lamps cast shadows, at most `MAX_LAMP_SHADOWS` (4). The renderer picks the
lamps nearest the camera's eye each frame and puts them first (`Scene.lamps_in_order`); the rest light as before. No
new syntax.

Each such lamp has six squares, one for each side of a cube around it, in the last quarter of the shadow map that is
there: 256 texels a side for one or two lamps, 170 for three or four. A square holds depth along its axis from
`LAMP_NEAR` to the lamp's reach. The lookup picks the side with `cube_side`, moves the surface two texels along its
normal (`lamp_shift`), and counts the 9 texels around, clamped to the square. The sun keeps three quarters: at most
three steps, and a single step is one quarter (1024 texels a side in place of 2048).

The casters of a lamp are the items whose box reaches into its range (`Plan.lamps`), also ones the sun's map leaves
out. All three renderers read the map by texel, so they agree as they do for the sun.

## Alternatives

- **A cube texture for each lamp.** The usual way, with filtering across sides for free. It needs new textures,
  passes and bindings on Vulkan and Metal, and a second kind of map in the CPU renderer; squares in the map that
  exists need one more loop in each. Rejected. The cost is a seam where two sides meet, which the clamp keeps to one
  texel.
- **Two paraboloid halves for each lamp.** Two squares in place of six, but straight edges bend unless meshes are
  finely cut, and game meshes are not. Rejected.
- **A map of their own for the lamps**, leaving the sun's 2048 whole. One more depth texture and binding on each GPU
  and 16 MB more; a scene with lamps' shadows is mostly a night or indoor scene, where the sun matters least.
  Rejected for now; `shadow_reach` gives the sun's quarter back its sharpness.
- **Every lamp casts.** Six draws of its surroundings for each lamp, each frame. A limit the game sets keeps the cost
  the game's choice. Rejected.
- **The program names the lamps that cast** (a field on `PointLight`). More control, but every game would sort by
  distance itself, and the order of the list would have to match on every backend. The nearest few is what a player
  sees. Rejected.
- **Softer edges with distance from the caster.** Needs a search of the map for each pixel. Left out.

## Consequences

- With `lamp_shadows` above 0 the sun's shadows are coarser unless `shadow_reach` is set, and `shadow_steps` 4
  becomes 3.
- Each lamp that casts draws the casters within its reach six times, into small squares; a scene is copied once a
  frame to put the lamps in order.
- A lamp inside a mesh, or nearer than `LAMP_NEAR` to one, is not shadowed by it.
- Lamps beyond the first `MAX_LAMP_SHADOWS` nearest still shine through walls.
