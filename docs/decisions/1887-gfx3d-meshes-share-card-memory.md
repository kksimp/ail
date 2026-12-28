# ADR 1887: On Vulkan meshes share blocks of the card's memory, and a dropped one is let go later

- **Status:** Accepted
- **Date:** 2026-12-28
- **Decided by:** AI (delegated, ADR 0076)
- **Amends:** the Vulkan half of std.gfx3d.20 ([ADR 1692](1692-std-gfx3d.md))

## Context

Each mesh had a `VkDeviceMemory` of its own. `update_mesh` and `remove_mesh` freed it, allocated the next one, submitted
a copy and waited for the whole queue. On an RTX 3070 at 1440p, 300 meshes dropped in one frame cost about 130 ms before
the drawing began: `vkFreeMemory` 56, `vkQueueWaitIdle` 50, `vkAllocateMemory` 24. A wait also covers
whatever else the queue holds, so one dropped mesh could cost a frame. A mesh with no points still held an allocation of
16 bytes, and handles are not reused, so the allocations held only grew: Vulkan promises 4,096 of them.

## Decision

- Meshes lie in shared blocks. Each keeps a `VkBuffer` of its own, bound at an offset that follows its own
  `VkMemoryRequirements`: size, alignment and memory types. A mesh of 8 MB or more, or one whose requirements the blocks'
  memory type does not meet, has memory of its own. `gfx3d.Rooms` keeps the places; it holds numbers only, so it is tested
  without a card.
- A new block is as large as all blocks so far, at least 2 MB and at most 32 MB, so a small scene holds little.
- A mesh without points takes nothing: no buffer, no memory, no copy.
- What is dropped or replaced goes on a list with the frames that may still read it, a window's frame and a side of a live
  environment. It is let go when their fences say that they are done, a quarter of the list or 64 at a time, so that a
  thousand dropped at once cost no frame much. A block that ran empty is freed when another empty one stays.
- When the driver refuses memory, the renderer waits for the card, lets everything on the list go and asks once more.
  When it refuses again the call fails, names the bytes held, and the handle keeps its old mesh.
- Textures are let go the same way. A removed one gives its memory back; the white picture stands in its place.

A lost device reads nothing more, so what waits is let go at the next call. The renderer has no `close`: a program that
ends leaves the blocks, like all its other GPU memory, to the driver.

Metal needs none of this: `newBufferWithBytes` does not wait, and a command buffer keeps what it uses alive.

Now the frame that drops the same 300 and the 60 after it all take under 3.1 ms; without a drop the longest of 120 is
2.3. 300 added in one frame take 16 ms instead of 53. The allocations held stay at 18; they
went from 1,408 to 2,608 before. A mesh that is replaced still waits for its own copy.

## What it costs

Memory. For the start of a walk in a game (1,288 meshes, 126 KB on average) the blocks hold 192 MB for 162 MB in use, in 10
allocations instead of 1,288. Over 8,000 later changes at most 31 MB were held and not in use
(`tests/cases/std_gfx3d_rooms.ail`). In general that is the last block's unused part, one empty block, and the gaps.

## Rejected

- **One large buffer with an offset for each mesh.** The same saving, but every bind, barrier and copy would carry an
  offset, and the validation layer could no longer tell one mesh from the next.
- **A pool of old allocations by size.** No fit for meshes of odd sizes, and the count of allocations stays high.
- **Waiting for the frames under way before freeing.** Simple, and the very wait this removes.
- **Blocks of a fixed 32 MB, or of 256 MB as the common allocators have.** A program with three cubes would hold them too.
