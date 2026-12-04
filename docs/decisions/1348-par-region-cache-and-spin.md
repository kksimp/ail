# 1348. Cheaper par regions, part 2: mid-size blocks from the thread cache, no clock on the way in, a hot spin that outlasts the gap

- **Status:** Accepted (experimental in 0.3); amended by [ADR 1488](1488-mid-size-blocks-from-thread-cache.md) (10 to 14 KiB blocks from the thread cache too)
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority (ail-llm list of 2026-11-29, item 3)
- **Topic:** 11 — Concurrency
- **Spec rules:** [conc.par.22](../spec/11-concurrency.md), [conc.par.24](../spec/11-concurrency.md)
- **Relates to:** [ADR 1327](1327-par-region-runners-caller-runs-chunks.md), [ADR 0943](0943-per-thread-allocation-caches.md), [ADR 1317](1317-par-regions-learn-their-cost.md)

## Context

ADR 1327 gave regions runners, a caller that runs chunks and one wake. A decode token is about 170 regions of 0.1 to 1 ms, and
samples still showed workers asleep in the futex (50% on Linux, 31% in `__ulock_wait` on an M2), the clock read on every spin and
on every region (4 to 7%), and 5 to 7% of samples in `rt.alloc_raw` under the allocation lock. Causes found in the tree:

- A block over 232 bytes skipped the thread cache and took `ALLOC_LOCK`: a `List[float]` of 64 to 128 elements, and every task
  record (272 bytes), one per chunk and runner.
- A worker spun only when the *current* region began less than 500 us before, so after a region of 0.5 ms or more it slept
  while the next region was about to start.
- `par_start` read the clock for a start time that only `AIL_PAR_CLASSES` uses, and the spin loops read it every 32 looks.
- With one worker to a core, the last worker spun next to the main thread, which runs chunks too.

## Decision

- Blocks of 233 to 8192 bytes come from the running thread's cache (`tb_mid`) without a lock once a refill has filled the class;
  a refill of such a class takes up to 16 KiB (was 4 KiB, which is 4 blocks of 1 KiB). The collector stops the world before it
  flushes the caches, and `tb_mid` has no safe point, exactly as the small fast path.
- The spin gate looks at the end of the *previous* region (`P_LASTREG`, written once when a region ends), not the start of this
  one: it asks whether regions follow each other. The spin is 200 us (was 100). Spin loops read the clock once in 256 looks. A
  region reads no clock on the way in, except when `AIL_PAR_CLASSES` is on.
- The worker with the highest index of a pool as large as the core count does not spin.
- macOS with two kinds of core, `AIL_THREADS` unset: the pool is the performance core count (`hw.perflevel0.logicalcpu`) and its
  workers ask for QoS 33. Samples showed products of one token at 31 ms with 8 threads against 34 with 4, and a whole token
  slower at 8 than at 4.
- Results do not change: the chunks, their order and the traps are those of `conc.par.8` and `conc.par.11`.

## Measured (Linux, 4 vCPU, noisy)

Region of 8 chunks of 20 us: minimum 51 us before, 43 after (ideal 39, so about 4 us over it); the median in this container
moves 55 to 80 us from run to run with the neighbours and is not a measure. Not measured: the Mac (asked of the integrator's run).

## Rejected

- A cycle-counter clock for the gates: needs a new intrinsic in both back ends for one syscall a region.
- Per-site reuse of the group and records: the records are 272 bytes taken from the cache now, with no lock.
