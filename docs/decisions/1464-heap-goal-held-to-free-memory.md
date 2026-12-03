# 1464. The heap goal is held to the memory the system has free

- **Status:** Accepted
- **Date:** 2026-12-02
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the option was picked under the designer's standing delegation of non-syntax calls. No syntax and no setting
- **Topic:** Native heap and collector
- **Spec rules:** [mem.gc.5](../spec/06-memory.md)
- **Amends:** [ADR 1187](1187-heap-goal-and-page-return.md) and [ADR 1226](1226-compiler-wider-heap-goal.md) (how far the goal widens)

## Context

The compiler stopped fitting ail-linux (5 GB of RAM and 4 GB of swap) when it built itself. It reached 4.4 GB resident
plus 2.1 GB swapped and thrashed, and an earlier build on that VM was OOM-killed. A Linux x86-64 build of the compiler
holds at most about 630 MB live. Since ADR 1226, the goal may widen to five times the live bytes, and the heap peaked
at 4.3 to 4.9 GB.

The goal widens while collecting takes more than about 6% of recent run time. On a machine short of memory the
growth goes to swap, and a collection that reads swapped pages takes longer. That raises the share again, so the goal
widens further. Machines with enough memory never see this loop.

## Decision

On Linux, when a collection sets a goal above 256 MiB, the collector reads `MemAvailable` from `/proc/meminfo`. It
then holds the goal so that the live bytes plus the goal fit in three quarters of the memory the heap can count on:
the pages it holds now plus what the system has available. The goal never drops below one times the live bytes or
the floor. A program's own settings (`gc.tune`, `AIL_GC_GOAL_MB`, `AIL_GC_GROWTH`, mem.gc.9) are not touched. When
`/proc/meminfo` cannot be opened, the check stops for the run. The reading allocates nothing: it uses one 4 KiB
buffer, mapped once, and heap state words 487 and 488. macOS and Windows keep the goal as before for now.

The code is in `compiler/rt/native/heap_avail.ail`, with one line in `hg_goal`.

## Measurements

Linux x86-64 cloud container. The stage-2 compiler builds `compiler/main.ail` from a fresh build cache. To simulate
a smaller machine, `/proc/meminfo` was bind-mounted in a private mount namespace with `MemAvailable` kept at M minus
the build's resident size:

| memory free to the build | before: peak, wall | after: peak, wall |
|---|---|---|
| 15 GB (real) | 4.36-4.89 GB, 51.5-56.6 s | 3.91-4.62 GB, 51.0-53.5 s |
| 8.5 GB (a 9 GB VM) | 4.26 GB, 54.3 s | 4.72 GB, 51.0 s (never capped) |
| 4.5 GB (a 5 GB VM) | 4.35 GB, 54.3 s (swaps there) | 3.49 GB, 56.1 s |

The executables it builds are byte-identical; the cap changes only when collections run.

## Options considered

- **Lower the compiler's widest goal from five to three times live:** rejected. Every machine pays for it: the build
  takes 75 s instead of 62 s at three times, and 95 s at two times.
- **Cap by total physical memory:** rejected. It does not see other processes, which are the reason a VM runs short,
  and on an 8 GB machine it would cap the build even with memory free.
- **Read the cgroup limit too:** left for later. A container's `MemAvailable` is the host's, but ail-linux and
  the designer's machines are not containers.
- **An environment variable:** rejected, for the same reason as in ADR 1187 (no GOGC-style hidden setting).

## Consequences

- Machines with enough free memory see no change.
- A machine short of memory collects more often, which is slower, instead of swapping. The build needs the
  seed built after this change for the stage-1 build; the stage-2 build has it at once.
- Follow-ups: macOS (`kern.memorystatus_level` or `host_statistics64`), Windows (`GlobalMemoryStatusEx`), and cgroup
  limits.
