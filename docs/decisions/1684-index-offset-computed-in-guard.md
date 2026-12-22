# 1684. The fixed part of an index is computed once, in the loop's guard

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); kksimp/ail#2720 and #2750, found in
  Ail-LLM's convolutions; not syntax
- **Topic:** 7 — Optimisation
- **Spec rules:** [native.bce.16](../spec/23-native.md), [native.vec.8](../spec/23-native.md)
- **Extends:** [ADR 1062](1062-version-multi-exit-loops.md) (`xs[a + i]`), [ADR 1329](1329-vector-offsets-fma-dot-rows.md)

## Context

`w[2 * n + c]` in a loop over `c` kept its bounds check, and so stayed out of the vector lanes, while `w[n2 + c]` with
`n2 := 2 * n` before the loop ran four elements a pass. The product has an overflow check, so it can't simply move out of
the loop: a loop of no passes would then trap, and one that prints before the access would trap too early. The guard of
native.bce.16 took only an `a` computed before the loop. Programs worked around it by naming every offset by hand.

## Decision

- An `add`, `sub` or `mul` of `int`s in the loop that is an index, or a term of one, and whose operands are fixed in the
  loop or constants, is computed in the guard (`compiler/mir/indexoffset.ail`). The guard tests that each operand is
  within +-2^30 unless its range is known, and takes the operation only when its result then can't overflow, so the
  guard never traps. When a test fails, the loop runs as written with every check, so a trap keeps its pass, its place
  and its message, and the writes before it happen.
- The result is a value fixed in the loop, and the tests that exist for `xs[a]`, `xs[a + 1]` and `xs[a + i]` apply to it.
- In `xs[y + k]` with a constant `k` from 0 to 64 only `y` is taken, so that one test still serves every such `k`
  (native.bce.10).
- This alone never makes a second copy of a loop: a loop with no access to free keeps its code.
- `AIL_OPT_OFF=ivoffset` turns it off.

## Rejected alternatives

- **Move the product in front of the loop unchecked, wrapping.** A wrapped offset can be a valid index, and the loop
  would read the wrong element instead of trapping.
- **A check that traps in front of the loop.** It changes programs whose loop runs no pass, or prints first.
- **Leave it to the programmer, with a lint.** Both forms mean the same, and the plain one is the readable one.
