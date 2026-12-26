# ADR 1848: A pose can be packed once and shared by a body's pieces

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Spec:** std.gfx3d.139

## Context
A body of ten meshes (skin, hair, clothes) holds one pose, but each item's
`pose` is its own list of matrices: it is packed for the GPU ten times a frame.

## Decision
`gfx3d.packed_pose(pose)` gives the bytes the GPU reads, and `Instance.bones`
takes them. Items near one another in `Scene.items` with equal bytes share one
copy. The renderer's processor time for 110 bodies of 10 meshes and 23 joints,
all moving (`tools/job3d/crowd.ail 110 200 [packed]`, Linux, median of 12):
3.86 ms a frame with a list per piece, 3.50 with packed poses.

## Rejected
- **Noticing equal `pose` lists, with no new field:** comparing two lists of
  matrices costs about what packing one does; no gain was measured.
- **Sharing by handle (poses added to the renderer, items naming one):** saves
  the comparison too, but adds a lifetime for the program to manage.
