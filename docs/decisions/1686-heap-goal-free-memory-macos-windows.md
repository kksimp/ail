# 1686. The heap goal is held to free memory on macOS and Windows too

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)). No syntax and no setting
- **Topic:** Native heap and collector
- **Spec rules:** [mem.gc.5](../spec/06-memory.md)
- **Amends:** [ADR 1464](1464-heap-goal-held-to-free-memory.md) (Linux only until now)

## Context

Building Ail-LLM on the designer's 8 GB Mac took a 7.2 GB footprint (kksimp/ail#2896). The compiler's heap goal may
widen to five times its live bytes (ADR 1226). ADR 1464 holds that goal to the memory the system has free, but only on
Linux; on macOS the goal could still grow into swap.

## Decision

The rule of ADR 1464 applies on every target: a goal above 256 MiB is held so that the live bytes and the goal fit in
three quarters of the pages the heap holds plus the memory the system has available, never below one times the live
bytes or the floor. A program's own settings (mem.gc.9) are left as they are. What counts as available:

- **macOS:** `host_statistics64` (`HOST_VM_INFO64`): free, file-backed and purgeable pages, less the speculative pages,
  which are in both of the first two counts. These are the pages the kernel hands out without compressing or swapping.
- **Windows:** `ullAvailPhys` of `GlobalMemoryStatusEx`.

When the call is refused, the check stops for the run and the goal is the one the program would have had. The reading
allocates nothing; the macOS host port is asked for once.

## Options considered

- **`kern.memorystatus_level`:** rejected. Its percentage counts pages in active use, the build's own among them, so it
  reads high on a loaded Mac.
- **Free pages alone:** rejected. macOS keeps few pages free and most of the rest in the file cache, so nearly every
  large program would be held to one times its live bytes.
- **A lower widest goal for the compiler:** rejected in ADR 1464; it slows machines that have the memory.

## Consequences

- A program with a large heap on a Mac or a Windows machine short of memory collects more often, which is slower than
  the wide goal and faster than swapping. With memory free, nothing changes.
- The rule limits garbage, not live data. A build still needs about twice its live bytes.
