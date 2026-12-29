# 1892. Low-pause: a big block's share of the sweep is paid outside the allocation lock

- **Status:** Accepted
- **Date:** 2026-12-29
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none (no observable behaviour changes)
- **Builds on:** [ADR 1765](1765-low-pause-sweep-beside-the-program.md) (sweep beside the program), [ADR 1873](1873-low-pause-quiet-pool-with-idle-workers.md) (a pool with idle workers is quiet)

## Context

After a quiet mark the sweep is owed. An idle worker does most of it, and a thread that allocates sweeps a share in
proportion to the bytes it takes, so that the sweep ends in time whatever the worker gets to run. That share was swept
under the allocation lock. For a block of 5.6 MB it is 2 to 4 ms, and every thread that needs the lock waits, the
worker included. ADR 1873 made this common: with ten of 23 workers taking such blocks, 2,200 a second, the pool counts
as quiet, and the lock was held nearly all the time.

A loop of 60 frames a second that allocates 20,000 small objects a frame, beside tasks that take 5.6 MB lists of `int`,
real Windows, 24 processors, two rounds, microseconds:

| | the frame in the middle | slowest 1% |
|---|---|---|
| ten tasks, without ADR 1873 (whole sweep in the stop) | 6,200 / 6,100 | 22,200 / 20,300 |
| ten tasks, with it | 49,100 / 51,200 | 83,900 / 82,500 |
| ten tasks, with it and point 1 below | 6,600 / 6,900 | 24,900 / 26,000 |

## Decision

1. A pacing step (`gc_inc_pace`) sweeps at most one batch (`SW_BATCH`) under the lock. The thread sweeps the rest of its
   share once it let go of the lock, in ranges like a worker's (`gc_bg_due`, `gc_bg_range`): still one range in hand
   at a time, so ADR 1765's table of who writes what holds as it is.
2. A thread takes its share with it when it lets go of the lock (`gc_bg_share`). Otherwise the next thread, a game's
   main thread, swept for the helper that took the block.
3. An idle worker that finds an allocating thread's range in hand waits for it, one worker at a time (`gc_bg_wait`). It
   used to go to sleep, which is right when another worker sweeps, for that one goes on; an allocating thread stops
   after its share, and the rest of the sweep was then left to the threads that allocate.
4. Past half of the bytes the sweep has (two fifths of the goal) the whole share is swept under the lock as before. A
   thread can lose its core with a range in hand, and then nobody else can take one. With every core busy the sweep was
   not done when the next mark began, whose stop swept the rest: up to 18 ms, in most of the marks.

Heap words 526 (`H_SWDUE`) and 527 (`H_SWWAIT`).

A list that grows in place drops its share instead (`he_extend`): between the new pages and the new header no stop is
let in. A share that is dropped, or finds a range in hand, counts again in the next step.

## Test

`tests/stress/gc_lowpause_big_blocks.ail`: tasks that take, keep and check big blocks, one that grows long lists in
place, small records on the main thread; then the program runs itself with `AIL_GC_LOG=1` with every worker busy, and at
most a quarter of the marks may begin with a sweep of a millisecond or more to finish. Planted faults: no share outside the lock,
3 of 3 runs fail (28 to 47 of 34 to 53 marks late); point 4 taken out, 4 of 6; two threads given the same range, 6 of 6.

## Rejected alternatives

- **No share beyond the batch:** as fast while a worker is idle; without one the sweep falls behind (above).
- **Point 1 without point 3:** beside two tasks that take lists of lists, on 4 processors, the slowest tenth of the frames
  took 10.8 to 12.8 ms instead of 6.8 to 7.9, and the tasks made a quarter fewer blocks.
- **Take back ADR 1873:** ten tasks are then as without it, but the frames beside lists of lists or bytes get their long
  stops back (slowest 1% 27.6 ms instead of 14.3).
- **Wake the threads of a stop only after letting go of the lock.** A thread that wakes others while it holds the lock can
  lose its core to them for 3 to 5 ms (seen on 4 processors). Built and measured on 24: no clear gain, and one case slower.
