# 1327. A parallel region is run by the caller and a few runners, one wake in the end, and the workers look before they sleep

- **Status:** Accepted
- **Date:** 2026-11-28
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); asked for by the designer (top priority, make ail-llm fast in pure AIL, kksimp/ail#1631)
- **Topic:** 11 — Concurrency
- **Spec rules:** adds [conc.par.22](../spec/11-concurrency.md)
- **Builds on:** [ADR 0601](0601-native-par-for.md), [ADR 0946](0946-adaptive-thread-pool.md), [ADR 1317](1317-par-regions-learn-their-cost.md)

## Context

ADR 1317 decided which regions go to the pool; this is what one costs once it goes. A matrix-vector region of
1536 x 1536 took 355 us on 4 cores against 761 us in order (2.14x), and ail-llm starts 113 regions per token.
`par_start` queued one task per chunk, the caller then slept on each chunk's record in turn (several wakes a
region, each taking a core from a worker), and a worker with nothing to do slept at once, so the next region,
tens of microseconds later, paid a wake for every worker.

## Decision

1. **Runners, not queued chunks.** `par_start` makes the chunk records as before but queues no chunk. It queues
   one runner record (`PAR_RUNNER`) per worker the region uses, one fewer when the main thread starts the region.
   A runner takes the next chunk of the group from an atomic counter until none is left. The chunk is the
   worker's current task while it runs, so a trap ends the chunk exactly as it did.
2. **The main thread runs chunks.** `par_wait` takes chunks from the same counter as a worker of the region; a
   worker that starts a region (a task with a `par for`) still sleeps, as it did, so the cores stay the pool's.
   The region uses the cores, not one more than them.
3. **One wake.** Each ended chunk counts itself; the last sets a word and wakes the caller, only if the caller sleeps.
   The caller first looks at the word for 100 us.
4. **Workers look before they sleep.** A worker that finds the queue empty looks at it for 100 us, when a region
   began or ended within 500 us. An idle program, or a spawn-only program, sleeps at once.
5. **A trap in the main thread's chunk** waits for the chunks before it (all taken, since the counter is in order)
   and reports the lowest chunk that trapped, so the trap is the sequential one (conc.par.11). A chunk that
   trapped on a worker still makes the loop run in order. A region of a split loop (conc.par.20, `rt.par_start_held`) is not run by the main
   thread at all: a trap there must be followed by the block run in order, so the tail's output before the trap
   is kept (`par_split_trap` lost a line in 3 of 6 runs when the caller ran the head).

6. **Core classes and a learned worker count, off by default (kksimp/ail#1648, conc.par.23).** With
   `AIL_PAR_CLASSES=1`: the runtime reads the performance cores (macOS `hw.perflevel0.logicalcpu`; hybrid Intel and
   Linux ARM `cpu_capacity` are not read yet), workers on macOS set a quality-of-service class (interactive for the
   first ones, lower for the rest), and each region site tries the model's worker count, half of it and the performance
   core count, twice each, keeps the fastest per iteration and tries again every 512 runs. Chunks claimed from a shared
   counter (item 3) is decision 1. Untested on hybrid hardware: the cloud box has 4 equal cores, where it only
   chooses among 4 and 2 workers. A Mac run comparing 4 and 8 workers per phase decides whether it becomes the default.

## Measured

Cloud container, 4 cores, best of 200 runs, `[row(..) par for r in 0..rows]` over `x`, the old and new runtime
interleaved, in microseconds (in order: 1,558 and 243 for the first two rows):

| Region | Before | After | Speedup in order / after |
|---|---|---|---|
| 1536 rows x 1536 | 495 | 442 | 3.2x to 3.5x |
| 256 rows x 1536 | 98 | 75 | 2.5x to 3.2x |
| 8960 rows x 1536 | 5,743 | 5,321 | |
| 64 rows, 1,500 ops each (in order 376) | 143 | 122 | 2.6x to 3.1x |
| 16 rows, same (in order 94) | 66 | 39 | 1.4x to 2.4x |

An idle program (50 regions, then a 2 s sleep) used 0.09 s of processor time in all.

## Amendment 2026-12-28: a thread lets go of its last region

Decided by: AI (delegated, ADR 0076). mem.gc.1; no rule changes.

A thread runs the chunks of a region with one record of its own, used again for the next region. The record kept the
region and its environment, so all the loop's body read stayed alive until that thread ran a chunk of another region.
A worker that later regions did not need never let go: a program that loads a world with one wide loop and then runs
narrow ones kept the loading data for good. A thread now clears the two words when it takes no more chunks of a region,
once a region and not once a chunk. Rejected: **letting the collector skip the records of threads that run no chunk**,
which needs a rule for when a record is in use that every place that runs chunks would have to keep.

## Rejected alternatives

- **A fifth runner, the caller on top of 4 workers.** Five threads on 4 cores give a worker's chunk to the
  scheduler's choice; one fewer helper keeps the cores to the pool.
- **Spinning for ever.** An idle program must use no processor time (the issue's condition).
- **Per-site cached groups and chunk records (ask 4).** A chunk record is 272 bytes taken from the thread's
  allocation cache; `task_new` is a small part of the 20 to 30 us a region still costs. Not worth a reuse protocol that
  the collector and nested regions would have to respect. Left for a measurement that shows it.
- **Per-thread free lists in the allocator's slow path (ask 5).** A separate change in `heap.ail`, with its own
  measurement.
- **A `setjmp` for the main thread's chunk trap.** Needs a new primitive on both backends; reporting the lowest
  trapped chunk gives the same trap.
