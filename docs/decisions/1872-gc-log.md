# 1872. `AIL_GC_LOG=1` prints what each stop of the collector spent its time on

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none new (`AIL_GC_LOG` is listed in `mem.tune.1`'s table)
- **Builds on:** [ADR 1541](1541-low-pause-collector.md) (low-pause collector), [ADR 1397](1397-std-gc-hint-and-stats.md) (`gc.stats()`), [ADR 1765](1765-low-pause-sweep-beside-the-program.md) (sweep beside the program)

## Context

A game saw stops of 5 to 14 ms and could not tell which phase they were. `gc.stats()` counts stops only as a sum
and a longest, and `AIL_GC_STATS` lists what is live. `gc.stats()` once a frame also changes what it measures: it
finishes a sweep that is still owed (ADR 1540) before it answers.

## Decision

With `AIL_GC_LOG=1` in the environment the runtime makes one line for each stop, once the threads run again, and
writes it to standard error:

```
gc stop: start at 8123456.120 took 0.310 ms: wait 0.021, caches 0.004, owed sweep 0.090, roots 0.180, resume 0.015; swept by allocating threads since the last end 0.400, by all 21.300 in 710.500
gc stop: end at 8123501.700 took 5.420 ms: wait 0.018, caches 0.006, mark 0.110, sweep 5.270, resume 0.016; mark ran 45.270, by allocating threads 0.000, MB allocated meanwhile 21; live MB 1033
```

- `at` is the clock of `time.mono_ns()` in milliseconds, so a line can be matched with the program's own frames.
- The kinds: `start` and `end` of a low-pause mark; `look`, a stop that wanted to end the mark and found more than a
  slice left; `share`, a stop that handed marking work to idle threads; `whole`, a collection in one stop.
- The phases: `wait` until every thread is parked, `caches` handed back, `owed sweep` of the collection before,
  `roots`, `mark`, `check` (`AIL_GC_VERIFY`, `AIL_GC_STATS`), `sweep`, and `resume`. A phase under a microsecond is left out.
- What a stop does not show and a frame still pays: the time threads that allocate spent marking and sweeping between the stops.
- `by all A in B`: what all threads together swept for the last collection, and the time since it. In a program with threads, `A` below
  half of `B` means collections are far apart (ADR 1873).
- `at its limit` means the allocation reached the mark's hard limit, so the stop marked what was left.
- `last to stop` ends the line of a stop that waited a tenth of a millisecond or more: the thread it waited for last (the
  main thread, or a worker by its number) and the place where that thread stopped, with up to two of the calls that led there:

  `; last to stop: thread 1, a loop of the function called at game.ail:50:33 in land(..), called at game.ail:91:9 in build(..)`

  The place is the first one *after* the wait where the thread could stop, so what held up the stop ran just before it. A
  loop has no entry in the program's call table, so its function is named by the call that led to it, or, in a task's own
  function, by the closest call in the machine code (`a loop near`, which can be in a neighbouring function).

  After half a millisecond of waiting for a thread the line also says how long that thread was on a core, as in `; on a core 0.210 of the
  last 19.480 ms` (Linux and Windows). Little of it means that the thread waited in a call that does not count as parked (the
  place names it) or that the system ran other threads on its core; all of it means that it computed with no stop point. An
  idle worker in a step of its own says `marking or sweeping beside the program`.

**Who writes.** In a program with threads the thread that stopped the others still holds the allocation lock when it
makes the line, so it only puts the line into a ring of 256 KiB, and an idle worker writes it, holding no lock and
counted as parked. So a slow disk or a slow reader of standard error holds up neither the program nor the collector.
Lines arrive in order and whole. They can come later than their stop while every worker is busy; the program's end writes
what is left, waiting a second at most for a reader that has stopped. Only when the ring is full does the thread that
made the line write itself, under the lock. A program with one thread writes at once. (The first version wrote every line
under the allocation lock: a game on Windows then had frames of 14 to 700 ms with the log on and none over 12.5 ms in three
walks without it. `tests/stress/gc_log_slow_reader.ail` holds the log's reader back and checks the longest step.)

Off, a stop costs a load and a branch for each phase, and an allocation's own slice of marking or sweeping one more, as does a
thread that stops for the collector or goes to sleep.
No code the compiler emits changes.

The line is an aid for people, not an interface: its words may change with the collector.

## Rejected alternatives

- **More keys in `gc.stats()`:** sums and maxima do not say which stop was long, and reading them often changes the sweep.
- **A table at the program's end:** a game is often closed by its window, and a line at the time of the stop can be matched with a frame.
- **Asking the system where a late thread is while the stop waits:** the exact place, but it needs a signal on Linux and a
  suspended thread on macOS and Windows, which changes the wait it reports.
- **Writing inside the stop:** the write would be part of what it measures.
- **Writing under the allocation lock, after the stop:** a write that waits holds up the next allocation of every thread and
  the end of the mark, so the log makes the pauses it is there to find.
- **Writing by the thread that stopped the others, after the lock:** often that is the main thread of a game, which would
  still wait for the write.
