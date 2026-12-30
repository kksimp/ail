# 1397. `std.gc`: a collector hint and pause statistics

- **Status:** Accepted (low-pause builds: amended by [ADR 1874](1874-gc-hint-starts-a-low-pause-mark.md))
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 23 — Compiler architecture
- **Rule:** `mem.gc.8`; issue #1801 (item 2)

## Context

ail-llm decodes token by token. It would collect between tokens, or while it waits for a
request, instead of in the middle of a hot section, and it needs to report how long the
collector paused inside that section. The collector has no program-facing surface today:
only `AIL_GC_STATS` and the leak report, both outside the program.

## Decision

A new safe standard module `std.gc` with two functions, no capability:

- `gc.hint() bool` collects now when at least half the heap goal has been allocated since
  the last collection, else does nothing. It returns whether it collected. With threads it
  takes the allocation lock as a cache refill does, so the collection stops the others the
  usual way, and it looks again under the lock in case another thread collected first.
- `gc.stats() Map[str, int]`: `collections`, `pause_us`, `max_pause_us`, `hinted`,
  `live_bytes`. The pause is read where the heap goal already takes it (`hg_goal`), so
  collections cost no extra clock call; four words of the heap state hold the counters.

## Why

- **Module.** `std.mem` is the C-allocator module and every function of it is unsafe
  (`unsafe.mem.1`); a safe function there would blur that line. A name in `std.task`
  would not say what it does. A module of two functions is cheap in the checker and the
  lowering (one name list, one signature table, one lowering line each).
- **Half the goal.** It is the smallest fraction that makes a hint useful (a hint at a
  quarter would collect nearly as often as the goal does) and keeps the heap's peak
  within the `mem.gc.5` bound.
- **A map.** The same shape as `net.stats()` (`std.net.78`): new counters add keys, not
  signatures.

## Rejected alternatives

- `mem.collect_hint()` and `mem.stats()` as the issue wrote them: see Module above.
- A hint that always collects: a program calling it in a loop would collect on every turn.
- A fraction argument: another number for a program to get wrong; the goal already adapts
  to the share of time spent collecting (`mem.gc.5`).
- Pauses in milliseconds: most pauses of a small heap are under one.
