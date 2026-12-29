# ADR 1891: On Vulkan pictures share blocks of the card's memory

- **Status:** Accepted
- **Date:** 2026-12-29
- **Decided by:** AI (delegated, ADR 0076)
- **Follows:** [ADR 1887](1887-gfx3d-meshes-share-card-memory.md) and [ADR 1890](1890-gfx3d-pictures-ride-with-the-frame.md)

## Context

Since [ADR 1890](1890-gfx3d-pictures-ride-with-the-frame.md) a frame waits for no picture's copy, but each picture still
had an allocation of its own. A game that loads its land as the player drives gets some 16 pictures a second.

## Decision

- Pictures of at most 8 MB with their smaller sizes get a place in shared blocks, by the rules meshes have (ADR 1887). The
  blocks are a second set: a card may ask that buffers and images in one allocation lie far apart.
- A live environment, which is drawn on, and a larger picture keep an allocation of their own.
- When the driver refuses memory for a picture, the renderer waits, lets go of what was dropped, and asks once more, as for a
  mesh.
- One empty block of each set is kept, at most 32 MB.

## Measured

`tools/job3d/clouds.ail` on an RTX 3070 at 2560x1440: a frame in which a new picture of 5.6 MB arrives takes 0.65 ms longer
than one without, where it took 1.25. Nothing else changed.

## Rejected

- **One set of blocks for meshes and pictures.** It would save at most one half-empty block, and every place would need the
  card's `bufferImageGranularity` between a buffer and an image.
