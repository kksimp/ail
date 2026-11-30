# 1418. The registers a parking thread publishes are its caller's, whatever the routine's code uses

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the follow-up named in kksimp/ail#1929, with the coordinator's OK
- **Topic:** 6 — Memory
- **Spec rules:** [mem.gc.10](../spec/06-memory.md) (new), [mem.gc.2](../spec/06-memory.md)
- **Relates to:** [ADR 0599](0599-native-threads-and-task-pool.md), [ADR 0562](0562-native-heap-size-classes-and-header.md), [ADR 0943](0943-per-thread-allocation-caches.md)

## Context

A thread that parks (`gc_poll`, a lock or task wait) calls `blocked_enter`, which records the callee-saved registers
with `gc_regs` and the stack pointer. The routine used one of those registers for its own value (the pool pointer,
which lived across a call), so the registers recorded were not the caller's. The caller's were in the routine's frame,
which is gone once it returns and was overwritten by the park path. A list header held only in a callee-saved register
of a thread parked in a loop was then not a root: its page was freed and reused (kksimp/ail#1923, seen on macOS ARM64,
fixed first by reordering the routine in #1929). The fix by reordering depends on the register allocator, which a later
change to it could silently break.

## Decision

`gc_regs` (both code generators) stores, for each callee-saved register the function itself saved at its entry, the
value in the save slot (the caller's), and the register's own value for the others. A function that contains `gc_regs`
is not shrink-wrapped (ADR 0625), so the slots are filled from its first instruction. `blocked_enter` is correct
whichever registers it uses. No new instruction, no change for a function without `gc_regs`.

## Checks

`tests/native/run/gc_park_regs.ail` (collections while a task is parked in a loop holding a list header in a register).
The code generated for both targets was read: the saves are at the entry and `gc_regs` loads them.

## Rejected alternatives

- **An assembly stub for `blocked_enter`.** It would need the thread slot and the pool address in assembly for four
  targets (Windows finds its slot differently); the save-slot read gives the same result in the code generators.
- **Relying on the reorder alone.** A later register allocation change could undo it with no test failing on Linux.
- **Scanning below the published stack pointer.** It would keep dead frames' words as roots and still miss a value
  the park path never stored.
