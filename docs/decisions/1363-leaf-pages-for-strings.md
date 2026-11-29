# 1363. Short strings live in leaf pages marked in a side map

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's standing goal of memory closer to C with no speed loss. No syntax and no new setting
- **Topic:** Native heap and collector
- **Spec rules:** [mem.gc.7](../spec/06-memory.md)
- **Amends:** [ADR 0562](0562-native-heap-size-classes-and-header.md) (headers and the mark bit)

## Context

Marking a string wrote its header (the mark bit) and the sweep read every block of every page holding a live one, so
a program with many live short strings paid a cache miss for each, twice per collection. Cachegrind on
`perfbench/text/gcchurn` (500,000 live strings): all but 4% of the last-level misses were in marking and sweeping,
split evenly. Collections cost enough that the heap goal widened to three times the live bytes (106 MB for 25 MB
live; C twin 21 MB). Narrowing the goal alone cost 7 to 10% of run time.

## Decision

Strings of 232 bytes or fewer (blocks of 16 to 240 bytes, header included) are allocated from 15 leaf classes, numbers
41 to 55, in pages of their own (page table tag 6, laid out as tag 1). A leaf page has no header marks: the mark of
a block is one byte of a side table (`H_LMAP`, 1,064 bytes a page, reserved with the heap and touched only for leaf
pages). `gc_find` sets that byte, and the page's `H_PMARK`, and returns 0, since a string has nothing to scan. The sweep
of a leaf page reads the bytes and writes only the free blocks, chaining them as before; a live string is never touched.
The four class tables of the state block and the threads' caches grow from 40 to 56 slots (`TB_SIZE` 2048).
`alloc_str` is the allocation (`str_new`, string concatenation): the same fast path as `alloc_raw` with the leaf
slots, so no extra test on any other allocation.

Not on Windows, which commits what it reserves and has no room for the table: strings stay in the ordinary classes
there. Under `AIL_LEAK` and `AIL_GC_VERIFY`, which read a mark in every header, `alloc_str` takes the ordinary classes
(the leaf slots stay empty). `gc_find_pure` finds a block without marking, for the leak report and the image dump.

## Options considered

- **Touch the next element's header ahead in the mark loop:** rejected, tried: 1.61 s against 1.46 s.
- **A mark bit in a side bitmap for every object:** rejected. Atomic or-ing is needed once threads mark in parallel
  (a byte per block needs none), and non-leaf objects need their header read anyway.
- **Leaf pages for all kinds that are never scanned (bytes, scalar lists):** later, if a program shows it. Their
  blocks are large, and a large block's header read is one miss per block, not per few bytes.
- **Narrow the heap goal instead:** rejected as the fix; it still costs time. With leaf pages the goal cap is a
  separate decision (A/B on the Mac).

## Rationale

ADR 1077 order: nothing changes for programs or diagnostics; speed and memory decide, and collection of string-heavy
heaps gets cheaper, which is what lets the goal shrink.

## Consequences

- A byte per leaf block of side table: 1 byte for every 48 or so bytes of live strings.
- `gc_find` has a second page kind (marking leaf blocks returns 0): `lk_visit`, `lk_list` and `image_obj` use
  `gc_find_pure`.
- Tests `gc_leaf_strings` (with `AIL_GC_VERIFY` and `AIL_THREADS=4`).
- Linux x86-64, 1 thread, main f9b9e74c, best of 5: gcchurn 1.41 s to 1.34 s at the same goal (106 MB; with the goal
  capped at 1.5 times live: 1.35 s and 68 MB, which slows `gc_heap` and is not part of this change). Callgrind
  instruction counts, base against this change: wordfreq 183059124 and 183059675, raytrace 296860995 and 296861443,
  binarytrees 181021252 and 181022467, splitline 3858206369 and 3808467260.
