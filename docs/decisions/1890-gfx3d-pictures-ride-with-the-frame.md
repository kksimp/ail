# ADR 1890: On Vulkan pictures added and replaced are copied by the frame's own commands

- **Status:** Accepted
- **Date:** 2026-12-29
- **Decided by:** AI (delegated, ADR 0076)
- **Amends:** the Vulkan half of std.gfx3d.17, std.gfx3d.30 and std.gfx3d.74; follows [ADR 1888](1888-gfx3d-meshes-ride-with-the-frame.md)

## Context

[ADR 1888](1888-gfx3d-meshes-ride-with-the-frame.md) left pictures as they were: each was a submission of its own, and the
program waited until the queue was empty, so also for a live environment's side still being drawn. A picture larger than
any before it had the one staging buffer freed and allocated anew. A game that loads its land as the player drives met one
frame of 24 ms, 23.6 of it in the draw call, when a picture of 1024 by 1024 pixels (5.6 MB with its smaller sizes) came.

## Decision

- A picture's bytes are written to a stage, the ones meshes use, and its copy is noted. The next commands the card gets begin
  with the copies of the meshes, then those of the pictures. Nothing is submitted for a picture alone or waited for.
- A picture written into the image there is waits on the card, by a barrier, for the frame that still reads the old one.
- A picture replaced before its copy was sent takes that copy off the list; so does one that is removed.
- Pictures count toward the 64 MB that may wait, and under a load limit as 100 ns for each KB, both as meshes do.
- The staging buffer of its own is gone.

## Measured

`tools/job3d/clouds.ail` on an RTX 3070 at 2560x1440, a side of a live environment being drawn, the middle of the frames:

| | before | after |
|---|---|---|
| no picture | 8.3 ms | 8.3 ms |
| a picture of 5.6 MB replaced | 10.4 ms | 8.8 ms |
| a new one of 5.6 MB | 9.7 ms | 9.5 ms |

A new one costs 0.7 ms more than one replaced: its image and memory are made. No frame of the old build came near the
24 ms the game met once, so this does not show that frame cured.

## Rejected

- **Pictures in shared blocks of memory, as meshes.** A picture has one allocation, made in the frame it arrives. Images and
  buffers in one block need room between them on some cards (`bufferImageGranularity`), so it would be a second set of
  blocks. Left to [ADR 1891](1891-gfx3d-pictures-share-card-memory.md).
- **Making the smaller sizes on the card.** Those of a cut-out keep its share of holes (std.gfx3d.25), which a blit does
  not, and the picture would differ from the CPU's.

## Not changed

A picture with dyes that is replaced still waits for the queue before its old images are freed.
