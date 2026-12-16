# 1560. A collection's pause counts once for each thread it holds

- **Status:** Accepted
- **Date:** 2026-12-10
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); lane for issue #2370 (x86 CPU decode of ail-llm)
- **Topic:** Native heap and collector
- **Spec rules:** [mem.gc.5](../spec/06-memory.md)
- **Amends:** [ADR 1187](1187-heap-goal-and-page-return.md) (the share of time spent collecting, and the floor's cap)

## Context

ADR 1187 widens the heap goal while collecting takes more than 6% of recent run time, up to a
floor of 32 MiB. The share was the pause's wall time over the run's wall time. A stop-the-world
pause holds every thread of the pool, so with N threads it costs N times the CPU time the share
counts, and the wait for the others to park (up to a whole parallel chunk) was not counted at all.

ail-llm decoding Qwen2.5-Coder 1.5B Q4_K_M on 4 threads (`--act 8`) allocates about 30 MB a token
with about 10 MB live. It collected about once a token at the 32 MiB cap: each collection waited
0.33 ms on average (up to 7.5 ms) for the workers to park and worked 0.78 ms, and the workers it
parked slept and had to be woken again: about 600 context switches a token. The counted share
stayed near 2.5%, so the goal never widened.

## Decision

- A pause is timed from the request to stop the world, so the wait for the others is counted.
- In the share of time spent collecting, a pause counts once for every thread of the pool it holds
  (`gc_held_threads`: the pool's running count, 1 without a pool).
- The floor's cap is 32 MiB times those threads, at most 8 times (256 MiB).

Everything else of ADR 1187 is unchanged: the goal widens only while the share is above 6% and
narrows below 3%; one thread behaves exactly as before; `AIL_GC_GOAL_MB`, `AIL_GC_GROWTH` and
`gc.tune` (mem.gc.9, ADR 1414) replace the adaptive floor and slack as before, so
`AIL_GC_GOAL_MB=32` gives back the old cap.

## Consequences

Measured on a 4-core x86-64 cloud box against main 5a3bf52f:

- ail-llm decode, `--act 8`, 4 threads, 6 interleaved runs of 192 tokens: 20.9 to 21.8 tok/s
  (+4.5%, the box is noisy), context switches 613 to 144 a token, about 140 to 37 collections in 128
  tokens, peak RSS 1019 to 1126 MB (the goal settles near 128 MiB).
- The 23 programs of `tools/perfbench/memab.py` (batch, 1 thread and 4 threads): peak RSS
  identical for every one; times within the box's noise.
- `tools/perfbench/latency/run.py --threads 4`: reqlat and srvlat (server, low-pause and default
  collector) peak RSS identical (406, 299 and 371 MB), latency percentiles within noise.

Only a program that collects often on several threads pays memory, and only as much as its
collections cost: the same rule as before, with the cost counted right. Windows and 12-core
numbers (Evas-PC) are to come.

## Rejected alternatives

- **A fixed larger floor for every threaded program** (for example 64 MiB): costs memory in
  programs whose collections are cheap, such as servers with a large live heap.
- **Collect only between parallel regions:** the wait for a chunk was a third of the pause; the
  sleeps and wakes after a collection cost more, and fewer collections remove both.
- **ail-llm calling `gc.tune`:** fixes one program; others with the same shape still collect every
  few milliseconds on many threads.

## Amendment 2026-12-12: the floor bounds the heap (opt-in, mem.gc.5)

**Decided by:** Kaleb, 2026-12-16: opt-in only, so the default memory use does not change. `AIL_GC_BOUND=1` turns it on; the text below describes that opt-in policy.

With threads the adaptive floor less the live bytes, and at least half the floor, is the least goal
(`hg_goal_after`). A program whose live set is a large share of the floor no longer stacks a whole
floor on top of it; one with a small live set (ail-llm decode, 4 to 8 MB live under a 128 MiB floor)
keeps nearly all of it. One thread, `gc.tune` and the `AIL_GC_*` settings are unchanged.

Measured on the shared 4-core x86-64 cloud box (ail-llm, 1.5B Q4_K_M, `--act 8`, 4 threads, identical
token ids in every run): prefill of 228 tokens, default collector, 74 to 92 collections (+24%), heap
span 176 to 143 MB, instructions +0.10% (callgrind); peak RSS 0 to 40 MB lower over 4 runs of both
collectors; decode unchanged within noise. Collections cost almost no instructions (all policies
within 0.6%); their cost is the wall time of stopping and waking the pool, which this box cannot
measure, which is why it is opt-in.

Rejected: a lower thread cap for the floor (64 MiB on 4 threads: prefill collections +78% for about
60 MB of RSS), and needing two shares over 6% in a row before widening (did not remove the start-up
widening, which comes from workers paging in the weights during the first stops).
