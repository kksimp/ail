# 1607. `task.groups()`: the pool's threads by core class and last-level cache

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** concurrency, the default pool
- **Spec rules:** conc.par.31 (new)
- **Relates to:** ADR 1466 (core counts, conc.par.28), PR #2725 (Windows binding, #2724), conc.par.30 (held regions, ADR 1606)

## Context

A prompt in ail-llm on a Ryzen 9 5900X (two CCDs of six cores, each with its own 32 MB L3) loses 7-8% when six
threads span both CCDs, compared with six on one CCD. Above six threads, CPU time over one thread jumps from 1.20x to
1.49x. A held region (conc.par.30) gives worker `k` the same block in every region, so a program can keep a token
slab on one thread layer after layer. It still cannot tell which blocks share a cache, or which run on slow cores
(an M2's four efficiency cores).

## Decision

`task.groups() List[int]` gives the pool's threads, main thread first and then the workers in order, as runs of
threads bound to one core class and one last-level cache. The result is a list of counts that add up to
`task.threads()`. On Windows the binding table of #2724 orders its cores by class (fastest first), then by
last-level cache (`GetLogicalProcessorInformationEx(RelationCache)`, level 3), then in the system's order, so each
group's threads are contiguous. Linux binds nothing until a program calls `task.groups()`: the first call from the
main thread reads sysfs (`topology/physical_package_id`, `core_id`, the highest `cache/indexN/level` and its
`shared_cpu_list`, the slow cores of conc.par.28), orders the cores the same way, and binds each thread with
`sched_setaffinity` to one CPU of every core of its own group at its level (the main thread at once, each worker at its
next task). A machine whose cores are all one class on one cache binds nothing. Where threads are not bound (macOS,
`AIL_POOL_PIN=0`, one group, more threads than places), the answer is `[task.threads()]`.

## Rejected alternatives

- **Core or cache ids per worker** (`task.core_of(k)`): leaks numbering the program would then have to keep in step
  with the binding, and means nothing where threads are not bound. Counts in thread order need no second numbering.
- **A `par` form that runs an iteration on a named group**: puts affinity in the language. With held regions,
  blocks are already stable, and the program maps blocks to groups by index.
- **Groups from the hardware alone, with threads unbound**: the program would size work for a placement the
  scheduler does not keep.
- **Binding on Linux from the start, as on Windows**: Linux's scheduler already spreads the workers (WSL2 on a 5900X
  matched the bound Windows build), so a program that never asks keeps today's placement and timing.
- **Binding each Linux thread to its own core's CPU**: one CPU a thread stacks threads of other processes and loses
  the scheduler's balancing inside a cache; a mask of the group's cores keeps both.

## Consequences

On Linux `task.groups()` has an effect: the first call binds the pool, and a program started after it inherits the
CPUs of the thread that starts it (`sched_setaffinity` masks pass to children). Per-group speeds for E-cores and a macOS
class hint are follow-ups. Results never depend on `task.groups()` (conc.par.1).
