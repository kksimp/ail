# 1877. A thread that waits for the graphics card counts as parked for the collector

- **Status:** Accepted
- **Date:** 2026-12-28
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 13 — Memory management
- **Spec rules:** amends `mem.gc.2`, `ffi.cb.4`
- **Builds on:** [ADR 0563](0563-conservative-mark-sweep-collector.md) (threads park), [ADR 1074](1074-c-structs-by-value-and-callbacks.md) (C callbacks), ADR 1872 (the log that showed it)

## Context

A stop of the collector waits until every thread is parked. A thread asleep in the runtime's own waits (a lock, a task, a
socket) counts as parked, but a thread asleep in a C call did not, because the runtime cannot know what a C function does.
`std.gfx3d` and `std.gpu` sleep in the card's driver until a frame or a computation is done. In a game's log of a 7 minute
walk, 117 of the 119 stops that waited more than 4 ms for a thread waited for the main thread, and all 117 while it waited
for the card (the longest 15.9 ms). Every other thread stood still meanwhile.

## Decision

Inside `std`, a C function can be declared as a wait:

```
extern c "ail:wait /usr/lib/libobjc.A.dylib" fn objc_msgSend_parked(receiver int, selector int) int
```

The library after `ail:wait ` and the name without `_parked` say which function it is. The call parks the thread, calls the
function, and does not come back to AIL code while a stop is going on: the thread waits at the door, and helps to mark, as one
that wakes from a lock does. It is for `std` and its tests: no new syntax, and not a promise to programs.

**What such a call must keep to:**
1. It gets integers and pointers only, at most six, and everything it reads or writes while it sleeps is C's own memory
   or a block one of its arguments points into. The arguments stay where the collector looks for them, so such a block is kept,
   and blocks never move.
2. It must not call back into AIL. If it does, the program ends with `ffi.cb.4` before any AIL code runs.
3. Nothing is allocated between parking and the door.

**Where it is used:** `waitUntilCompleted` (Metal), `vkWaitForFences`, `vkQueueWaitIdle`, `vkAcquireNextImageKHR` and
`vkQueuePresentKHR` (Vulkan), `cuStreamSynchronize` (CUDA), and the same waits of loops the compiler runs on the card. The structures
these get are made with `mem.alloc` or are handles of the driver, and lists and bytes are copied into the card's buffers before the
work is handed over.

**Not covered:** the driver's other long calls, such as compiling pipelines ([ADR 1945](1945-driver-calls-count-as-parked.md) adds Vulkan's), and the predictions of
`std.neural` on Apple's own accelerator, whose call gets objects made from AIL data and needs its own check.

## Consequences

A stop no longer waits for the card. A program with one thread makes the same call as before, without parking. A wait costs one
small allocation and the two steps of parking more, 0.07 microseconds in a Linux container, against waits of a tenth of a millisecond and up.

## Rejected alternatives

- **Every C call parks:** a C function may hold AIL data the collector does not see, and short calls would pay for it.
- **Asking the card in a loop with short sleeps:** the loop would be a stop point, but each frame would end up to one sleep late.
- **An attribute on `extern`:** new syntax for a handful of calls inside `std`.
- **A thread of its own that waits for the card:** two switches of thread for each frame.
