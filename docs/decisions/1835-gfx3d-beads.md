# ADR 1835: drops of rain that stand on an item

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.127

## Context

Rain wets what faces up (std.gfx3d.49), and cloth all over (std.gfx3d.126).
The sides of a car stayed as in dry weather, though paint and glass in rain
are covered in small round drops, each with its own glint.

## Decision

1. **`Finish.beads`: how many drops stand side by side across the item's
   picture,** 0 for none. The drops lie in the picture's space, so they follow
   a car that drives and a door that opens.
2. **Drops are worked out, not drawn from a picture:** two layers of squares,
   each turned its own way, with at most one drop a square, placed by
   `puddle_hash`. A drop turns the normal and is as shiny as a puddle. Water
   (`wetness`, `rain_take`, `rain_cover`) makes them appear one after another
   and grow. Fewer stand where the surface faces down.
3. **A drop is as smooth as its size on the screen lets it be:** the more
   of a drop's half width a pixel is, the rougher (`bead_rough`). So each large
   drop holds a sharp glint of every light, far from the paint's own highlight
   too, while a mirror a few pixels wide would only glitter. Each layer fades as its squares go from eight
   pixels wide to four.
4. **Close form only,** by the finish's `near`. A wet car far away looks as it
   did.
5. **An effect bit of its own,** `EXTRA_BEADS`: only a wet frame with a finish
   that has `beads` draws with shaders that hold the code, and there an item
   without drops skips it by a branch. Without the bit, wet cloth in a scene
   with no drops paid 0.1 ms at 2560x1440 on an RTX 3070 for the branch alone.
   The frame's data grows by 32 bytes, one float a finish.

## Rejected

- **The width of a drop in metres.** The size of a square would have to come
  from how the place changes from pixel to pixel. It differs a little from
  frame to frame, and that moves drops far from the picture's corner by whole
  squares: they would swim. A count needs no such number.
- **The place in the item's own space.** Right on any mesh, whatever its
  picture, but three more values for each vertex of every item, and three
  layers mixed by the normal for each pixel.
- **The place in the world.** Drops would slide over a car that moves.
- **A normal map of drops.** It is one more picture for a game to make and
  bind, and cannot let drops come and grow with the rain.
- **A steeper drop.** The glint moves to the rim and gets smaller: twice the
  sparkle when the camera moves, and the drops look like dark dots.
- **Drops that run down.** Later, if a game asks.

## Consequences

- Where a picture lies on two parts of a mesh, mirrored or not, so do the
  same drops; at a seam a drop is cut off. Both are hard to see on small drops.
- Where the picture is stretched, so are the drops.
- Drops 8 mm apart fade from about 1.5 m and are gone at about 3 m at
  1920x1080 with a view 40 degrees high.
