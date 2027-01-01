# 1933. Items that come and go leave the others as they are

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.gfx3d
- **Spec rules:** std.gfx3d.58, std.gfx3d.104

## Context

A renderer keeps, from frame to frame, where each item of a scene is, what its record holds and the shadow squares drawn
before. All of it goes by the item's number in `scene.items`, and was thrown away when the number of items changed. So
in a game that loads and drops places as its player walks, a frame with one tree more placed every item of the world
again and drew every kept shadow square again. Such frames come every few steps.

## Decision

When the number of items differs, or some of 16 items looked at are neither the mesh nor the place their number had,
`Scene.place` finds for each item the one it was before: the same mesh, place, size and turns, looked for first where
the item before it was followed by it, then by a table of places. What is kept for it moves to its new number. Only an
item found nowhere is placed, and only it, and what was taken out, count as changes for the shadow squares:
`Places.came` has the old numbers and `Places.lost` the balls around what went.

Nothing changes in how a scene is written, in a picture, or for a frame whose list stands as it was.

## Measured

`tools/job3d/world.ail 20000 24 48 27 slow lit lampshadows comes`, in which one thing beside the land comes or goes
each frame; 20,576 items, lavapipe on a 4-core cloud machine, the middle of 20 frames:

| ms a frame | before | now | with no thing coming |
|---|---|---|---|
| placing items, light and shadow squares | 7.9 | 3.1 | 2.8 |
| planning the draws | 11.4 | 6.1 | 7.5 |
| sides of lamps' shadow maps drawn | 24 | 0 | 0 |

The times of one machine differ by about 1 ms from run to run.

Placing and planning alone, for 20,000 items: one item added at the end 8.7 to 3.6 ms; one taken out near the front and
one added at the end, so that nearly every item has another number, 6.9 to 6.2 ms.

## Rejected alternatives

- **A name or number a program gives each item, kept for life.** It makes the search needless, and every program would
  have to keep the numbers right. The search costs under a millisecond, only in frames where the list changed.
- **Only adding at the end and taking from it.** Games put new places in the middle of the list and take old ones out.
- **Following in order only, as a text diff does.** A list is often emptied by putting its last item in the place of the
  one that goes, which has no order to follow.
