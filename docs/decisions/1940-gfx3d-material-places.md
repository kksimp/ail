# ADR 1940: a material differs by piece, patch and age

- Status: Accepted
- Date: 2027-01-01
- Decided by: AI (delegated, ADR 0076)
- Topic: graphics
- Spec: std.gfx3d.164 ([std-gfx3d.md](../spec/std-gfx3d.md))
- Extends: [ADR 1939](1939-gfx3d-materials.md)

## Context

A picture of bricks repeats every metre or two, and the eye finds the repeat at once. Real walls differ brick by brick,
have stains larger than any picture, and are dirtiest in the joints, at the foot and where they are old.

## Decision

- **By piece.** `Cells` says how the picture is laid: how many pieces, how far rows are moved, a cut for a long and a
  short piece, the joints. A piece's numbers are drawn from its place, counted on past the picture's edge, and the item's
  seed, so they do not repeat with the picture. From 6 pixels for a piece down to 2 the differences fade to their mean.
- **By patch.** Soft noise over the world's own metres, by the two axes the surface runs along, so it goes on over the
  seams between items. `moves` takes the picture's place instead, for what moves.
- **By shape.** Grime where the picture of heights is low, wear where it is high, and the foot by how high the place is
  above the item's `at`.
- **By age.** One number of the item's scales all three.
- **Whole-number noise.** Places are mixed with a permutation polynomial under 169, whose every step is exact in 32 bits.
  A hash of fractions, as many shaders use, gives the CPU's 64-bit numbers and a GPU's 32-bit ones different bricks.

## Alternatives

- **Textures with more pieces.** Memory grows with the area, and the repeat only moves.
- **The same differences painted into vertices.** They need a vertex for each brick.
- **Three noises for the three axes (triplanar).** No seam where a curved surface turns from one axis to the next, for
  three times the work. Patches are soft enough that the seam does not show on flat walls, which most of them are.
