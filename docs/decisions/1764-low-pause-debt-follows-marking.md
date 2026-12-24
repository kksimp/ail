# 1764. Native low-pause: with a quiet pool the debt follows the marking that happened

- **Status:** Accepted
- **Date:** 2026-12-24
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none (no observable behaviour changes)
- **Builds on:** [ADR 1541](1541-low-pause-collector.md) (low-pause collector)

## Context

A low-pause mark is paid for by the threads that allocate (ADR 1541): each
allocation adds debt, `H_IRATIO` units of marking a byte, and a thread marks
a slice when its debt is due. The ratio is set so that the whole mark is
done after a quarter of the room, four times the pace the room needs, so
that a mark the allocating threads pay for alone ends well before the hard
limit.

Idle pool workers mark too. Their work never lowered the debt: a program
with one busy thread and three idle workers still marked at four times the
needed pace on the busy thread, while the workers did the same work beside
it. Measured on a game-like heap (1.6 GB live, one thread drawing frames,
three idle workers, 4 shared x86-64 cores): frames during a mark took 13-24
ms against 5 ms outside one.

## Decision

1. A mark that begins while at most one pool worker has a task or chunk in
   hand (`gc_pool_quiet`, read from the workers' `P_CUR` words) is a quiet
   mark (`H_IQUIET`, heap word 509). Its schedule spreads the work over the
   whole room, not a quarter of it.
2. In a quiet mark an allocating thread owes what the mark is behind that
   schedule: the bytes allocated since the start times the ratio, less the
   work every thread has done (`gc_inc_due`, from `H_IWORK`). Work the idle
   workers did is work the thread does not owe.
3. The pace is tied to marking that happened, not to workers that exist. If
   the idle workers get no core, `H_IWORK` does not move and the allocating
   thread pays the whole schedule itself, which still ends the mark within
   the room. The hard limit (`H_IHARD`) is unchanged.
4. Any other mark, and every mark of a program with one thread, keeps the
   code path it had: the debt counted per allocation at four times the pace.
5. Judged by the longest frame (ADR 1762), with peak memory beside it.

## Measured

Cloud Linux x86-64, 4 shared cores, 400 frames, 2-3 runs each.

One busy thread, three idle workers, 1.6 GB live:

| | frames during a mark | 99th-percentile frame | longest frame | pauses in all | peak memory |
|---|---|---|---|---|---|
| before | 13-24 ms | 18-24 ms | 22-28 ms | 64-77 ms | 2773-2784 MB |
| after | 7-10 ms | 11-15 ms | 21-24 ms | 37-40 ms | 2784-2854 MB |

The same with busy processes beside it, which take cores from the workers:

| busy processes | longest frame before | after | peak memory before | after |
|---|---|---|---|---|
| 2 | 39-50 ms | 30-31 ms | 2734-2745 MB | 2785-2841 MB |
| 4 | 201-428 ms | 49-57 ms | 2924-2957 MB | 3015-3123 MB |
| 8 | 500-523 ms | 72-83 ms | 2927-2928 MB | 3027-3032 MB |

Peak memory rises 2-6%: the mark ends later in the room. Why the frames
before were that long with busy processes was not taken apart; the series
shows them at the finish of a mark.

Eight workers that all allocate over a 300 MB heap (not a quiet mark, so the
old path): time 4.97-5.29 s against 5.00-5.36 s, pauses 308-328 ms against
318-385 ms, peak 964-973 MB against 961-970 MB. Unchanged.

All eight stress programs, low-pause under `AIL_GC_VERIFY=snapshot`, 12 runs
each: pass, also with every mark of a threaded program forced quiet.

## Rejected alternatives

- **A pace of one whenever idle workers exist.** Existing is not marking: on
  a busy machine the heap would outrun the mark. The debt here falls only by
  work recorded in `H_IWORK`.
- **The shortfall rule for every threaded mark.** First tried. With every
  thread allocating, pauses rose from 316-384 ms to 479-527 ms in all:
  threads pay nothing until the mark is behind, then several pay the same
  shortfall at once. A busy pool keeps the per-allocation debt.
- **Back to four when the mark falls behind.** The shortfall already grows
  with the bytes allocated, so a mark that falls behind is paid for at the
  rate it fell behind; a second ratio adds a mode and nothing else.
- **A paced sweep after the finish for threaded programs** (planned as ADR
  1763, dropped). Stops fell under 1 ms, but the frame after each mark took
  24-27 ms and the next 50-130 frames 9-12 ms against 5; with every thread
  allocating throughput fell 17%. Issue 2727 had removed it for that reason.
