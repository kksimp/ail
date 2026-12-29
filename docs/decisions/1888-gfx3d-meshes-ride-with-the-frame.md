# ADR 1888: On Vulkan meshes added and replaced are copied by the frame's own commands

- **Status:** Accepted
- **Date:** 2026-12-28
- **Decided by:** AI (delegated, ADR 0076)
- **Amends:** the Vulkan half of std.gfx3d.20 and std.gfx3d.73 ([ADR 1736](1736-gfx3d-load-limit.md)); follows [ADR 1887](1887-gfx3d-meshes-share-card-memory.md)

## Context

A new mesh is written to memory the computer and the card share, and the card copies it to its own. Each `update_mesh`
sent that copy as a submission of its own and waited until the whole queue was empty. So a mesh replaced while the card was
still drawing the last frame, or a side of a live environment, waited for all of that. A game that redraws two clouds
twice a second paid it each time. On an RTX 3070, 300 meshes replaced in one frame took 37 ms, nearly all in 300 waits.

## Decision

- `update_mesh`, and a frame that hands over new meshes, write the mesh to a stage and note the copy. The next commands the
  card gets, a frame's or a live side's, begin with all noted copies and one barrier. Nothing is submitted for a mesh alone
  and nothing is waited for.
- The copies stay noted until their commands were submitted, so a frame that fails before that loses none. A mesh replaced
  before its copy was sent takes the copy off the list.
- A stage is written again from its start once the fence of the commands that read it has passed. Stages grow from 512 KB
  to 8 MB; at most 16 MB are kept, more is freed one stage a frame.
- With more than 64 MB waiting, as when a world loads, the copies are submitted and waited for at once, so that loading
  does not need the whole world twice.
- Under a load limit the copy no longer shows on the clock. It counts as 100 ns for each KB, a bus of 10 GB a second.

## Measured

`tools/job3d/clouds.ail` on an RTX 3070 at 2560x1440, a side of a live environment being drawn, before and after:

| | before | after |
|---|---|---|
| two clouds of 16,900 points replaced, the call | 3.2 ms, longest 4.1 | 1.3 ms, longest 2.2 |
| the frame with that | 11.8 ms | 10.1 ms |
| 300 meshes of 10,000 points replaced in one frame, the calls | 271 ms | 140 ms |

What is left grows with the bytes: the clouds take 0.6 ms a megabyte, and the 300 meshes are about 200 MB, so some 115 of
their 140 ms are the writing. The rest is not measured apart; it holds the three waits of the 64 MB rule. A mesh made ready
ahead (`gfx3d.prepared`, std.gfx3d.75) is written by one copy.

## Rejected

- **A queue for copies alone.** Cards without one need this path all the same, and handing buffers from queue to queue
  costs a semaphore and two barriers a frame.
- **Submitting the copies at once without waiting.** One submission for each mesh is still 12 microseconds each, and the
  stages would need a fence each.
- **`VK_EXT_host_image_copy` or memory that both sides map.** Not on every card, and slower to draw from on most.

## Not changed

A picture that is added or replaced still waits for its copy ([ADR 1890](1890-gfx3d-pictures-ride-with-the-frame.md) ends that).
