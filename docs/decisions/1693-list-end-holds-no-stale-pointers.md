# 1693. The unused end of a grown list's block holds no stale pointers

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)). No syntax and no setting
- **Topic:** Native heap and collector
- **Spec rules:** [mem.gc.2](../spec/06-memory.md)

## Context

The scan of a list object stops at the list's length. A list's element block that a stack slot or a register points into
is scanned whole, because the collector does not know the length there, and code that builds a list relies on that: it
writes elements before it raises the length. A block that is reused holds an old object's words in its unused end. Each of
them may point into a block that has been handed out again since, and keeps it alive.

In the compiler a list of 9,898 functions with room for 16,384 kept about 400 MB of dead data alive this way
(kksimp/ail#2896).

## Decision

When a list grows, the part of its new block that the growth does not fill is cleared, if the block is 512 bytes or more
and may hold pointers. Pages that never held anything are zero already and are not touched, so room that is never filled
costs no memory. A block that grows in place clears the reused pages it takes over. Lists of numbers are left alone.

The clearing happens before the block is put in the list. In low-pause mode a marker that reads the block earlier finds
the old words, as it did before, which costs memory and never correctness.

## Options considered

- **Not scanning a block through a pointer straight into it:** rejected. It frees elements of a list under construction.
- **Clearing the whole new block:** rejected. It clears what the copy and the pushes write anyway; growing one list to a
  million texts took about twice the time.
- **Clearing blocks made at their final size too:** rejected. The caller fills them.

## Consequences

- Growing lists of texts by pushes, best of 7 in microseconds, three runs each on a shared 4-core Linux machine:

| Lists | Before | After |
|---|---|---|
| 400,000 of 70 | 7,421 to 11,961 | 7,333 to 10,730 |
| 100,000 of 300 | 2,198 to 3,799 | 2,209 to 2,279 |
| 10,000 of 3,000 | 1,256 to 1,690 | 1,266 to 1,680 |
| one of 1,000,000 | 292 to 315 | 281 to 400 |
| one of 30,000,000 | 112,298 to 124,748 | 91,287 to 135,132 |

  The differences are within the noise of the machine.
- An old block can still be kept alive by a stale word elsewhere on a stack (mem.gc.3). This removes one source only, and
  no small program was found that shows it reliably, so the evidence is the compiler's own peak.
