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
