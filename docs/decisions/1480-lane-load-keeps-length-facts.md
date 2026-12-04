# 1480. A lane load of a `List[u8]` keeps the list's length facts

- **Status:** Accepted
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 23 Native code generation
- **Spec rules:** [native.range.4](../spec/23-native.md), [std.lane.14](../spec/std-lane.md) (unchanged)
- **Amends:** [ADR 1392](1392-list-bounds-from-value-ranges.md)

## Context

Issue #2071 (Clove's max engine). After `if wt.len() < WS ... return`, the stores into `wt` kept their bounds tests
when the function also took a lane load of `wt` (`lane.I16x16.load_u8(wt, at)`), and the load kept its own range test
(`at <= wt.len() - 32`) though the guard implied it. The lane load read the list's data pointer through `list_addr`
and a raw `load64`, a use that native.range.4 does not know, so the list stopped counting as one whose length nothing
changes; and the load's test compared with a fresh `len`, not the one the guard bounded.

## Decision

- The lane loads and stores of a `List[u8]` read its element pointer with the `data` instruction, as `xs[i]` does
  (`lower_lane.ail`). native.range.4 then still holds for the list's other accesses, and load forwarding may reuse the
  pointer.
- In value ranges (`vrange.ail`), a comparison with `xs.len()` or `xs.len() - c` of such a list takes the least
  length the branches before it showed for any `len` of the list, so the lane load's test folds away when a guard
  covers it.

Callgrind on Linux x86-64 (cloud container), the issue's repro: 41.07 M to 34.21 M instructions for 457,143 calls,
15 fewer per call (five store tests and the load's test). A load past the tested length keeps its test and traps
(`tests/native/run/lane_list_guard_trap.ail`).

## Rejected alternatives

- A lane-specific pass that drops the test when a guard dominates it: native.range.4 already proves list lengths, and
  one rule for every comparison with a length serves other range tests of the same shape.
