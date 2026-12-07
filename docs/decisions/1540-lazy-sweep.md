# 1540. Native: the allocator sweeps the pages a collection leaves

- **Status:** Accepted
- **Date:** 2026-12-05
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none (no observable behaviour changes; `gc.stats()` ends the sweep before it reports, so `live_bytes` is unchanged, mem.gc.8)
- **Builds on:** [ADR 0564](0564-collection-trigger-and-sweep.md) (sweep), [ADR 1165](1165-sweep-skips-unreached-pages.md), [ADR 1413](1413-free-run-index.md) (free-run index), [ADR 1529](1529-parallel-sweep.md) (sweep ranges)

## Context

A collection stops every thread for its mark and its sweep. On
`tools/perfbench/latency/reqlat` (200,000 live sessions, cloud Linux host) the
sweep is about a third of the pause on one thread and, with ADR 1529, about a
quarter on four. Kaleb's coordinator approved this as step 1 of the low-pause
work: it shortens the default collector's pause, with no change to defaults
and no speed loss (2026-12-05). ADR 1529 rejected lazy sweeping for now
because of the goal and the heap walkers; this ADR settles both.

## Decision

1. After marking, `gc_sweep` resets the free lists and windows as before and
   then, when it may, only records the pages owed (`H_SWCUR` to `H_SWTOP`,
   heap state words 288-289) and ends the pause. The pause is counted then
   (`hg_pause`); the next goal waits for the sweep's live count.
2. The allocator sweeps 16 pages (a large block or a span counts as one page)
   each time it takes a page (`heap_pages_try`), and a size class with an
   empty free list and no page being filled sweeps up to 4 such batches
   before it takes a new page. Each batch's free chains go on the class lists
   at once, using ADR 1529's results blocks; page marks and mark bits are
   cleared as the eager sweep does.
3. Pages still owed are never handed out: the page walk steps over them, the
   free-run index stays off until the sweep ends, and in-place list growth
   (`he_pages`) does not take a free page among them. The heap does not grow
   while pages are owed: when no free run fits, 32 more batches are swept
   and the walk is tried again, so a program of large short-lived blocks
   reuses their pages as the eager sweep lets it (without this, a string
   built by repeated concatenation grew the heap to 3.6 GB instead of 56 MB). In-place growth keeps a
   block's mark bit, since the block may lie on a page not yet swept.
4. The sweep ends when the last page is swept: the live bytes are set, the
   next goal is computed as before (`gc_thresh`), and the index is rebuilt.
   It also ends, with no goal, at the start of the next collection (before
   marks are set again), when the heap limit is reached (before a collection
   is tried), and in `gc.stats()`.
5. The sweep stays in the pause (eager, ADR 1529 ranges) under
   `AIL_GC_VERIFY`, with the leak report on, and for the collection a full
   heap starts (heap word 291), which needs the room at once. Word 290 marks a
   pause already counted.

## Measurements

reqlat, 2,000,000 requests, cloud Linux host, worst pause: one thread about
150 to 97 ms; `AIL_THREADS=4`, four runs each, 48 48 50 45 to 48 33 35 45 ms,
all pauses together about 145 to 115 ms. p99 2.5 µs (was 3.5); p999 38 µs
(was 12), the sweep the requests now pay. Same output and peak memory.
Instructions (callgrind) against ADR 1529's head: gcchurn -0.3% to +0.1%, lzr 0.00%,
binarytrees and wordfreq 0.00%; the threaded gcints and alloc/gc_heap are
equal within their run-to-run spread (0.6%). Peak memory is the same on all
of them and on the gate's GC tests.

## Rejected alternatives

- **Sweep a class's own pages when it needs blocks** (per-class page lists):
  less sweeping per new page, but needs a list per class kept through every
  page change; the page-order batches reuse ADR 1529's code and keep the free
  lists in page order.
- **Count live bytes while marking** so the goal is set in the pause: a count
  per marked block in the hottest loop of the collector, against the
  no-slowdown rule; the goal a sweep later costs nothing.
- **Larger batches:** fewer calls, but each one is a longer stall for the
  request that pays it; 16 pages (about 270 KB) sweep in tens of
  microseconds.
- **Grow the heap while pages are owed:** no stall when a large block finds
  no run, but the heap grows by the goal every cycle on programs whose
  collections come before the sweep ends.
- **Lazy sweep only in an opt-in mode:** the shorter pause helps every
  program and costs nothing measurable, so it is the default.
