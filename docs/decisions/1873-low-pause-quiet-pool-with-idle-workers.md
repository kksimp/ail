# 1873. Low-pause: a mark that began with a busy pool becomes quiet once the pool is

- **Status:** Accepted; its first point holds only while collections are far apart (amended 2026-12-29, see "Taken back" and "Put back, while collections are far apart")
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none (no observable behaviour changes)
- **Builds on:** [ADR 1764](1764-low-pause-debt-follows-marking.md) (quiet mark), [ADR 1765](1765-low-pause-sweep-beside-the-program.md) (sweep beside the program)

## Context

A low-pause mark that begins with at most one busy worker is "quiet": idle workers mark, the threads that allocate
pay only where the mark is behind, and an idle worker sweeps after the stop. With two or more busy workers at that
moment everything was as before those two changes: the threads that allocate owe marking for every byte, four times as
steeply, and the whole sweep is in the stop. The test was made once, at the mark's start.

A game that loads or computes on two tasks when a mark begins therefore got its worst frames: 0.8 GB live, two
computing tasks, four workers: longest frame 44 to 81 ms, although half of the workers slept all the time.

## Decision

1. `gc_pool_quiet` says yes when at most one worker is busy, as in ADR 1764, or, *while collections are far apart*, when
   at least a quarter of the running workers are not busy.
2. A mark that began with a busy pool becomes a quiet one at the first slice an allocating thread is about to pay for
   while the pool is quiet (`gc_inc_pay`): `H_IQUIET` is set and the ratio drops to a quarter, never below 16. It does
   not go back: the schedule still charges the allocating threads when no worker gets a core.
3. The sweep after a mark is left to a worker when the mark was quiet or the pool is quiet when the mark ends
   (`gc_bg_may`).

A mark with every worker busy, and the default collector, are unchanged.

The table of ADR 1765, who writes what the sweeping worker reads, holds for any number of threads that allocate: each
of its rows is a rule under the allocation lock, in a stop or with a swap, and none counts threads. What is new is only that
more than two of them allocate beside the worker. `tests/stress/gc_lowpause_hint.ail` runs three.

## Taken back

With point 1 a mark beside ten busy tasks is quiet on a machine with 24 processors, so its sweep is owed, and a thread
that takes a big block sweeps its share of 2 to 4 ms while it holds the allocation lock. A loop of 60 frames a second that
allocates 20,000 small objects a frame, beside ten tasks that take 5.6 MB lists of `int`, native Windows, three rounds,
the middle frame's allocations in milliseconds: 6.7 / 6.1 / 6.4 without this ADR, 50 / 56 / 49 with point 1 alone added,
5.5 / 6.5 / 6.1 with the rest of this ADR (and six other open changes) but not point 1.

What is lost with it: beside two or more busy tasks the sweep is in the stop again and the threads that allocate pay
for the marking. Four tasks that take lists of lists, the same machine, slowest 1% of the frames: 27.6 / 27.8 ms, where
point 1 gave 14.3 / 16.7.

## Put back, while collections are far apart

A 3D game with 1.3 GB live and three helper tasks that are never idle made a collection every 0.7 seconds. Without point 1
each swept in its stop: 9.3 ms on average on 24 processors, 1.2 to 1.9 ms without the helpers, and at least 12 frames of a
50-second walk took over 16.7 ms.

The harm above comes from how often a sweep is due, not from how many workers are busy: the threads that allocate pay a share under the
lock for each big block only while pages are owed. So the runtime adds up what all threads spend sweeping (`gc_sweep_range`),
and at a mark's start compares it with the time since the last collection (`gc_calm`). When twice the sweep
fits in that time, collections are far apart and a quarter of idle workers makes a pool quiet. Else, and before the
first collection, at most one worker may be busy.

A frame thread that allocates 20,000 small objects a frame beside helpers that compute and then make a list of 60 KB
to 2 MB, 1 GB live, most of it small objects; cloud x86-64, 4 shared cores; two or more runs:

| Helpers, workers | Stops, mean | Longest frame | Frames over 16.7 ms |
|---|---|---|---|
| 2, of 4 | 26-33 ms to 0.1 ms | 38-67 ms to 4-36 ms | 4-8 of 600 to 0-3 |
| 3, of 8 | 26-30 ms to 0.2 ms | 164-174 ms to 14-17 ms | 4 of 900 to 0-1 |
| 5, of 8 | 26-29 ms to 0.1 ms | 256-309 ms to 22-46 ms | 5 of 900 to 2-3 |

Twice, and not more: in the game the limit was four times at first, and 3 to 7 collections of a drive, in pairs 50 to 270 ms
apart, still swept 4.5 to 12 ms in their stop: the first of each pair had 3.2 to 3.9 times its sweep. Ten tasks that take
big blocks on the same machine: 0.1 to 0.3 times (`int`, bytes).

The time is a sum over threads, and a sweep in the stop, by all threads at once, sums to several times one beside the program
(in the game 60-80 ms after 10-20), because they share the memory's speed. Compared by that time, one sweep in the stop made
the next collection look near as well: four tasks that take lists of lists have 2.3 to 3.0 times their sweep while they sweep
beside the program, and after one collection below two they swept in their stops for the rest of the run (runs with a mean stop of
0.1 ms, and of 18 ms). So a sweep in the stop counts what its pages cost in the last sweep beside the program (`gc_calm_stop`,
heap state word 531), or its own time when that is less or none was measured yet.

`tests/stress/gc_lowpause_crew.ail` reads the log and fails when such collections sweep in their stop: without this rule 67
of 69 do.

## Measured

With point 1, so not what this ADR gives without it:

Cloud x86-64, 4 shared cores, 0.8 GB live, 900 frames paced at 60 a second; milliseconds; "before" has ADR 1765 on.

| Beside the frame thread | Longest frame | 99th frame |
|---|---|---|
| 2 tasks that compute | 44-81 to 17-25 | 30-43 to 14-16 |
| 4 tasks that compute | 72-80 to 45 | 50-58 to 34 |
| a parallel step each frame, loaders, 1 task that computes | 56 to 23 | 24 to 17 |

Peak memory is level. A program whose workers all allocate all the time (4 threads, 6,000 rounds each, 5 runs) takes
1,857-2,071 ms after 1,876-2,128 ms; in a quarter of the rounds, where the start and end weigh more, it was 5 to 8% slower.
The host has four cores, so tasks that compute also take the frame thread's own: part of what is left is that.

## Rejected alternatives

- **Point 1 always:** see "Taken back".
- **A fixed time between collections, or a limit on the heap's size:** both depend on the machine; the sweep's own time does not.
- **The slower schedule for every mark, busy or not:** 10% more peak memory and no better frame in programs with idle
  workers, which are quiet under this rule anyway.
- **The sweep always beside the program:** 35% slower when every worker allocates, since the threads then sweep in small
  batches what the stop sweeps in parallel. This is ADR 1765's own reason, measured.
- **Count idle cores and not idle workers:** the load of a machine is a system call away and a second old.
