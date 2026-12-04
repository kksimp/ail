# 1321. The register allocator keeps short temporaries in loops out of memory

- **Status:** Accepted
- **Date:** 2026-11-28
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority (kksimp/ail#1598, item 1)
- **Topic:** 25 — Optimization strategy
- **Spec rules:** none (instruction selection and register allocation; no behaviour changes)

## Context

When a function runs out of registers, `compiler/codegen/alloc.ail` spilled the value with the lowest use weight.
In ail-llm's two-row kernel that was often a temporary read on the next instruction inside the loop: spilling it
costs a store and a load and frees a register for two positions only, so a chain of accumulator versions went
through memory one by one.

## Decision

The spill choice compares cost, not weight: a value whose interval is at most 64 positions and that is defined or
used inside a loop costs eight times its weight. Ties still spill the value that lives longest. The lane measured
7.7% less time on the two-row kernel. The loop scan runs only for functions that already run out of registers.

## Rejected alternatives

- **Weight divided by interval length (the textbook spill metric).** Changes every spill choice at once; the narrow
  rule fixes the measured case and leaves other code as it was.
- **A second allocation pass with splitting.** Slower to compile and much larger.

## Amendment 2026-12-03: the versions of a spilled value share one slot (kksimp/ail#1598 item 1)

A spilled value took a slot of its own, so a loop value held in memory (one live across a call in the loop, where
x86-64 has five callee-saved registers) went through two slots: the header parameter's and the new version's, and
the edge back to the loop copied one to the other through a register. Clove's fast decoder did four such copies a
symbol. `Scan.slot_for` now gives a spilled value the slot of a value it is moved to or from (an edge argument and
its parameter, a `copy`, an operation done in its operand's register) when no value held in that slot is live with
it, judged on the ranges before ADR 0848's holes are cut. The edge move is then from a slot to itself, which emits
nothing. Vectors keep slots of their own.

Measured (cloud x86-64, callgrind): Clove `fast.decompress` on 2 MB of text, 38.30 M to 36.49 M instructions
(-4.7%); the issue's one-row and two-row kernels are unchanged by this part. Test:
`tests/native/run/slot_share.ail` (rotations and a swap of spilled values across a call).

With values in slots more common, the x86-64 generator compares a spilled operand from its slot in two more
places: a comparison whose operands are both spilled loads one and compares with the other's slot, and a bounds
check against a spilled list length is `cmp index, [slot]` (each one instruction fewer). Clove `-m opt` on 300 KB of
text: 651.1 M to 632.4 M executed instructions, not counting alignment no-ops (-2.9%, both parts). arm64 has no
memory operands for these and more registers; its code is unchanged by this part.

Rejected: coalescing before allocation (merging live ranges joins values a register could have held apart, and
needs an interference graph the linear scan does not build); a slot per value with a peephole that drops the copy
(the copy is not dead, the two slots hold different values for part of the loop).
