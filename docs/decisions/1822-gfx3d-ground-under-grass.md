# ADR 1822: the ground under grass is changed in the lit shaders

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.115
- Amends: [ADR 1807](1807-gfx3d-grass.md)

## Context

Grass (ADR 1807) darkened the ground between its stalks with a shader
written in AIL (std.gfx3d.41) that the game put on the item under the
field. That took the scene's four `params`, darkened the whole item, paths
and bare earth too, and did nothing for an item with `layers`. The first
game to use it has one mesh a square of ground with one baked picture of
grass, paths and paving, so it ran with `floor` 0.

Its trial also showed the field's end: past `reach` the bare hill was much
lighter than the grass in front of it. Blades far off show only their tips
and hide the dark ground between them, so no fade of the blades towards the
ground's own colour can meet both sides. The ground has to take the colour
the grass has.

## Decision

- **The renderers change the ground themselves.** A field with a `floor`
  over 0 makes every lit pixel in its square, on its ground or within
  `GRASS_OVER` (0.3) units above it, keep a share of its lit colour:
  `1 - floor` at the camera, and from half the `reach` on the mean colour
  of the field's far blades over the ground's colour
  (`Scene.grass_far`). Past `reach` the ground keeps that colour. No
  shader on the item, no `params`, and layered grounds take part.
- **By the cover.** The share is taken by the cover's alpha between its
  four nearest pixels, so paths and bare earth keep their colour.
- **The height test fades** over `GRASS_OVER`, so a rock in the field does
  not get a line; below the ground counts as on it, since a game's ground
  mesh and its `Ground` differ by a little.
- **A grid, not a loop.** The fields' squares are laid over an 8 by 8 grid
  in the grass's floats; a pixel reads one cell and one field. Where two
  squares share a cell the first field has it.
- **An effect of the lit shaders** (`EXTRA_LAWN`, bit 4194304), built ahead
  with the others, so no frame waits and a scene without such a field runs
  none of the code. Vulkan binds the grass's floats and the grounds' words
  to the frame's set (bindings 9 and 10), Metal as buffers 3 and 4 of the
  mesh fragment shader. Nothing is added to the frame's block or to an
  item's record.
- **Blades follow the same sums:** a foot is the changed ground's colour,
  blades sink to it, and three-point blades far off have no foot, since a
  foot the ground's colour made them 10 levels too bright.
- **`gfx3d.grass_shaded` and `Scene.grass_floor` are removed.** They were
  never on `main`.

Measured on the CPU renderer over flat ground, one even green: the mean of
a patch from 5 to 125 units, over the field's end at 100, is red 60 to 64,
green 86 to 90, blue 33 to 35. The Vulkan shader draws the CPU renderer's
picture (`tools/job3d/gpu.ail`, 0 of 256 blocks differ).

**Amended 2026-12-28.** The Living Chronicle asked whether every wall and
roof in a field's square reads the field before its height is looked at. In
the Vulkan shader it did: 40 of the field's numbers at once. Now the last
free number of a field's part of the block is `gfx3d.lawn_top(field,
ground)`, a height over all of the field's ground, and a pixel at or over
it is done before it reads the ground, in all three renderers; the Vulkan
shader reads the rest in steps, each where it is first needed. No pixel of
a picture changes. A check of the distance is not possible: the ground
keeps the grass's colour past the blades. A height for each cell of the
grid would sort out more walls among hills higher than houses, for 22 more
numbers a frame; it waits for a scene that needs it.

## Rejected alternatives

- **Keep the AIL shader on the item.** Darkens paths, takes `params`, no
  layered grounds, and every game has to wire it.
- **A bit in the item's record** naming the ground item. No float of the
  record is free, and a rock on the ground would still need the height
  test.
- **Fade far blades to the ground's own colour.** The near field then has
  to match a ground it mostly hides: the line moves and stays.
- **A member of the frame's block for the fields.** 16 floats hold one
  field; the grass's floats are there already, so they are bound instead.
- **A loop over the fields for each pixel.** Twenty square tests a pixel on
  the whole ground; the grid is one read.
