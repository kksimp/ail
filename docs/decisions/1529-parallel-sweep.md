# 1529. Native: the parked threads help sweep on heaps of 32 MB and more

- **Status:** Accepted
- **Date:** 2026-12-05
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none (no observable behaviour changes)
- **Builds on:** [ADR 0564](0564-collection-trigger-and-sweep.md) (sweep), [ADR 0944](0944-parallel-gc-marking.md) (parallel marking), [ADR 1165](1165-sweep-skips-unreached-pages.md)

## Context

`tools/perfbench/latency/reqlat` (200,000 live sessions, a request replaces
one) stops every request for the whole collection. On the cloud Linux host,
one thread: marking about 100 ms, sweeping about 55 ms. With 4 threads ADR 0944
already shares the marking (about 45 ms), so the sweep, still on the collector
alone, is more than half of the pause. Kaleb's coordinator asked to shrink the
current pauses with no change to defaults and no speed loss (2026-12-05).

## Decision

1. The sweep works on ranges of pages: `gc_sweep_range` sweeps pages `from` to
   `to` into a results block of its own (each class's free chain and its last
   block, the live bytes, the unscanned large bytes). `gc_sweep` joins the
   blocks in page order, so the free lists, live count and next goal are the
   same as one pass over the heap.
2. When ADR 0944's marking would use the parked threads (workers exist, the
   heap spans 32 MB or more, no `AIL_GC_VERIFY`, not deterministic), the sweep
   does too: the collector sets `GC_REQ` to 3, and each thread takes ranges
   (64 of them) by an atomic counter until none is left. Otherwise one thread
   sweeps one range, the whole heap.
3. A range that starts inside a large block or a mid-size span skips its
   continuation pages (tags 3 and 5); the range holding the first page sweeps
   it whole. Ranges write disjoint page-table entries, page marks and blocks.
4. Heap state words 285-287 hold the results blocks (mapped at the first
   collection, 58 KB), the next range and the ranges done.

## Measurements

reqlat, 2,000,000 requests, worst pause in ms over 5 runs each, AIL_THREADS=4:
before 110 87 89 95 97 / 120 94 122 97 102, after 54 67 58 64 71 / 67 66 56 62 58
(about 100 to 62). One thread is unchanged (one range, the same pass).

## Rejected alternatives

- **Lazy sweeping** (sweep pages when allocation needs them): takes the sweep
  out of the pause on one thread too, but the next goal needs the live bytes,
  which the mark would have to count, and every heap walker (census, leak
  report, verify, in-place list growth) would meet unswept pages. A larger
  change for a later ADR if one-thread pauses matter. Taken up by
  [ADR 1540](1540-lazy-sweep.md).
- **Incremental or concurrent marking:** needs write barriers on every pointer
  store; left for later by Kaleb's coordinator (no collector change for every
  program; an opt-in one is weighed only if pauses stay far above 10 ms).
- **One range per thread:** a thread whose range holds more live pages
  finishes last; 64 ranges balance it.
