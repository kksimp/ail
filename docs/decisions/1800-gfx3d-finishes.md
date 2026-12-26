# ADR 1800: finishes, and pixels a metre as the number detail goes by

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Amended by: [ADR 1820](1820-gfx3d-finish-not-material.md) (that a finish makes an item a material, and `finish_code`)
- Spec: std.gfx3d.89

## Context

Materials (ADR 1777) light every surface as one kind of stuff. Skin, cloth
and hair want more (issues 3298 and 3210), and the figures that need them
hold several kinds in one mesh and one draw: a head is skin, hair cards,
eyes and teeth; a coat piece is wool, leather, buttons and a hand. The
designer asked on 2026-12-25 that detail follow what the player can see: the
best shading on a face a metre away, a cheap form far off, with lower
hardware as the case to plan for. A plan for choosing meshes and movement
the same way is open as issue 3455.

## Decision

1. **A table and two numbers an item.** `Scene.finishes` holds at most 8
   `Finish`es; `Instance.finish` and `Instance.finish_over` name two. The
   red of the roughness map says where each is, in three bands that also
   carry strength: the first finish from red 0 (full) to just under the
   middle, the plain material within 0.0235 of 0.5, the second from just over
   the middle to red 1 (full). Blended texels between two regions pass
   through plain, so an edge never shows the wrong finish, and a picture of
   8 bits can say plain although it cannot hold 0.5.
2. **The finishes travel with the metal.** The record's float for `metal`
   holds `metal + 2 * (finish + 1) + 32 * (finish_over + 1)`. An item with no
   finish keeps its record to the bit, and the record does not grow.
3. **Pixels a metre.** `Camera.pixels_per_metre(at, height)` is
   `height * zoom / (2 * distance)`, by distance from the eye and not by
   depth. A shader gets the same number from the eye's place and one float,
   so nothing an item is added. A lower resolution lowers it by itself.
4. **One scale for a scene.** `Scene.quality` multiplies it for every
   finish; a program on slow hardware, or the detail system of issue 3455,
   turns everything down in one place.
5. **Close and far.** A finish is full from `Finish.near` pixels a metre and
   its far form at half of that, mixed smoothly between, a pixel at a time,
   so nothing pops and a long coat can be fine at the collar and plain at
   the hem.

This change adds the table, the numbers and their functions. It draws
nothing new: the skin, cloth and hair a `Finish` can hold come one by one.

## Rejected alternatives

- **The finish in the gloss float, as `-1 - rough - 2k`** (the issue's
  plan). That float also says whether a cut-out keeps its normal, in four
  ranges; more ranges there would have every shader decode them, also the
  ones with no material code.
- **A hard split of red at 0.5 into two finishes.** A piece of clothing needs
  three states (skin, plain, cloth), and a hard test flickers where regions
  meet in the smaller sizes of a picture.
- **A second mask picture.** One more texture read for every pixel of a
  figure, and one more picture for a game to keep.
- **Detail by distance in metres.** It ignores zoom and resolution: in a
  talk at 27 degrees of view a face is 2.5 times larger than its distance
  says.
- **Detail by the change of the world place across a pixel.** Free in a
  shader, but it falls on a surface seen at a slant, and the processor
  cannot work out the same number for an item.
- **Detail an item, on the processor only.** One level for a whole item
  pops, and the record has no room for it.
- **The function on the scene.** The detail system keeps views with no
  scene; the camera holds the angle of view.

## Consequences

- Naming a finish makes an item a material; its picture changes at once if
  it was lit by `shine` and `gloss`.
- Pictures made for other tools often keep occlusion in red. A game sets a
  finish only on items whose roughness map it wrote for this.
