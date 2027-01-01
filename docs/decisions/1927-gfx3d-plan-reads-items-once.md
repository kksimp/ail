# 1927. A frame's plan reads each item once

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.gfx3d
- **Spec rules:** none changed

## Context

In a world of 20,576 items of which 11,600 are in view (`tools/job3d/world.ail 20000 N W H slow lit lampshadows`),
working out what to draw was two thirds of a renderer's own processor time a frame, 6.3 of 9 ms on a cloud machine.
Recording the draws was 0.6 ms. An item is some 400 bytes, so a large list of them fits no near cache, and a frame
walked it six times: to place the items, to list the drawable ones, to ask which effects they use, to see what shadows
they cast for lamps, to group them into draws and to write their records.

## Decision

- `Scene.place`, which must read every item, also keeps `Places.marks` (`Instance.mark`: drawn for the eye, see-through,
  gone, and what its lamp shadow depends on) and `Places.uses` (`Scene.item_uses`). The list of drawable items,
  `Places.eyed_into`, `Scene.held_lamps` and the choice of shaders read those instead of the items. Metal's list is
  made after the items are placed, as Vulkan's was.
- The walk that groups items into draws also writes the part of each record that holds the item's look, and the record
  is put together from that and what `Places` keeps, without reading the item again.
- An item's pose, in lists of its own, is read only when its mesh bends; numbers that are 0 for most items are not
  worked out for those.

What is drawn and every byte of the records stay as they were.

## Measured

The same world at 48 by 27 pixels on lavapipe, a loaded 4-core cloud machine, middle of 153 frames each:

| ms a frame | before | now |
|---|---|---|
| placing items, light and shadow squares | 1.68 | 1.98 |
| planning the draws | 6.31 | 4.77 |
| both | 7.95 | 6.69 |
| both, the quickest tenth | 6.41 | 5.56 |

## Rejected alternatives

- **One draw for each mesh, with the pictures in one array** (issue 3379). Recording is 0.6 ms here; planning was ten
  times that.
- **Keep an item's look from frame to frame and write it anew when it changes.** To find out whether it changed reads
  as much as writing it does.
- **Records that stay on the GPU, with a list of numbers each frame.** It would save the copies, and needs every vertex
  shader of both backends to fetch its record from a buffer. To be looked at if the copies ever dominate.

## Consequences

A new number of an item that a frame asks of every item belongs in `Instance.mark`.
