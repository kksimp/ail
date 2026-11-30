# 1413. Large blocks take their pages from an index of the free page runs

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 23 — Compiler architecture
- **Amends:** the page search of `mem.gc.4` ([ADR 0562](0562-native-heap-size-classes-and-header.md)); issue #1755

## Context

`heap_pages_try` looks for the lowest run of free pages that fits by walking the page table
from the lowest free page, stepping over a large span by its first page's count. Two hints
shorten it (the lowest free page, and the length of the last request that did not fit). On a
heap of tens of thousands of pages that holds many short free runs, a request that fits none
still walks to the top, and a request shorter than the last failure walks again. The Garlic
browser measured about 31,000 instructions per large allocation and 14.5% of a page load in
`heap_pages_try`.

## Decision

A new file `heap_runs.ail` keeps the free runs below the heap's top, in address order, in an
array of 4096 `(first page, pages)` pairs.

- The page table stays the truth. The index is built by one walk when it is needed after a
  sweep (a sweep marks it stale), and is kept in step as runs are taken: `heap_pages_try` takes
  the lowest run that fits or, when none does, the run that ends at the top and continues into
  new pages; the in-place list growth of `heap_extend.ail` cuts the pages it takes.
- With more than 4096 runs the index is off until the next sweep and the page table is walked
  as before, so nothing is lost on a very fragmented heap.
- The policy is unchanged: the lowest run that fits, the same pages as before, so the same
  addresses and the same program output.

## Evidence

On a heap of holes of two pages and rounds of large strings of decreasing size, `heap_pages_try`
fell from 1.34 G instructions to 0.27 G in the index lookup; the whole program from 25.6 G to
24.5 G, and wall time of the longer variant from 27.4 s to 18.2 s user. Programs that never fill
the table with short runs do the same work (callgrind counts equal on a large-string churn
and a 1 MB list churn).

## Rejected alternatives

- **A free-list per size class of runs (buddy style):** it changes which pages a request gets
  and needs coalescing on every free; the sweep frees pages in bulk and already walks them.
- **A bitmap with a search hint:** it speeds the walk by a word at a time but a request that
  fits no run still walks the whole map.
- **Keeping runs between sweeps in the sweep itself:** it makes the sweep, which holds the
  world stopped, slower for every program, not only for those with large blocks.
