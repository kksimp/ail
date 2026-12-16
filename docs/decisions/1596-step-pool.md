# 1596. Opt-in step pool: workers stay awake between regions

- **Status:** Accepted (provisional number; the integrator assigns the final one)
- **Date:** 2026-12-13
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Concurrency runtime
- **Spec rules:** conc.par.22

## Context

A model runner's step is many short `par` regions with serial work between them. After a region a
worker looks at the queue for 200 microseconds, and only within 500 microseconds of the region's end
(`conc.par.22`); a longer serial gap puts every worker to sleep, and the next region wakes them with a
futex. On a 4-core x86-64 VM, `perf sched` showed woken workers placed behind the busy main thread
(issue #2660): 4,514 scheduling delays over 0.5 ms in 64 decode tokens of a 1.5B F16 model at 4
threads. llama.cpp keeps its threads polling between the operations of a graph.

## Decision

`AIL_POOL=step` makes both looks (a worker's, and the caller's at the end of its chunks) last 3 ms,
and lets a worker look within 3 ms of the end of a region. A looking worker calls `sched_yield`
(`SwitchToThread` on Windows) once in 256 looks, so a runnable thread on its core is not held back.
The workers that never look (the last one of a pool with a worker to a core) still sleep at once.
Unset, nothing changes. Results never change: only when a worker takes a task.

Measured on the 4-core VM (ail-llm, `--act 8`, 4 threads, 64 decode tokens, 4-5 interleaved rounds,
same binary): F16 1.5B best 11.51 -> 13.62 tok/s, BF16 11.86 -> 13.71, Q4_K_M 30.83 -> 33.83; CPU time
the same or lower; 1 thread unchanged. Delays over 0.5 ms 4,514 -> 1,369. Prompt (400 tokens) best
52.6 -> 57.5, within this box's noise.

## Rejected alternatives

- **Longer default windows.** Measured earlier (#2660): fewer delays but the idle program burns
  milliseconds of CPU after each burst of regions, for every AIL program; opt-in keeps conc.par.22's
  default cheap.
- **Looking while a region runs, default windows.** Repro mean -20%, no gain in the model runner.
- **Pinning each worker to a core.** No gain beyond the above; and `hw_cores()` reads the current
  mask, so it interacts with the affinity the user set.
- **Spinning without yielding.** With five threads on four cores (main + 4 workers) a spinner can
  hold the core a woken runner needs; the yield costs about a microsecond per 256 looks.
