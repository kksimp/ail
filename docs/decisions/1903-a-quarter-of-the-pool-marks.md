# 1903. Low-pause: beside a quiet pool a quarter of the workers mark, and all of them when the mark falls behind

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none (no observable behaviour changes)
- **Builds on:** [ADR 1764](1764-low-pause-debt-follows-marking.md) (the schedule of a quiet mark), [ADR 1873](1873-low-pause-quiet-pool-with-idle-workers.md) (when a pool is quiet)

## Context

While a low-pause mark runs, every idle worker marks. On a machine with 24 processors (12 cores) that is 23 threads, and the
stops are short, yet the thread that draws gets slower for as long as the mark runs. A loop of 60 frames a second that
reads about 500 MB of small objects at random took 12.6 ms for a middle frame during a mark and 6.3 ms outside one,
its slowest 27.5 ms.

Native Windows, 12 cores with two threads each, pool of 24, three rounds of 8 seconds a row. "Cost" is what one mark
adds to the frames it touches, all together. The first 11 workers are bound to processors of cores that no other thread of
the pool uses, the other 12 to the second processor of those cores (`win_pin.ail`).

| Workers that mark | Middle frame in a mark | Longest | Mark takes | Cost |
|---|---|---|---|---|
| all 23 | 12.6 ms | 27.5 ms | 54 ms | 17.9 ms |
| the first 11 | 10.5 ms | 15.5 ms | 57 ms | 13.1 ms |
| the first 7 | 9.4 ms | 12.1 ms | 60 ms | 12.0 ms |
| at most 4 of the first 7 | 9.4 ms | 12.8 ms | 65 ms | 11.4 ms |
| at most 4 of all | 9.1 ms | 13.8 ms | 105 ms | 19.2 ms |
| all 7 of a pool of 8 | 8.7 ms | 12.5 ms | 66 ms | 10.8 ms |

So more than about seven workers end the mark hardly sooner, and the workers that share a core with another thread of the
pool add a third of the cost. A limit on the number alone spreads the same cost over more frames.

## Decision

1. In a mark that begins with a quiet pool only the workers in the first quarter of the pool mark, and at least three
   (`gc_inc_few`, `H_IMOST`). The pool's order puts the workers with a core of their own first where the runtime binds
   threads. The others go back to sleep and stay counted idle, so a task that is queued starts at once.
2. An allocating thread that takes the slow path compares the mark with twice the pace of its schedule
   (`gc_inc_late`). When more than a sixteenth of the work is missing, the few do not keep up, or they all have a task:
   every idle worker is woken and marks until the mark ends.
3. A mark that begins with a busy pool is as before, as are the sweep and the default collector.

A pool of up to 4 threads has at most three workers, so nothing changes there.

## Measured

The finished rule, same machine, four rounds of 8 seconds a row, before to after:

| | Middle frame in a mark | Longest | Frames over 16.7 ms | Mark takes | Cost |
|---|---|---|---|---|---|
| 500 MB live, 3 helper tasks | 12.8 to 9.4 ms | 26.3 to 14.5 ms | 9 to 0 | 54 to 69 ms | 22.1 to 10.9 ms |
| the same, pool of 8 | 9.0 to 8.4 ms | 14.2 to 11.9 ms | 0 to 0 | 61 to 103 ms | 9.5 to 11.3 ms |
| 120 MB live, no helper | 9.9 to 8.6 ms | 13.4 to 10.0 ms | 0 to 0 | 14 to 18 ms | 4.3 to 3.1 ms |
| 500 MB live, 10 helpers that make big lists | 16.5 to 14.4 ms | 92 to 87 ms | 41 to 43 | 75 to 77 ms | 68 to 62 ms |

- Peak memory: level with 500 MB live. With 120 MB it fell from 325 to 233 MB, because the goal follows the share of time
  spent collecting and the marks now take less of it; so there were 9 marks a run where there were 5 or 6, and what all
  marks of a run cost together stayed about the same.
- One thread that allocates as fast as it can, 900 MB scene, 8 runs each: 1,445 ms before and 1,444 ms after, peak 1,996 and
  1,988 MB, longest round 0.8 and 0.7 ms.
- The last row is the sweep of big blocks (ADR 1873) and is not helped.

Without point 2, and with no worker marking at all, the thread that allocates marked for 76 ms in a mark of a 160 MB
heap; with it, for 4 ms.

## Rejected alternatives

- **Only a limit on how many mark at once:** the table's fifth row: twice the mark's time at the same cost.
- **Every worker with a core of its own:** 11 of 12 cores cost more than 7 and ended the mark 3 ms sooner.
- **The number of cores instead of the number of threads:** a program that sets its pool smaller has said how much of
  the machine it wants to use, and the pool's order is known, the cores behind it are not on Linux.
- **A setting for the program:** it would have to know the machine. The schedule already tells when more help is needed.
- **Wake only the workers that mark:** the wake is one call on one word for all of them, and a worker that finds nothing
  to do sleeps again. The table's rows include that.
