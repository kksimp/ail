# 1435. Long regions use the efficiency cores too, learned per site, with the fast cores as the baseline

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer asked that AIL split work across performance and efficiency cores by itself, for the best speed, as part of automatic parallelism
- **Topic:** 11 — Concurrency
- **Spec rules:** [conc.par.27](../spec/11-concurrency.md)
- **Amends:** [ADR 1348](1348-par-region-cache-and-spin.md), [ADR 1327](1327-par-region-runners-caller-runs-chunks.md), [ADR 1428](1428-fast-cores-on-linux-and-windows.md)

## Context

On an M2 (4 performance and 4 efficiency cores) the pool was the performance cores alone (ADR 1348), because every thread past
them cost time on ail-llm's decode, 169 regions a token of 25 to 150 us (up to 7 ms of 24.5). A Mac run on 2026-12-01 of two probes
showed the other half: with 8 threads a compute-bound loop took 152 ms against 243 ms on 4 (1.6x), and 600 short memory-bound regions
66 ms against 87. One fixed pool size cannot serve both.

## Decision

- `P_TARGET` stays the fast-core count, so `task.threads()`, the cost model's widths, fork-join and the spin gate are as before, and ail-llm,
  which sizes its tasks with `task.threads()`, is unchanged.
- A region whose estimated work (iterations times the compiler's per-iteration operations) is at least `WIDE_OPS` (about a millisecond) is a
  candidate. Its site (the task id modulo `SITE_TBL`) keeps 32 bytes: runs, the best time per 1024 iterations on the fast cores and on every
  core. After a warm-up run it is timed three times each way, goes wide only if the wide best is under 90% of the fast best, and tries
  again every 512 runs. A region of `WIDE_BIG` (about 30 ms) goes wide on its first run, since most compute loops run only once or twice.
  Runs outside the trials read no clock. Regions below `WIDE_OPS` take one comparison.
- Efficiency workers are created only by the first wide region (after the fast workers, so those hold the low indexes), marked in `P_EMASK`, sleep on
  their own word (`P_ESEQ`, so a wake meant for a fast worker is never spent on one of them) and take work only while a wide region runs
  (`P_WACT`). The running cap then counts them. On macOS they ask for QoS 17, the fast workers 33.
- Chunks are claimed from the counter as before (4 a worker), so a slow core takes fewer.
- Off: `AIL_THREADS` set, `task.set_threads` called (the program chose a count), deterministic runs, `AIL_PAR_CLASSES=1` (its own learner), and
  `AIL_PAR_WIDE=0`. Equal-core machines have no table and never reach the code. Default on for macOS; `AIL_PAR_WIDE=1` turns it on elsewhere
  (and narrows the pool to the fast cores there), until a hybrid Intel, Arm or Windows machine has timed it (ADR 1428).

## Why a learner

Whether more threads help depends on the loop (compute versus bandwidth, region length) and on the machine, and neither is known when
compiling. Timing both ways at the site costs six runs in 512 and can only pick the faster; the baseline is today's pool, so a site where the
efficiency cores do not pay stays as it was, up to the six trial runs.

## Checked

Cloud, 4 equal vCPU with a made-up 2 + 2 core tree: results equal those of one thread (gate suite `par_cores`, stress suites, `par_` cases, a
collector stress inside wide regions); a decode-shaped probe learned wide because equal cores gain from 4 threads over 2. The M2: see the PR.

## Rejected

- Raising the pool to every core (`task.threads()` would change for ail-llm, and decode loses).
- A fixed threshold on the region's size alone: the best size depends on the machine; the learner needs no constant but `WIDE_OPS`.
- Per-core capacity-weighted chunks: the shared counter already gives a slow core fewer.
- One futex word for all workers: a wake aimed at a fast worker could land on an efficiency worker that declines the task.
