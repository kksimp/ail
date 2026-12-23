# 1736. Heap goal: a pause counts for the threads at work, and one thread's floor may reach 64 MiB

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 06 — Memory
- **Spec rules:** mem.gc.5 (amended)
- **Amends:** [ADR 1187](1187-heap-goal-and-page-return.md) (what a pause is charged, the widest floor)

## Context

The heap goal (ADR 1187) widens while collecting takes over 6% of recent run time. With threads, a pause
was charged once for every thread of the pool, and the floor could reach 32 MiB times the pool's threads.

`tools/job3d/world.ail` (20,576 items; about 21 MB allocated a frame, 11 MB of scanned data live) showed
what that does to a program that is one thread nearly all the time:

- A plain scene never starts the pool. Its floor stops at 32 MiB, and on an RTX 3070 host it collects
  0.73 times a frame (0.85 ms a frame, about 8% of the frame) with no way to collect less.
- The same scene with a mirror or lights runs one short parallel loop, which starts the pool. From then
  on every pause counts 4 to 24 times, the share is far over 6%, and the floor climbs to the limit: 0.12
  collections a frame and 270 MB more memory, for a program that keeps hardly any more data.

In the cloud (4 cores) the trace of each collection shows it: plain keeps a goal of 10.8 MB with one
thread held; mirror shows four threads held and the floor at 65 MB.

## Decision

1. **A pause is charged to the threads it takes from work.** When a collection begins, the runtime notes
   the thread that collects plus the pool's workers that are neither waiting for a task nor blocked
   (`hg_busy`, task.ail; read without the pool's lock, so it may be one off). The default collector
   charges the pause that many times (`hg_stopped`, heap_goal.ail). The floor's limit is 32 MiB times the
   most threads at work over the last collections (the count falls by one thread every 16 collections),
   at most 8 times as before.
2. **One thread's floor may widen once more, to 64 MiB,** when collecting still takes over 6% at 32 MiB.
   The floor that doubles while the data grows (ADR 1563) keeps its limit of 32 MiB a thread at work.
3. **The low-pause collector is left as it is** (every thread of the pool): its marking runs beside the
   program on the pool's threads, and charging it less made it collect about nine times as often as the
   default (kksimp/ail#2474).

Two words of the heap state block: 506 (`HG_BUSY`) and 507 (`HG_WORK`). No syntax, no new rule.

## Options considered

### Option A — charge the threads at work; one more doubling for one thread (chosen)
- **Pros:** a program with an idle pool behaves as the one-thread program it is; a busy pool is charged
  as before; the frame loop that allocates fast and keeps little halves its collections for 32 MiB.
- **Cons:** a one-thread program that spends over 6% collecting at a 32 MiB floor may hold 32 MiB more;
  the count of working threads is a sample taken at the stop.

### Option B — a larger least goal for every program
- **Rejected:** every small program would hold more memory; ADR 1187 chose 4 MiB on purpose.

### Option C — a goal from the allocation rate (bytes a second)
- **Rejected:** the share of time already follows the rate (a faster allocator collects more often and
  its share rises), and a rule on bytes a second needs a clock window that a frame loop waiting on the
  GPU distorts.

### Option D — charge the whole pool, lower the limit a thread
- **Rejected:** it leaves an idle pool charged for work it does not do, and tightens the programs that
  do keep every thread busy.

### Option E — leave it, and have such programs call `gc.tune`
- **Rejected:** the difference between the two scenes is an accident of whether a parallel loop ran;
  no program should have to know that.

## Measurements

Cloud x86-64 (4 cores), main 09f5fee7 against this change. A loop that builds 30,000 small records a
frame for 2,000 frames and keeps the last three frames (5,000 records live besides), the middle of 3 runs:

| pool | collections | paused in all | whole run | peak memory |
|---|---:|---:|---:|---:|
| never started: main | 182 | 436 ms | 2.79 s | 51 MB |
| never started: this change | 99 | 245 ms | 2.60 s | 80 MB |
| started, idle: main | 50 | 100 ms | 2.63 s | 144 MB |
| started, idle: this change | 96 | 170 ms | 2.66 s | 79 MB |
| four threads building: main | 51 | 47 ms | 0.79 s | 143 MB |
| four threads building: this change | 51 | 47 ms | 0.79 s | 143 MB |

The 3D world, 30 frames at 320 by 180 on the software renderer: mirror 0.43 to 0.70 collections a frame
with the floor at 32 MiB where it was 64; plain unchanged (there the renderer takes the time, so the
share never passes 6%).

Other programs, time and peak memory, before and after: bt_par 14 MB, gc_heap 0.75 s 924 MB, gc_tree
144 MB, binarytrees 14 MB, wordfreq 9 MB, vm 1.1 s 9 MB, lzr 284 MB, raytrace 8 to 9 MB: the same
within the run-to-run spread. objs_par peaks between 33 and 129 MB from run to run on both.

## Consequences

- A program that starts the pool and then works on one thread holds less memory and collects more
  often than before; `gc.tune` and `AIL_GC_GOAL_MB` (mem.gc.9) still replace the floor.
- Timings on the RTX 3070 host and the Mac are owed for the 3D world.
