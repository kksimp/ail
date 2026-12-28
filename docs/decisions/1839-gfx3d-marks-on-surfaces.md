# ADR 1839: marks on surfaces are pieces cut out of the mesh

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.131, std.gfx3d.68

## Context

Dirt, cracks, moss, posters and bullet holes should lie on whatever surface is
there, lit as it is (issue 3474). Without them every such mark is painted into a
wall's one picture, and walls repeat.

## Decision

**A mark is a mesh, cut once.** `Stamp.cut` keeps the triangles of a mesh that
lie in a box and face it, cuts them at the box's sides and lays the picture over
them. The mark is then an item like any other: its own picture, normals,
roughness, lamps, shadows, tone and fog work, and it moves with its thing.

**It is drawn as a veil that is `laid`.** Veils already blend by a picture's
alpha with a lit shader, so there is no new shader, effect bit, binding or
record. `laid` moves them: after the solid items and before the shade of
corners, so that a mark in a corner is as dark as the wall, and in the order of
the list, so that a new mark covers an old one.

**`Marks` keeps those a game makes as it runs**: at most `most` of them, 64 by
default, the oldest going first, joined to one mesh and one draw.

**It does not flicker, by two things.** The mark lies half a millimetre off its
surface, for rounding close by. And it is drawn with a camera matrix that
brings it nearer (`laid_matrix`) by 6 steps of a 32-bit depth, for far away,
and by a share of the eye's distance from the world's middle, for the rounding
of places a kilometre from there. Measured with 40 camera places each from 1.5
to 300 units away, flat along the surface and from above, up to 4,000 from the
middle: no pixel of the surface shows through. Without the last part, a mark
1,400 from the middle vanished in some frames at 58 units.

## Rejected alternatives

- **Boxes drawn over the finished frame**, read from its depth. The renderers
  keep no color, normal and roughness of a pixel, so such a mark could only
  paint over the light already there.
- **Looking the boxes up in every surface's shader.** Every surface pays, also
  in scenes with few marks, and most on Apple's chips.
- **The devices' own depth offset.** Its unit differs between Metal and Vulkan
  drivers, and it knows nothing of how far from the middle the eye is.
- **A fixed distance off the surface** large enough for 300 units: it is half a
  metre, which shows from the side close by.

## Consequences

Cutting looks at every triangle of the mesh, about 0.1 ms for 1,000, so it is
for the moment a mark is made. A mesh that bends gets no marks yet. On an item
with `relief` a mark lies on top of the stones, not between them.
