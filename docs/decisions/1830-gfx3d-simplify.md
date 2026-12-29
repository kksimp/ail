# 1830. `std.gfx3d.simplify`: far meshes made from near ones

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.122 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1815](1815-gfx3d-detail.md)

## Context

`std.gfx3d.detail` picks a level for each thing, and the program had to bring the levels. Models made by hand for
afar differed from the near ones in outline and color, which showed as a pattern where two levels fade.

## Decision

A module of its own, `std.gfx3d.simplify`, in plain AIL with no change to a renderer. `levels(mesh, from)` takes the
pixel limits of a `detail.Kind` and returns a mesh for each level after the first; `simplify` makes one, by size or by
a number of triangles.

- **Method.** Edge collapses by quadric error (Garland and Heckbert 1997) with normals, colors and texture places in
  the error (Hoppe 1999), in passes sorted by cost.
- **Pixels.** A level is made for the largest size it is drawn at and may be off by one pixel there by the method's
  estimate, which counts the farthest point of a patch, not its mean. A border, a seam or the edge of a color may move
  half as far, because that is what a fade showed.
- **Vertices** keep a near vertex's color and joints exactly. Their place, normal and texture place are those that suit
  all the surface they stand in for: with places left on the near surface, arms got thinner with each level.
- **Joints.** A vertex that falls onto one with other joints costs the distance times the share that differs, so rings
  of vertices stay at an elbow.
- **Thin cards** (hair): each stays by its share of a pixel's width, and those that stay are made as much wider, so the
  crowd covers as much as before. Eight or more open strips make a crowd; a lone strip stays.
- **Linings.** Where a cloth has two faces closer than the first limit and 1/400 of the height, the inner one goes, or it
  would come through the outer one. An opaque item is drawn from both sides, so the outer face shows from inside too. A
  see-through item (alpha below 1) shows front faces only and then has no inside.
- **What lies under.** A trial on six outfits showed dark slits in a gown: its lining, a loose part, lay 5 to 7 mm
  inside, over the 1/400 that counts as one cloth, so it stayed and came through. Two loose parts closer than two
  pixels can't be told apart at a level and each may be off by one, so there the lining goes, and so does what lies
  hidden under another part: an arm in a sleeve, a skirt under an apron. Fewer triangles, too: the gown went from 2,905
  to 2,133 for 113 pixels and from 1,614 to 1,121 for 41. Only different loose parts count, so a finger or a board
  keeps both sides.
- **One outfit, many people.** `Coarse.laid_on` puts a level on another mesh with the same vertices, so a crowd in
  the same clothes needs the slow work once.
- **The same everywhere.** One thread, ties by place in the mesh.

## Measured

The first game to use it, The Living Chronicle, tried `off` 1 and 2 on six outfits in every pose. At real size 2 can't
be told from 1 and has about half the triangles (a gown 1,531 and 615 at 113 and 41 pixels, a jacket 1,050 and 394), so
2 is the advice; the default stays 1, which holds for any mesh. Left as known limits, seen only enlarged: a notch in a
cloak's collar, a skirt through the lap of a sitting apron, trousers through a long jumper.

The figure of `tools/job3d/coarser.ail` (53,328 triangles: folds, a belt, arms on joints, 540 cards of hair, a cape
of two sides) gives 9,386, 4,968 and 1,620 triangles for 400, 120 and 40 pixels, in about 143 ms for all three on one
core of a cloud machine and 112 ms on an M2. At those sizes the outline and the colors match in a rest pose, with bent arms and from
behind; the hair is a pixel wider at 40. The same tool compares any `.glb` with models made by hand, at the same number
of triangles, and `tools/job3d/coarser.py` gives the distance of the outlines in pixels.

## Rejected alternatives

- **Levels that share the near mesh's vertices.** Two levels add about a third to a mesh's memory, so that is the most
  it could save; it needs changes in three renderers, and vertices could not move to where they fit.
- **Joints averaged over the vertices that fall together.** More than four joints would have to be cut back again, and
  the pictures did not ask for it.
- **Error over several poses** (DeCoro and Rusinkiewicz 2005). Costs time for each pose; the cost by joints was enough
  in walking and sitting.
- **Moving the lining in by the limit.** At coarse levels it came out on the other side of the body, as a dark lump
  beside the outline; moved less, it came through the front.
- **Merging the two faces of a cloth into one sheet.** A lining often covers a part of the cloth only, and its rim left
  holes and dark patches.
- **Holding each surface off the next while edges collapse.** Every step would ask what lies near, and both surfaces
  would keep triangles for a gap that nobody sees. Leaving out what is hidden is quicker and coarser.
- **Only a number of triangles.** It says nothing about what is seen, and the size is what `detail.Kind` already knows.
