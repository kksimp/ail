# 1791. `gfx3d.prepared(mesh, reversed: true)` writes a cut-out mesh's reversed triangles ahead

- **Status:** Accepted
- **Date:** 2026-12-25
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.75 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1736](1736-gfx3d-load-limit.md)

## Context

A device that draws the cut-outs' depth first (std.gfx3d.25) draws their colors with each mesh's triangles last to
first, so that of two at one depth the same one shows as in a single pass. The Vulkan device made that list in the
frame that first drew the mesh with a cut-off, by a copy on the GPU with one piece a triangle, since the program's
own list may be gone by then. On an RTX 3070 in The Living Chronicle that frame paid 0.56 ms for 11,000 triangles
and up to 1.45 ms when five meshes came at once, in frames of 4 ms, after the fixed cost of a buffer for each list
was removed. Half of it is the driver taking the pieces, which no loop of ours shortens.

## Decision

`gfx3d.prepared(mesh, reversed bool = false)`. With `reversed` the bytes also hold the triangles last to first
behind the indices, and `MeshShape.back` says where. The game already calls `prepared` on a task of its own, so the
frame makes nothing: the list is uploaded in the mesh's one copy and drawn from the mesh's buffer. `mesh_shape` of a
prepared mesh is the shape it was prepared with. A mesh without the list is drawn the same; its list is made in the
frame that first needs it, as before. No new syntax.

It costs 4 bytes an index (12 a triangle) of the mesh's bytes and of the GPU's memory, for the meshes the game asks
it for. Off by default, so programs that exist use no more memory.

## Alternatives

- **The list for every prepared mesh.** No parameter, and never a frame that makes one, but 10 to 35% more GPU
  memory for every mesh of a world, most of which are never cut-outs. Rejected.
- **Make it where the mesh is uploaded.** The device does not know then that the mesh will be drawn with a cut-off,
  so it is the first alternative again.
- **Draw without the list until it is there.** The order inside a mesh shows where two of its triangles lie at one
  depth, so the picture would differ for those frames; the only exact way is the whole depth pass off for the
  frame, which costs the card more than the list does. Rejected.
- **A field on `Mesh` saying it is a cut-out.** The cut-off belongs to the item, not the mesh (std.gfx3d.11); a
  second place to say it could disagree. The parameter asks only for bytes.

## Consequences

Metal reads a prepared mesh's streams by their own ends and never reads the list. A device that has no depth pass
for cut-outs ignores it.
