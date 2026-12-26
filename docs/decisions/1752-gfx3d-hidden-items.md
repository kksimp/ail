# 1752. Items in view that stand behind something solid are not drawn

- **Status:** Accepted
- **Date:** 2026-12-24
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.78 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

`std.gfx3d` leaves out what is outside the camera's view (std.gfx3d.11) and draws everything inside it. Counted at
1920 by 1080 ([issue 3337](https://github.com/kksimp/ail/issues/3337)): in a village at eye height 81% of the items
in view reach no pixel, from a roof 47%, from 40 m up 10%, and in a shadow map 2%. A hidden item still costs its
record, its draw call and its vertices. So hiding can pay for the picture of a game played on the ground, never for
shadow maps, and it must cost next to nothing from above. It may never leave out something that would show.

## Decision

A mesh may carry a box that lies wholly inside its solid part: `Mesh.solid`, set by `mesh.hiding(low, high)` or
`mesh.hiding_all()`. The box is per mesh, so 500 houses share one and no item grows. It is the program's promise
that nothing shows through it; a house's box ends under its eaves and beside its open door.

Each frame `Hider.hide` takes the 96 largest such boxes in view, nearest first, and draws them into 256 by 144 cells
of depth on the CPU. An item is left out only when the rectangle of the box around it is behind those cells
everywhere. Three rules keep it from ever dropping something visible:

- A cell is written only when all of it is inside the box's outline, with the farthest depth the box's near side
  has anywhere in the cell. The near side is the farthest of the box's planes that face the eye, each a straight
  function of the cell's column and row, so its extremes are at the cell's corners.
- An item is tested with the nearest depth of its box over every cell its rectangle touches, less a margin of a
  millionth, so the GPU's own depth test would have said the same. A box with a corner behind the eye stays.
- A box counts only for an item nothing shows through (opaque, no cut-off, no shader, no sway, no joints), not when
  the eye is inside it, and not in a cell where it begins in front of the view's near side, where the GPU cuts it
  open.

A box is tested against the boxes drawn before it only, so never against itself, and one that is hidden is not
drawn. Shadows are planned from the full list: a hidden item casts its shadow.

With no solid box on any mesh the list is not touched. After a frame in which under a third of the items were hidden
the renderer rests for 60 frames, then tests one item in 8 to see whether a full frame would pay.

Measured on software Vulkan, a village of 20,234 items at 1920 by 1080: at eye height 10,001 of 10,484 items in view
are left out, the frame goes from 139 to 71 ms and the triangles drawn from 151,120 to 6,764; the test itself takes
1.5 ms. From 40 m up nothing is left out and nothing changes. Every picture compared is the same byte for byte.

## Rejected alternatives

- **Last frame's result from the GPU** (occlusion queries, or last frame's depth). Free on the CPU, but an item that
  comes into sight is missing for a frame.
- **Testing on the GPU within the frame.** Exact and needs no promise from the program, but the CPU waits for the GPU
  in the middle of every frame, and both GPUs need fragment shaders that write to a buffer.
- **The item's own box as the solid box.** A house's box holds its roof's slope, its eaves and its doorway, through
  all of which things show.
- **A field on the item.** Every item would grow, which the collector pays for at each of its runs, and 500 houses
  would repeat one box.
- **The whole silhouette at one depth, the box's farthest corner.** Simpler, but a long wall seen at a slant would
  hide only what is behind its far end.
- **Land as an occluder.** Hills hide the most in open country, but a land chunk's box is not solid. A program can
  place boxes inside the ground; a shape made from a chunk's lowest heights is left for later.
- **Hiding in the CPU rasteriser.** It is the reference the GPUs are compared with, and draws every item.
