# ADR 1833: depth on surfaces, by the heights in a normal map's alpha

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.125, std.gfx3d.23

## Context

A stone wall with a normal map is lit as if it had depth, but seen from the
side its stones hide nothing (issue 3467). Meshes with every stone are too many
triangles for a street.

## Decision

**The line of sight is followed below the surface** until it meets the heights
of a picture (relief mapping, a published method; no code was taken), and all
the item's pictures are read there. 4 places are asked looking straight at the
surface, up to 13 along it, and one straight cut between the last two gives the
place without steps showing.

**The heights are the alpha of `normals`.** It was unused, so depth needs no
picture, binding or memory of its own, and the read that gives the normal is the
one that could give the height. `with_heights` joins the two.

**`relief` is in the world's units**, so a picture laid larger or smaller keeps
its depth. The way the pictures grow over the surface comes from the change to
the next pixel, as for normal maps; meshes carry nothing new.

**Pictures keep the size of the place on the mesh.** Taken from the moved place,
each stone's edge would read a tiny copy and shimmer.

**It ends at a distance, 15 by default**, fading from two thirds of it. Beyond,
no height is read. The distance, the depth and whether the relief shades itself
travel in the place of the record's cut-off, which such an item does not have,
so a record is not longer.

**Edges are soft and small stones flat.** Where one stone hides the next the
picture jumps, and the samples of a pixel do not help, as they share one color.
So a stone the sight just clears is mixed in by how much of the pixel it covers;
only such pixels read two pictures again. And the depth fades where it is under
4 pixels. Against the same view drawn 16 times larger, a near wall and floor
come 6 and 8 in 100 closer and flicker 8 less while walking, and far cobbles
flicker nearly as little as with a normal map alone.

## Rejected alternatives

- **Turning normals that face away at an edge.** Measured with the soft edges:
  no nearer to the large picture.
- **A picture of its own for the heights.** One more binding on three renderers
  and a fourth picture for each material.
- **Drawing finer triangles near the eye.** Work for each mesh, and the devices
  differ in what they offer for it.
- **Moving the pixel's depth too**, so that things stand between the stones. It
  switches off the early depth test for the whole pipeline.
- **A scene-wide distance.** A cliff and a coin want different ones, and the
  detail system can set an item's.

## Consequences

Outlines stay flat, so deep relief shows at the edge of a wall. Compressed
normal maps in BC5 have no room for heights; such a picture is kept plain or in
BC7 at the same size.
