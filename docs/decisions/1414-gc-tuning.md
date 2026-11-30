# 1414. GC tuning: `AIL_GC_GOAL_MB`, `AIL_GC_GROWTH` and `gc.tune`

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 23 — Compiler architecture
- **Rule:** `mem.gc.9`; issues #1843 and #1883 (#1755 asks the same)

## Context

The Garlic browser measured a native heap of 3.4 times the live data after a collection, and
1.2 to 1.9 GB on a YouTube replay, with allocation and collection at 19 to 30% of instructions.
The heap goal is adaptive (`mem.gc.5`, ADR 1187): it widens while collection takes more than
about 6% of run time, and the widening can only be bounded by the compiler's own `hg_wide`. A
program that would rather use less memory, or more, has no setting.

## Decision

Two settings, each 0 (automatic) or positive, as environment variables and as one call:

- **Goal** (`AIL_GC_GOAL_MB`): the least megabytes allocated between collections. It replaces the
  adaptive floor (4 MiB at the start, up to 32 MiB).
- **Growth** (`AIL_GC_GROWTH`): the bytes allowed between collections as a percentage of the live
  bytes. It replaces the adaptive slack (a quarter of the live bytes times 4 to 12).
- `gc.tune(goal_mb, growth)` in `std.gc` sets both while the program runs; out-of-range values
  trap (`mem.gc.9`).
- A setting replaces only its own part of the goal: the other keeps adapting.
- The goal takes effect at once, the growth at the next collection (it is read when the goal is
  computed). The invalid environment value is exit 2 with the `run.limit.4` message, like the
  existing limits.

## Evidence

A program holding 32 MB live and churning small lists: peak 103 MB by default (3.2 times the
live data), 59 MB with `AIL_GC_GROWTH=25` at the same time (0.19 s against 0.18 s); with
`AIL_GC_GOAL_MB=256` 256 MB.

## Rejected alternatives

- **A young-generation size (#1883):** the heap is not generational, so the setting would name a
  thing that does not exist; the goal is what bounds the bytes between collections.
- **A growth factor as a float or a multiple of live:** a percent is an integer, the unit of the
  other environment settings, and `live / 100 * percent` does not overflow.
- **Replacing the whole adaptive goal when a setting is given:** a program that sets only the
  least would lose the widening that keeps a collection-heavy program fast.
- **A capability for `gc.tune`:** it changes no output and reads nothing outside the process,
  like `gc.hint` (ADR 1397).
