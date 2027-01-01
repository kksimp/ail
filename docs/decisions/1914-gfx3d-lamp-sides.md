# 1914. A lamp's shadow squares draw only what reaches them

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.gfx3d
- **Spec rules:** std.gfx3d.58 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1725](1725-gfx3d-lamp-shadows.md)

## Context

A lamp that casts shadows has six squares of the shadow map. Each of them drew everything within the lamp's reach,
though most things lie on one side of it. The Living Chronicle measured a night market (issue 3697): 705,414 triangles
in 1,488 draws for its lamps, of which 154,749 in 323 draws reach the square they were drawn into.

Metal keeps the sides in whose direction nothing changed since the frame before. Vulkan, so Windows and Linux, drew all
six sides of every lamp anew every frame, also over a street where nothing moved.

## Decision

- Vulkan keeps lamps' squares as Metal does, by the same `Scene.held_lamps`: the pass that takes up the map of the
  frame before, made for the sun's squares in turns (std.gfx3d.104), empties and draws only the sides to draw.
- `Places.lamp_faces` tests an item's box against the planes between a lamp's sides. `Scene.plan_kept` with `faces`
  leaves out what reaches into no side that is drawn, and gives each side what reaches into it.
- A batch of alike items around a lamp, such as a market's lanterns, is split by side: one draw for each side with that
  side's items. A mark on the whole batch, as in The Living Chronicle's patch, saves nothing when one mesh hangs all
  around the lamp. An item that reaches into two sides then has two records.
- Both renderers count a texture that arrives late as a change, so that the holes of a cut-out come into kept squares.

## Measured

`tools/job3d/market.ail`, 2 lamps, triangles of the lamps' squares in one frame, and the whole shadow map on lavapipe
(software, so only the proportion counts), the sun's three squares included:

| people walking | before | now | shadow map before | now |
|---|---|---|---|---|
| 0 | 1,541,760 | 0 | 71.7 ms | 37.2 ms |
| 12 | 1,741,440 | 314,000 | 82.1 ms | 64.5 ms |
| 40 | 2,355,840 | 435,856 | 105.6 ms | 78.9 ms |

The pictures agree in every pixel. The program's own time is 0.07 ms more with 12 people and 0.07 less with none.

## Rejected alternatives

- **The ball around an item** (`lamp_sides`, which says what a moved item spoils). It names over a quarter more sides, and
  more for long and flat things such as roofs and walls.
- **Keep what stands still in a second map and draw only what moves over it.** It would save most of what is left with
  people around, for 16 MB more and a copy a frame. To be looked at if a game shows that it needs it.
- **All six sides in one pass, the side chosen for each triangle on the GPU.** It needs a feature that cards of the
  supported range may lack, and sends each triangle as often.

## Consequences

`tools/job3d/market.ail` compares and times the two ways on any GPU. `AIL_3D_CLOCKS=1` prints the draws and triangles of
each lamp (`Scene.lamp_tally`).
