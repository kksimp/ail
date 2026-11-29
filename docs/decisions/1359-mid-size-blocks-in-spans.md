# 1359. Mid-size blocks are packed in spans of pages

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's standing goal of memory closer to C with no speed loss. No syntax and no new setting
- **Topic:** Native heap
- **Spec rules:** [mem.gc.6](../spec/06-memory.md)
- **Amends:** [ADR 0562](0562-native-heap-size-classes-and-header.md) (size classes and large spans)

## Context

Blocks above 8,192 bytes took whole 16,960-byte pages, one block to a page, so a block of 11 KB wasted a third of its
page and, with the part of the page never touched rounded up to system pages, about 3 KB of resident memory. On
`perfbench/big/matmul1400` (rows of 1400 ints, 11.2 KB) that was 62 MB against 46 MB for C.

## Decision

Three size classes above 8,192 bytes: 10,240, 12,288 and 14,336 (classes 37 to 39), each carved from a span of pages
(5, 3 and 7), so a span wastes under 4%. The page table gets tag 4 (first page of a span: class, block size, page
count) and tag 5 (later page: the first page's index). `gc_find` divides to find the block in a span (the reciprocal
trick of the small pages is for one page), the sweep handles a span like a small page, and `AIL_GC_VERIFY` and the
`AIL_GC_STATS` census read spans. Mid-size blocks are taken under the allocation lock and never from a thread's
cache; the fast paths for blocks of up to 232 bytes are unchanged. Blocks above 14,336 bytes stay large spans.

## Options considered

- **A smaller page:** rejected. The page size (16,960) was chosen to spread cache sets (ADR 1158).
- **Classes up to a page (16,384):** not needed: a block of 14,337 to 16,384 bytes in one page wastes under 12%.
- **Blocks that cross pages in one span of many pages, with no classes:** rejected as a larger change to marking.
- **Thread caches for the new classes:** rejected. A refill takes whole spans of megabytes; mid-size allocations are
  rare per byte and the lock is cheap beside them.

## Rationale

ADR 1077 order: nothing changes for programs or diagnostics; memory then speed decide, and the speed is unchanged.

## Consequences

- A list built by `push` past 8 KB now copies once at each of the three new sizes, where it grew in place as a
  large span (`heap_extend.ail`). Lists above 14 KB grow in place as before.
- Test `gc_mid_blocks`.
- Linux x86-64, 1 thread, main f9b9e74c: `matmul1400` 62 MB to 51 MB and 5.9 s to 5.5 s (best of 5; C twin 46 MB,
  2.85 s). Callgrind instruction counts, base against this change: wordfreq 183059124 and 183059148, raytrace
  296860995 and 296861004, lzr 1908870654 and 1908883108, splitline 3858206383 and 3858013325. Best-of-5 wall times of
  14 other programs are within the noise (-7% to +3.6%).
