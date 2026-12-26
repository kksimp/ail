# 1762. Native: the mark helpers also sweep, at once

- **Status:** Accepted
- **Date:** 2026-12-24
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none (no observable behaviour changes)
- **Builds on:** [ADR 1761](1761-mark-helpers-for-one-thread.md) (mark helpers), [ADR 1529](1529-parallel-sweep.md) (parallel sweep), [ADR 1540](1540-lazy-sweep.md) (lazy sweep)

## Context

With one thread the sweep is lazy (ADR 1540): the collection ends after
marking and the allocator sweeps a few pages each time it takes one. That
keeps the sweep out of the pause, but not out of the frame. On a mostly live
heap the allocator finds few free blocks after a collection, so it sweeps
most of the heap, alone, within the frame or two after the pause. Measured
with ADR 1761's helpers (1.6 GB live, 4 shared x86-64 cores): pause 44-53
ms, yet the longest frame 83-91 ms.

A game feels its longest frame, not the collector's pause.

## Decision

1. A collection that has mark helpers (ADR 1761) sweeps at once, with them:
   `gc_lazy_start` declines, and `gc_par_sweep` hands the page ranges of ADR
   1529 to the helpers (`gch_sweep`, `gc_sweep_work`). The ranges are joined
   in page order, so the free lists are those of one thread's sweep.
2. A program without helpers (a small heap, short pauses, one core,
   `AIL_GC_HELPERS=0`) keeps the lazy sweep.
3. A program with a pool is unchanged: it sweeps at the collection, as issue
   2727 decided.
4. Collector changes for interactive programs are judged by the longest
   frame of a run, with the pause as a second figure.

## Measured

Same machine and heap as ADR 1761, 600 frames, 3 runs each:

| | longest frame | longest pause |
|---|---|---|
| one thread, lazy sweep | 130-181 ms | 91-140 ms |
| helpers mark, lazy sweep (ADR 1761 alone) | 83-91 ms | 44-53 ms |
| helpers mark and sweep | 61-71 ms | 55-65 ms |

The helpers' sweep takes 10-12 ms; the allocator's lazy sweep of the same
heap cost about 36 ms of the frame after the pause.

## Rejected alternatives

- **A lazy sweep for a program whose pool is idle at the collection** (the
  first plan for this number). Measured with three idle workers: pause 62 ms
  to 44-54 ms, longest frame 68-70 ms to 84-95 ms. Worse where it counts.
- **Helpers sweep beside the running program.** The sweep would leave both
  the pause and the frame, but the allocator and the helpers would share the
  free lists and the page table while the program runs: locks or per-range
  lists on the allocation path. Left until the low-pause work shows whether
  it is needed.
- **Spreading the lazy sweep thinner** (fewer pages per page taken). The
  allocator sweeps because it needs free blocks; on a mostly live heap a
  smaller batch only makes it grow the heap instead.

## Consequences

The reported pause of a single-threaded program with a large heap is about
10 ms longer than with ADR 1761 alone and its longest frame about 20 ms
shorter. `gc.stats()` pause figures alone no longer tell which build is
better for a game; time the frames.
