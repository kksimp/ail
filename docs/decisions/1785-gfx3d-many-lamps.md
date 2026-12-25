# ADR 1785: many lamps in std.gfx3d are found by a grid of cells over x and z

- Status: Accepted
- Date: 2026-12-25
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.87
- Amended by: [ADR 1788](1788-gfx3d-cells-automatic.md) (cells from 4 lamps on, with the field or without)

## Context

A scene has at most 32 lamps and every lit pixel looks at each of them. A
town at night has more (issue 3417, second part). Asked for: 256 or more,
where a pixel looks only at the lamps near it, the picture the same as
looking at all of them, and nothing changed for a scene that does not ask.

## Decision

`Light.many_lamps`. With it, and more than `MANY_FROM` (8) lamps, the first
256 lamps count. They are sorted into a grid of 64 by 64 square cells over
the world's x and z that holds every place a lamp reaches; a cell lists the
lamps whose reach touches it, and a surface looks at the lamps of the cell
its place is in.

- **Cells in the world, not in the view.** The issue proposed blocks of the
  view, 16 by 9 by 24, sorted again whenever the camera moves. Cells over
  the ground depend on the lamps alone: the lists are worked out when a
  lamp changes and not otherwise, a pixel finds its cell from its place with
  two multiplications, and the same lists serve see-through items, the
  processor renderer and any camera. Lamps mostly stand along the ground, so
  two dimensions sort them well.
- **One block of floats, `gfx3d.many_block`,** for the three renderers:
  where the cells lie, a first and a count for each cell, three fours of
  floats a lamp, and the lists. Vulkan has it after the frame's block in the
  same buffer, Metal in a buffer of its own (bytes handed over with a draw
  are limited to 4 KB there), the processor reads the list.
- **The same picture.** A lamp gives no light at its reach and beyond, so a
  list that holds every lamp within reach gives what looking at all lamps
  gives; each list rises, so the sums are added in the same order. A lamp
  is listed a little beyond its reach, for places that a renderer's own
  arithmetic puts in the neighbouring cell.
- **Lists limited to 16,384 numbers.** When lamps with long reaches would
  need more, the cells are made twice as wide until they fit; at worst all
  lamps are in one cell, which is the loop over all of them.
- **Only above 8 lamps.** With few lamps the look-up costs more than it
  saves; the picture is the same either way.
- **An effect bit, `EXTRA_MANY`,** so the shaders of other scenes do not
  hold the code.
- **Shadows and halos keep the first 32.** Lamps that cast shadows are the
  first of the order as before, so their numbers stay; halos and the fog
  are drawn for the first 32 lamps.

## Rejected alternatives

- **Blocks of the view (the issue's plan, as two engines do):** sorts by
  depth too, so it copes with lamps stacked in height, but must be redone
  every frame the camera moves (0.1 to 0.3 ms guessed for 200 lamps) and
  needs the view's numbers in every shader that lights. Worth returning to
  if a game stacks many lamps over one place.
- **Tiles of the screen with a pass over the depths first:** needs every
  item drawn twice or a compute shader; `std.gfx3d` has neither.
- **Raising `MAX_POINT_LIGHTS` to 256 with the plain loop:** 256 lamps a
  pixel.
- **Counting more than 32 lamps without being asked:** a scene with 40
  lamps would change its picture.
- **A grid over the two widest axes of the lamps:** general, but the axes
  would be data in each shader; worlds in `std.gfx3d` have y up.

## Consequences

- The Vulkan frame buffer grows by 143 KB for every renderer that lights;
  Metal makes its 143 KB buffer for the first scene with many lamps.
- A lamp far from the others stretches the grid and makes every cell
  larger. A game with lamps spread over kilometres should hand over the
  lamps near the camera.
- No code was ported.
