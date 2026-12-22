# 1548. Pool workers stay awake between back-to-back parallel regions

- **Status:** Accepted
- **Date:** 2026-12-07
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's call of 2026-11-28 that ail-llm gets fast in pure AIL
- **Topic:** 11 — Concurrency
- **Spec rules:** [conc.par.22](../spec/11-concurrency.md) (amended; results unchanged)
- **Relates to:** [ADR 1188](1188-channels-wake-one-sleeper.md), [ADR 1327](1327-par-region-runners-caller-runs-chunks.md), [ADR 1348](1348-par-region-cache-and-spin.md), kksimp/ail#2370

## Context

An ail-llm decode step runs about 265 parallel regions a token. On a 4-core x86-64 host, with the AVX2 K-quant kernels
(ADR 1542, #2378) as fast as llama.cpp's own, decode was still 15 to 20% behind llama.cpp. The pool's workers slept and woke
about four times a region: ~400 context switches a token, against ~1 for llama.cpp, with 2.8 of 4 CPUs busy. A build that
counted each sleep showed three causes, and a fourth wait:

1. A worker whose look at the queue (`spin_for_work`) saw a task, but lost it to another worker, went to sleep at once.
2. A worker that ran a chunk of a region longer than 500 us did not look at all. The 500 us were counted from the end of the
   previous region.
3. `task_start` woke a sleeping worker for every queued task, even when spinning workers were about to take it.
4. Chunks that allocate contend for the heap lock, and `lock` slept after 64 looks.

## Decision

- A look that saw a task starts another look. A worker sleeps only after a look that saw nothing, or while the worker cap
  holds it back.
- A region still running counts as one that just ended.
- A new task wakes a sleeping worker only when the queue holds more tasks than workers are looking at it (`P_SPIN`, and
  `P_QLEN` under `P_LOCK`). No wakeup is lost: a worker whose look ends checks the queue under the lock before it sleeps.
- `LOCK_LOOKS` 64 -> 2048. `CHAN_LOOKS` (8000) is already of that order.

Measured on a 4-core cloud x86-64 host, Qwen2.5-Coder 1.5B Q4_K_M, AVX2 path, interleaved x3: `--act 8` ~16.3 -> ~19.8 tok/s
and exact ~11.1 -> ~13.6. Context switches went from ~59,000 to ~44,000 for 128 tokens. llama.cpp on the same host gets
19 to 22. Results are the same bits.

## Rejected alternatives

- **Longer `SPIN_NS` / `SPIN_AFTER_NS` alone.** It changed nothing measurable: the workers were not running out of look time.
- **Letting the last worker of a pool with as many workers as cores spin too.** No gain. It shares a core with a runner.
- **Removing the allocations inside chunks.** That is the caller's code (ail-llm) and the heap's slow path, so it is separate
  work. The longer `lock` look covers the wait meanwhile.

## Amendment (2026-12-07, kksimp/ail#2370)

Two changes after #2417 landed, measured on the same 4-core host with the default collector:

- A look that saw a task keeps the worker in `P_SPIN` until it holds `P_LOCK`. Before, it left `P_SPIN` as soon as it saw
  the task, so a runner queued in the moment before it took the lock woke a sleeper (often the last worker, which shares a
  core with a runner and then preempted the main thread in `futex_wake`). Context switches fell by about 35%.
- `SPIN_NS` 200 us -> 2 ms. With the wakes above gone, workers ran out of look time while a region's chunks ended unevenly
  (a 4-core host runs a decode region in about 0.5 ms). Decode was 8 to 12% faster; the look still runs only while a region
  runs or within 500 us of the end of one, so an idle program still sleeps at once.

Same tokens, bit for bit. The first rejected alternative above held before the wake fix and no longer does.

### Second amendment (2026-12-08): back to 200 us, with a spin-wait hint

On Evas-PC (Ryzen 9 5900X, 12 cores, 24 hardware threads, ail-llm with `--gc default`, median of 3, same logits), the 2 ms
look was level at 6 and 12 threads and 8% slower at 24: a looking worker shares its core with a thread that computes, and
the loop held no hint. Each look now calls `rt.cpu_pause` (a kernel: `pause` on x86-64, `yield` on ARM64; its AIL body does
nothing, so a seed that does not know the kernel builds a correct runtime), and `SPIN_NS` is 200 us again. tok/s, main |
pause + 2 ms | pause + 200 us: 24 threads 16.5 | 19.3 | 22.1 (exact) and 22.8 | 21.7 | 24.8 (`--act 8`); 12 threads 25.0 |
25.2 | 25.1 and 30.1 | 29.1 | 29.9; 6 threads 22.6 | 22.6 | 22.8 and 32.0 | 32.1 | 32.1. The claim on `P_SPIN` stays.

### Amendment (2026-12-22, kksimp/ail#2732): on ARM64 a looking worker waits for the line to change

A look that finds nothing now ends in `rt.cpu_wait(a, old, b, c)`, a kernel: on ARM64 it loads `a` with `ldaxr`, checks that
`a` is still `old` and that `b` and `c` are zero, then executes `wfe`, so the core idles until another core writes the pool's
line or the event stream ticks. The first `LOOKS_AWAKE` (64) looks keep the plain hint, so a short gap between regions costs
nothing more. On x86-64 the kernel is `pause`, as before; its AIL body calls `cpu_pause`, so a seed without the kernel builds
a correct runtime. A stop of the world writes the line too (`P_JOINED`), so a waiting worker sees `GC_REQ` at once.

Measured on an M2 with 4 threads (the process's own energy counter, median of 9 interleaved runs, before and after): about
0.9 ms between regions 26.2 and 9.8 J, 0.09 ms 19.7 and 12.8 J, 0.02 ms 9.3 and 7.1 J, one long region after another 12.1 and
12.0 J. Wall time was within 0.6% in every row, and the median, mean and p99 region times were level.

`mwaitx` and `umwait` on x86-64 are not used: each needs a CPU check at run time and one of them can be turned off by the
kernel, and no x86 host has shown a cost that `pause` leaves.

### Amendment (2026-12-22, kksimp/ail#2660): the starting thread counts toward the target

`par_start_runners` started workers until `P_TARGET` of them lived. The main thread runs chunks of its own region too, so
`AIL_THREADS=4` ran five threads on four cores, and one of them was always preempted. A region the main thread starts now
stops at one worker fewer; a region a worker starts, or one that runs while the program holds workers (`conc.par.30`),
keeps the old count. `tests/native/run/par_thread_count.ail` prints `true false` on the runtime before this and `true true`
after. Region times on a 4-core cloud host were level within noise.
