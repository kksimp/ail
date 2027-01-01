# 1930. Small meshes have 16-bit indices

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.gfx3d
- **Spec rules:** std.gfx3d.157 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

Every mesh's indices were 32-bit numbers, and so were the triangles kept last to first for cut-outs (ADR 1791). A mesh
of at most 65,535 vertices needs half of that, and nearly every mesh of a game is one. The Living Chronicle saw 70 to
100 MB more with every leaf and grass mesh prepared with the reversed list (issue 3444).

## Decision

`MeshShape.short` is set for a mesh of at most 65,535 vertices: its indices and its reversed list are 16-bit, in
`prepared`'s bytes and on the GPU. 65535 itself stays unused, so no renderer has to think about the number that ends a
strip. Vulkan binds each mesh with its own index type, and keeps each reversed list on a multiple of 4 bytes. Metal's
vertex functions read the index list themselves: they read it by 2 or by 4 bytes as one word at vertex buffer 10 says.

## Rejected alternatives

- **Vulkan alone.** `prepared` writes bytes before it is known which renderer takes them, so Metal would have to widen
  them on the way in.
- **Indexed draws on Metal.** They would let an M2 work out a shared vertex once. That is a change of how Metal draws,
  with its own timing to do, and 8 arguments a draw; not needed for the memory.
- **A second set of Metal pipelines for 16 bits.** Twice the pipelines to make, against one choice a corner on a value
  that is the same for the whole draw.

## Consequences

Index bytes on the GPU are halved for small meshes. Pictures do not change. `mesh_shape(mesh).bytes` is smaller.
