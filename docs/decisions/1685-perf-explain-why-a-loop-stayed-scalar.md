# 1685. `ail perf --explain` says why a loop stayed out of the vector lanes

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); asked for in kksimp/ail#2846, #2733 and #2731
- **Topic:** 22 — Tools
- **Spec rules:** [tool.perf.1, tool.perf.2](../spec/22-tools.md)
- **Extends:** [ADR 1021](1021-perf-explain.md), [ADR 1142](1142-element-wise-vector-loops-and-list-alias-classes.md)

## Context

A loop the element pass left alone got one line, "scalar: no vector kernel or lane pass took the loop", whatever the
cause. Ail-LLM's authors guessed at register pressure and at a cap of eight lists; the cause was the limit on the
operations in a body. The line was also wrong for some loops that do run in lanes: the remark found the loop by the
places of its remaining checks, so a loop whose every access is proven in range (`[y[i] * y[i] for i in 0..y.len()]`),
or which has no second copy, was reported scalar.

## Decision

- `vmap_loop` (`vecmap.ail`) gives the reason where it gives up instead of `false`, and `vec_maps` notes it per loop when
  remarks are wanted. The wording is in one file, `vecwhy.ail`: a body over the limit (with both numbers), two lists that
  may be one list (by name), a value carried from pass to pass, a branch, a bounds check that stayed, a call or an
  operation with no lanes, and so on, each with the way out where there is one.
- `rk_lanes` (`remarks.ail`) finds a loop with no checks left by the values it computes, which keep their numbers, and a
  loop with no second copy by the block its note names.
- No reason uses the word "elements", which the examples of the spec look for to prove that a loop runs in lanes.
- Nothing is noted in a build that does not ask (ADR 0868).

## Rejected alternatives

- **Work the reason out again in `remarks.ail`** from the shape of the loop. It would drift from the pass, which is what
  tool.perf.2 rules out.
- **A code for each reason.** The wording is non-normative (tool.perf.1); no reader of codes exists.
