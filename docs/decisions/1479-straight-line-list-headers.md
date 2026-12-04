# 1479. Straight-line list accesses read the list header once

- **Status:** Accepted
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 23 Native code generation
- **Spec rules:** [native.bce.22](../spec/23-native.md)
- **Extends:** [ADR 0890](0890-optimizer-roadmap-to-match-c.md) (native.bce.11)

## Context

Issue #2072 (Clove's max engine). In a counted loop native.bce.11 reads a list's length and element pointer once,
but straight-line code read the element pointer from the header before every `get` and `set` (`mov 0x10(%reg)`), even
between two reads with no store, so unrolling a loop by hand traded its index arithmetic for one load per access.
Clove's `inputs` step (8 histories, 16 byte copies) spent about 12 of its 36 instructions per history on these
reloads, and `xs[k + 1]` was an `add` rather than a displacement.

## Decision

A new pass (`compiler/mir/splitget.ail`, after the loop header hoisting) splits, in each run of instructions that
cannot change a list header (no call, no store but to an element or an object's slot, no primitive with effects:
what load forwarding already forgets headers on), every `get` and `set` of a list accessed twice or more in that run:
a checked access becomes `len`, `bounds` and the access, and the access an `ldx` or `stx` through a `data` read.
Load forwarding then reads each header word once for the run, and address folding (ADR 0625) puts `k + 1` in the
load. The check is the same instruction with the same site and length, so a trap is unchanged.

Measured with callgrind on Linux x86-64 (cloud container), the issue's repro grown to Clove's eight histories, called
from two loops so it is not inlined: 129 to 76 instructions per call of `inputs`. A list accessed once in a run is
left whole: there the split form costs one instruction more on x86-64 (`cmp` reads the length from memory).

## Rejected alternatives

- Splitting every access: a lone checked access grows by one instruction, and long-lived element pointers raise
  register pressure for nothing.
- Keeping the element pointer across calls when the callee can't resize the list: needs an effect summary per
  function; the runs between calls are where Clove's cost is.
- Doing it in the code generators: the MIR forms already exist, and forwarding and folding then apply unchanged on
  both targets.
