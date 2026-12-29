# 1873. Low-pause: a mark that began with a busy pool becomes quiet once the pool is

- **Status:** Accepted, without its first point (taken back 2026-12-29 before it was in a seed, see "Taken back")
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

1. *Taken back:* `gc_pool_quiet` says yes when at most one worker is busy, or when at least a quarter of the running
   workers are not. It says yes when at most one is busy, as in ADR 1764.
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
point 1 gave 14.3 / 16.7. It can come back once the shares are swept outside the lock and that case is level.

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

- **The slower schedule for every mark, busy or not:** 10% more peak memory and no better frame in programs with idle
  workers, which are quiet under this rule anyway.
- **The sweep always beside the program:** 35% slower when every worker allocates, since the threads then sweep in small
  batches what the stop sweeps in parallel. This is ADR 1765's own reason, measured.
- **Count idle cores and not idle workers:** the load of a machine is a system call away and a second old.
