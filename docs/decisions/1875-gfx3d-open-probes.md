# 1875. Probes in the open are handed to the card without being made

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.149 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

The Living Chronicle lights open land with one box of 2,048 to 8,192 probes around the player and works the light out
itself. All of them change at once, every few seconds while walking. To hand them over it made a `Probes` and called
`update_probes`: over 1.2 million numbers in several lists, 8 to 12 ms for 8,192 probes on our Linux box before the
making of the `Probes`, and they measured frames of 16 to 24 ms. 84% of the numbers are each probe's map of how far
it sees, which a graphics card never reads in a cell with nothing between its probes.

## Decision

`renderer.update_open_probes(handle, grid, sides, share)` takes what such a program has: 18 numbers for each probe
and how much of the ambient light they replace. On a graphics card the buffer is 208 bytes, the box's place and size
with -1 for its first probe, which tells the shaders that every cell is clean; the light goes into the picture the
card already reads. 8,192 probes take under 1 ms on the thread that draws. `probes.in_the_open(grid, sides, share)`
makes the same probes as a `Probes`, for the software renderer, which `update_open_probes` calls itself.

## Rejected alternatives

- **Packing on another task** (The Living Chronicle's patch: `ForCard`, `for_card`, `put_probes`). Every game would
  have to know that handing over probes is slow and move it off the drawing thread.
- **Faster `packed` alone.** 5 MB still have to be written and copied to the card for 8,192 probes.
- **Sending only the probes that changed.** All of them change when the sun moves or the box follows the player.
- **Spreading an update over frames.** Half a box would show light of another place.
- **A buffer of full size with the maps left empty.** No shader change, but 5 MB written for each update on Metal,
  where an update takes a new buffer.
