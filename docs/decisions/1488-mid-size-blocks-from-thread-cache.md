# 1488. With threads, 10 to 14 KiB blocks come from the running thread's cache, and a refill takes several

- **Status:** Accepted
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority
  and asked for the par issues to be worked (kksimp/ail#1641, #1648, 2026-12-03)
- **Topic:** 11 — Concurrency
- **Spec rules:** amends [conc.par.24](../spec/11-concurrency.md)
- **Amends:** [ADR 1348](1348-par-region-cache-and-spin.md)

## Context

ADR 1348 gave blocks of 232 to 8192 bytes a per-thread cache. The mid-size classes above them (10240, 12288 and 14336
bytes, spans of several pages) were still taken under the global allocation lock, and a refill from a class's free list
took one block above 8 KiB. On ail-llm's CPU decode (Q4_K_M 1.5B file, 4 equal cores, cloud x86-64) a list of
1,536 floats (12,288 bytes, class 39) is made per row block in each chunk: gdb counted about 76,000 such locked
allocations in 10 steps, and strace about 250 waits on the allocation lock a token, the main thread's included.
Workers looked idle between regions (issue #1641), but a longer spin (200 us to 1 ms, every region) and a longer
caller spin changed neither the sleeps nor the time beyond noise.

## Decision

With threads, a block of up to `MID_MAX` (14336 bytes with its header) comes from the running thread's cache:
`tb_mid` serves it with no lock, and `alloc_slow` refills the cache under the lock. A refill of a mid-size class takes
the free list's next blocks, at least four (`TB_TAKE_MIN`) for any class above 256 bytes, else a whole new span
(`mid_span`, now only tagging the pages) carved in the thread's cache. Larger blocks are unchanged. A collection
flushes the caches as before, so the sweep, the page tags and the collector's view of spans are unchanged.

Measured (same binary but the runtime, alternated, 5 runs each, 48 tokens, median): 4,200 ms before, 3,914 ms after
(7%); allocation-lock waits per 16 tokens 5,045 before, 2,679 after; tokens identical. The cloud box is noisy (one
build spans 3.8 to 4.4 s); on the M2 the change is neutral (64 tokens, median 2,262 ms before and 2,249 after with `AIL_THREADS` unset, 2,861 and 2,856 with 8 threads; tokens identical): with 4 workers the lock was not contended there.

## Rejected alternatives

- **Longer worker or caller spin between regions:** no change in sleeps or time on the same run; the workers wait on
  the allocation lock, not for the next region.
- **Fusing back-to-back regions (#1641):** the same measurement says the gaps are not where time goes.
- **Bigger refills of every class (`TB_TAKE` 16 KiB, `TB_TAKE_MID` 64 KiB):** 2,262 lock waits instead of 2,679 and no
  faster on the median; more memory sits in caches between collections.
- **Lock-free shared free lists:** larger change to the collector's sweep for what the cache already gives.

## Consequences

A thread may hold up to a span (50 to 100 KiB) of each mid-size class it uses until the next collection; with 64
threads that is bounded by a few MiB. Allocations above 14 KiB (large spans) still take the lock. Test:
`tests/native/run/par_alloc_span.ail`.

## Amendment (2026-12-22, kksimp/ail#2640): a thread's run for large blocks grows with its use

Issue 2727 gave each thread a run of 16 pages for blocks above `MID_MAX`, cut without the lock. Tasks that make many such
blocks still queued: a run held three blocks of 5 pages, and a block over 6 pages always took the lock. A run now doubles
each time the thread takes one, up to 64 pages (`LR_MOST`) and a 64th of the heap goal (`LR_SHARE`), and a collection halves
it; from a grown run a block of up to a quarter of its pages is cut. Blocks are cut from the end of the run, so a cut changes
one page tag of the rest instead of all of them.

Four tasks on a 4-core cloud x86-64 host, wall time before and after (median of 25 interleaved runs): lists of 4,096
numbers 0.174 and 0.110 s, 8,960 numbers 0.384 and 0.216 s, 16,384 numbers 0.732 and 0.265 s, 32,768 numbers 0.873 and
0.494 s. Peak memory rose from 16 to 24 MB and from 22 to 26 MB at the first two sizes and stayed at 11 MB at the others. One
task: level within noise.

Rejected: a fixed run of 32 or 64 pages (a thread that makes few large blocks would hold and count them all), a larger share
of the heap goal (a 16th and a 4th: no faster), and larger refills for the mid classes too (no faster for lists of 1,024 and
2,048 numbers, and 30 MB more peak memory). Test: `tests/native/run/par_large_runs.ail`.

## Amendment (2026-12-23, kksimp/ail#3079): a grown run fits the lowest free stretch

A grown run was asked for in one piece of up to 64 pages, so it passed by the shorter stretches a sweep leaves free and
took new pages at the top of the heap, which no cache held. Prompts of ail-llm at 4 threads lost 5 to 14%. A run is now as
long as the lowest free stretch of 16 pages (`LR_PAGES`) or more, up to the length the thread asks for, and 16 pages when
there is none. Doubling, halving and the sizes cut from a run are as before.

ail-llm on a 4-core cloud x86-64 host, 4 threads, prompts of about 456 tokens, interleaved runs, paired medians against the
AIL before this change: a 350M hybrid model +7.9% (25 runs, peak memory 447 to 405 MB), a 1.7B model +4.6% (15 runs, 1,279 to
1,241 MB), a 1B model level (21 runs, same memory); the same tokens. The four-task benchmark of #2640, ns a list a task
(median of 13), before, after, and with runs of 16 pages only: 4,096 numbers 388, 374, 582; 8,960 numbers 733, 757, 1,308;
16,384 numbers 1,002, 1,009, 2,620; 32,768 numbers 1,932, 1,858, 3,198.

Rejected: runs of 16 pages only (the prompts come back and #2640's gain is lost), and the whole length from new pages when
no stretch is free (no faster on either).
