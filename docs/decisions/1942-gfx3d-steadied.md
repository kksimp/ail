# ADR 1942: a roughness picture's smaller sizes hold what its bumps would do

- Status: Accepted
- Date: 2027-01-01
- Decided by: AI (delegated, ADR 0076)
- Topic: graphics
- Spec: std.gfx3d.166 ([std-gfx3d.md](../spec/std-gfx3d.md))
- Extends: [ADR 1777](1777-gfx3d-materials.md)

## Context

Far away a normal map's bumps are smaller than a pixel. Its smaller sizes hold their mean direction, which is flat, so wet
asphalt or hammered metal turns into a smooth mirror with distance, and sparkles where a few bumps are left in a pixel.

## Decision

`gfx3d.steadied(roughness, normals)` writes the spread of the normals under each pixel of a smaller size into that size of
the roughness picture: the mean of the directions is shorter the more they part, and a highlight's width grows by the
variance (Toksvig's measure, with the variance added to the fourth power of the roughness as Kaplanyan and others do).

It is worked out once, while loading, for pictures that are there anyway, so **a frame costs nothing more** and the
renderers need no change. `std.gfx3d.pattern` does it for its own pictures.

## Alternatives

- **In the shader, from how the normal changes between pixels.** It also catches the mesh's own curves, but costs every lit
  pixel of every scene, and it sees only the bumps that are still there. It can be added to materials later.
- **By default in `add_texture`.** A renderer does not know which normal map a roughness picture goes with, and games
  would look different with no change of theirs.
