# ADR 1847: A renderer can be asked to keep less of what the GPU has

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)

## Context
`Renderer` keeps every `Mesh` and `Texture` it was given, also once the GPU has
its own copy. The lists are 64-bit, so the copy in main memory is about twice
the card's (issue #3249). On a machine whose CPU and GPU share memory both count.

## Decision
`renderer.save_memory()` (std.gfx3d.138): from then on the renderer keeps of a
mesh its points, triangles, joints, weights, wind heights (`sway`, `flutter`)
and solid box, and of a texture
nothing but what a frame asks of it. Picking and culling answer as before.
Off by default.

With 50 meshes of 40,000 points with normals, uvs and colors and 20 pictures
of 1024 square (`tools/job3d/kept.ail`, Linux): 373 MB held before, 147 after.
For meshes without uvs and colors the lists shrink by a quarter only.

## Rejected
- **A one-vertex stand-in for each mesh** (the patch this came from): saves
  more, but `Renderer.pick` then finds nothing.
- **On by default:** later features may read normals or pictures on the CPU,
  and a program that does not need the memory loses nothing this way.
- **Keeping picking data as packed 32-bit bytes:** saves about half of what is
  left; it needs a second mesh form that picking and culling read. Possible
  later behind the same call.
- **Letting go lot by lot during the first upload:** would lower the peak while
  a world loads; not done.
