# 1466. A core topology query and a spare pool of workers on the cores the default pool does not use (conc.par.28)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-02
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer asked for the compiler, std and runtime
  primitives ail-llm needs, with ail-llm deciding how to use them (2026-12-01); no syntax is added
- **Topic:** 11 — Concurrency
- **Spec rules:** [conc.par.28](../spec/11-concurrency.md)
- **Relates to:** [ADR 1428](1428-fast-cores-on-linux-and-windows.md), [ADR 1435](1435-wide-regions-use-efficiency-cores.md), kksimp/ail#2092

## Context

ail-llm's helper drafter may run only on resources the main model does not use. On an Apple chip the default pool stays on the
performance cores (ADR 1348), which leaves the efficiency cores idle and unreachable from AIL. The program could only compare
`task.threads()` with a count the user passed. Measured on a 4-core x86-64 box with no spare cores, a helper that borrows one of
the main model's four workers makes decoding 0.51 to 0.72 times as fast, against 1.2 to 1.45 times on a spare unit (the issue).

## Decision

- Queries, no pool needed: `task.cores_logical()` (the cores the process may run on), `task.cores_fast()` (the performance cores
  `perf_cores` reads, every core when alike) and `task.cores_slow()` (the rest, 0 when alike). Physical versus logical is not
  split: SMT siblings are not read on any host yet.
- A second set of workers inside the same pool block, with its own queue (`P_SHEAD`, `P_STAIL`), sleep word (`P_SSEQ`), idle and
  blocked counts and a mask of its workers (`P_SMASK`). Its size is `task.spare_threads()`: the slow cores, or
  `AIL_SPARE_THREADS=n`. The default pool's counts (`live - ECNT - SCNT`) leave the spare workers out, so neither pool's cap
  changes the other.
- No syntax: `task.spare(on)` marks the calling thread so the tasks it starts with `spawn` go to the spare queue. The mark is per
  thread and cleared when a worker begins its next task, so it never leaks to the next task a default worker runs. A spare worker
  sends its own tasks and its loops' runners to the spare queue, and `par_worth`, `par_width`, `fork_ok` and `in_busy_chunk` use
  the spare count as the cap there (`cap_here`).
- A spare worker waiting for another task (`wait`) is counted in its own blocked count and starts a replacement when the queue
  has work, as the default pool does, so a spare task that waits for a spare task cannot stall on one worker.
- Binding: Linux `sched_setaffinity` to the slow CPUs (`cpu_atom/cpus`, or the Arm cores under half the top `cpu_capacity`;
  `AIL_CPU_SYSFS` as for `conc.par.26`); macOS has no affinity, so the workers set a quality-of-service class, 17 by default
  (`AIL_SPARE_QOS` overrides, for timing 9 against 17 on the Mac). Spare workers do not spin before sleeping.
- With no spare pool (alike cores, Windows, a deterministic run) `task.spare` does nothing and the work runs in the default pool.
  A program that must not share the main cores tests `task.spare_threads() > 0`.

## Checked

Cloud, 4 equal vCPU: tools/par-cores/probes/spare.ail with `AIL_SPARE_THREADS=1` and 2 and a made-up 2 + 2 tree
(`tools/par-cores/run.sh`): results equal the default pool's, a spare task's thread reports `Cpus_allowed_list: 2-3`, and 60 runs of the
nested-wait case with one spare worker do not stall. Whether QoS 17 keeps a macOS spare worker on the efficiency cores is measured
on the M2 (see the PR).

## Measured on the M2 (4 + 4, load about 3; tools/par-cores/mac-spare-job.sh, 15 runs, decode-shaped main loop)

| helper | main loop median | helper regions |
|---|---|---|
| none | 116 ms | |
| in the default pool, beside the main loop | 128 | 4148 |
| spare pool, 1 worker | 122 | 4489 |
| spare pool, 2 workers | 128 | 3025 |
| spare pool, 4 workers | 131 | 3044 |

An arithmetic-only helper gives the same figures, so it is not memory bandwidth. The cost rises with the number of spare workers, and the helper does fewer regions with more of them: its regions are about 40 us, and waking and joining four efficiency cores for each is the cost. Binding works (QoS 25 puts the helper on the fast cores: 156 ms). So a spare helper beats sharing only at 1 or 2 workers; set `AIL_SPARE_THREADS` for it, or run the helper's work as one task rather than as tiny `par` regions. A program-set cap (`task.set_spare_threads`) is the follow-up if ail-llm wants it.

## Rejected alternatives

- **A `spawn on spare` form or a keyword.** A syntax change, which needs the designer's approval (AGENTS.md).
- **A whole second pool block (a second `P_*` set).** Every runtime path reads the one pool, so it touches far more than this needs.
- **Reusing the wide-region efficiency workers (ADR 1435).** They take work only while a wide region runs and share the default
  queue; a long-running helper task would hold them and the regions would lose their workers.
- **A struct return for `task.cores()`.** Three `int` queries cost one word each and need no new type.
- **QoS 9 (background) by default.** It throttles harder than a helper wants; not measured, so 17 as for ADR 1435 until the M2 says otherwise.
