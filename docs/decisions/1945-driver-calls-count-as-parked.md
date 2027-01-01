# 1945. A thread in a long call of the Vulkan driver counts as parked for the collector

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 13 — Memory management
- **Spec rules:** amends `mem.gc.2`
- **Builds on:** [ADR 1877](1877-card-waits-count-as-parked.md) (waits for the card), [ADR 1903](1903-a-quarter-of-the-pool-marks.md)

## Context

ADR 1877 lets a stop of the collector go ahead while a thread waits for the graphics card, in four Vulkan calls whose
purpose is to wait. Other calls of the driver can take just as long. Building a pipeline compiles its shaders, memory of the
card is allocated and freed by the operating system, and handing over work can wait for a lock the driver holds on another
thread. A frame copied back out of the card's memory is one long `memmove`. Every other thread stood still meanwhile.

## Decision

`std.gfx3d` and `std.gpu` declare these calls `ail:wait` too:

- handing over work: `vkQueueSubmit`, `vkBeginCommandBuffer`, `vkEndCommandBuffer`;
- memory: `vkAllocateMemory`, `vkFreeMemory`, `vkMapMemory`, `vkBindBufferMemory`, `vkBindImageMemory`;
- buffers and images: `vkCreateBuffer`, `vkDestroyBuffer`, `vkCreateImage`, `vkDestroyImage`;
- shaders: `vkCreateShaderModule`, `vkCreateGraphicsPipelines`, `vkCreateComputePipelines`, `vkDestroyPipeline`.

In `std.gfx3d` a copy of 256 KiB or more between the program and the card's memory goes the same way.

They keep to ADR 1877's conditions: at most six integers or pointers, every structure they read is the C library's or a
`std.mem` block, none calls back into AIL, and a copy's two ends are its arguments, so the collector keeps their blocks.

**Not covered:**
- `vkCreateSwapchainKHR` and the other calls that take a window: on Windows they may send that window messages, and its
  procedure belongs to the program.
- `vkGetQueryPoolResults`, which has eight arguments and is called once the card is done.
- The `vkCmd*` calls, which only write to memory, thousands of times a frame.

## Consequences

A stop no longer waits for the driver in these calls. The call itself takes as long as before: a frame that builds a pipeline
is still late, but the program's other threads are not held up with it. A call costs about 0.07 microseconds more, tens of
them a frame.

## Rejected alternatives

- **Every Vulkan call:** `vkCmdDrawIndexed` and its like are called thousands of times a frame and return at once.
- **A thread of its own for the driver:** each call would pay two switches of thread, and the frame waits for the answer anyway.
- **All copies parked:** a copy of a few kilobytes is over before the thread has parked.
