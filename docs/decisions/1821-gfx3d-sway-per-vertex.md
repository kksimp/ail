# ADR 1821: a height above its plant's foot for each vertex

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.114
- Amends: [ADR 1692](1692-std-gfx3d.md)

## Context

The wind leans a point by its height above the item's origin (std.gfx3d.42).
A field merged into one mesh has one origin, so on uneven ground its plants
lean by the slope under them, not by their own height (issue 3470).

## Decision

- **`Mesh.sway`, one number a vertex:** the height above its plant's foot,
  used where the item sways. `Instance.sway` scales it as before.
- **The gust stays at the vertex's own place,** as for every swaying point. A
  gust taken at the item's origin would move a whole field in step.
- **A GPU holds it in the color stream.** A mesh with `sway` packs red and
  green into the first of the three floats, under -1, which tells the vertex
  shader, puts blue in the second and the height in the third. No stream, no
  pipeline and no byte of an item's record is added, and a mesh without `sway`
  is laid out and drawn as before.

## Rejected

- **A vertex stream of its own:** every mesh would bind one, or every pipeline
  would have a second form (there are two already, for bent meshes).
- **The joints' stream:** 32 bytes a vertex and four matrices read for each.
- **One gust for each plant:** needs the foot's place as well as its height,
  two more numbers a vertex, for a difference a narrow plant does not show.

## Consequences

- A mesh with `sway` has its colors in 1023rds in red and green.
- Every vertex shader of a mesh reads the color stream, the shadow map's too:
  one more fetch a vertex there.
- The box used to leave items out takes the mesh's height as the most any
  plant in it stands; a larger number may be cut off at the picture's edge.
