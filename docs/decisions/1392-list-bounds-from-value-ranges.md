# 1392. Bounds checks dropped by value ranges and a dominating length test

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** [native.range.4](../spec/23-native.md)
- **Builds on:** [ADR 1063](1063-function-wide-value-ranges.md), [ADR 0577](0577-bounds-checks-in-counted-loops.md)

## Context

Issue #1815 (Clove's context-mixing engine): every read and store of a
`List[int]` indexed by `CONST + i * 175 + byte` kept `cmp len; jae trap` although
the index is at most 2248 and a test `if m.len() < 4096: return` came first.
The function-wide ranges of ADR 1063 already bound the index and the length value,
but they only dropped overflow, division and shift checks, never a list's check.

## Decision

`apply_ranges` also clears the check of a `get` or `set` when the index
interval is within `0 ..< L`, where `L` is the largest lower bound that the
interval analysis gives any `len` of the same list in that block (the
branch facts of ADR 1063). The list must have a length nothing in the function
changes: a function parameter or the result of a call whose every use is `len`,
`get`, `set`, `cap` or `data`; any call, store, jump or return taking it makes
its length unknown, as in the rule of bce.ail that a call changes the lists it
gets. `AIL_OPT_OFF=vrbounds` turns it off.

## Measured (x86-64, cloud container)

The issue's function, 40 million calls: 214 ms before, 166 ms after; the bounds
jumps in the test program fell from 43 to 19; outputs are identical with
`AIL_OPT_OFF=vrbounds` (test `range_bounds`).

## Rejected alternatives

- **Hoisting the checks out of each loop** (the loop versioning of ADR 0577):
  the case has no loop-carried index shape it can version, and the ranges
  already hold the facts.
- **Trusting a length fact for any list value.** A list fetched from another
  container or passed to a call can change length in between; the stable-list
  rule keeps the proof local.
