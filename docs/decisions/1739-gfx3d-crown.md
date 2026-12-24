# 1739. Tree crowns: leaf cards with the normals of one round body

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.67 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

A crown made of a few crossed leaf cards looks like what it is: each card is lit by its own flat normal, so the
crown flickers between bright and dark cards and has no lit side and no shaded side. Cut-outs (std.gfx3d.25), light through leaves (std.gfx3d.55) and sway already exist; what is missing
is the shape and its normals, and a program should not have to write that by hand.

## Decision

`gfx3d.crown(wide, tall, cards, leaf, seed = 1)` builds one mesh: many small cards spread through a ball, more of
them towards its outside, each facing its own direction and showing on both sides. Every corner's normal points out
from the middle of the ball. Light then shades the crown as one round body, shadows from the sun fall across it as
across a ball, and no card is black because it happens to face away.

- A mesh builder only: nothing changes in the three renderers, and a program that does not call it pays nothing.
  The crown is one item and one draw however many cards it has.
- Far levels of detail (std.gfx3d.52) are the same call with fewer, larger cards.
- The cards come from a fixed sequence seeded by `seed`, so a crown is the same on every machine and in every run.

## Rejected alternatives

- **A setting on `Instance` that bends normals in the shader** ("normals from the item's middle"). Works for any
  mesh, but needs a bit in the full instance record and code in every lit shader on three renderers, for what a mesh
  builder gives for free.
- **A whole tree builder** (trunk, branches, crown). Art for one kind of game; the crown's normals are the part
  that is a renderer technique.
- **Billboards that turn to the camera.** Cheap far away, but they need a pass of their own on each renderer and
  cannot cast a shadow that matches; fewer, larger cards cover the far case.
- **A random number source passed in.** `std.gfx3d` would need `std.rand`; a seed is enough and keeps goldens fixed.
