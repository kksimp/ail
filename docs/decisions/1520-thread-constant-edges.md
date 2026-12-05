# 1520. Edges that pass a constant skip the join's comparison

- **Status:** Accepted
- **Date:** 2026-12-05
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); float speed lane (Kaleb 2026-12-05:
  float benchmarks toward 0.85x C); not syntax
- **Topic:** native backend
- **Spec rules:** [native.thread.1](../spec/23-native.md)
- **Extends:** [ADR 0623](0623-branch-and-codegen-peepholes.md)

## Context

An inlined function with several `return`s ends in a join block whose parameter is the result. When the caller
compares that result with a constant (`if hit(s, o, d) > 0.0`), every miss in raytrace's `hit` passes `-1.0` to the
join, which then loads `-1.0` and `0.0` from the constant pool, compares them and branches: four instructions and a
branch per miss, for an answer known at compile time. `thread_bools` (ADR 0623) bypasses a join that branches on a
`bool` parameter, not one that compares a number first.

## Decision

`compiler/mir/threadconst.ail`, run once per function before `select_branches`: a block that is not a loop header,
holds one comparison (`lt le gt ge eq ne` or their `f` forms) of one of its parameters with a constant, and branches
on it, is bypassed on each incoming edge whose argument for that parameter is a constant. The edge goes to the
target the comparison picks, with that target's arguments (the block's parameters replaced by the edge's
arguments). The redirection is undone if any value the block defines is then read in a block it no longer
dominates. A NaN constant is left alone. `AIL_OPT_OFF=threadconst` turns it off.

Measured (cloud x86-64, callgrind, perfbench default sizes, big ones / 10): raytrace 152.65M -> 140.15M instructions
(-8.2%); the other twelve programs unchanged.

## Rejected alternatives

- **Threading into loop headers.** A loop's first pass would enter its body straight from the preheader; matmul and
  mandelbrot ran 2-5% more instructions that way, since the loop passes see a second way into the body.
- **Folding in `simplify`.** `simplify` runs many times per function; the dominator check this needs belongs in one
  late pass.
- **Range facts (`t > 0.001` implies `t > 0.0` on the computed edges).** Larger, and not needed for the constant
  edges that carry the cost here.
