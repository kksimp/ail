# 1854. `min` and `max` of floats are a few instructions, not a call

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 7 — Optimisation
- **Spec rules:** none new; the results are those of [trait.std.2](../spec/10-traits.md) and
  [type.num.11](../spec/04-types.md)
- **Extends:** [ADR 1489](1489-vector-max-min-sqrt.md)

## Context

`a.max(b)` and `a.min(b)` on `float` and `f32` called the runtime: about 25 instructions, and every float the
function held in a register went to the stack around the call. The bounds of a posed body in `std.gfx3d` took 9,100
of their 16,500 instructions there. Only the loops that run on vector lanes had them without a call (ADR 1489).

## Decision

Two operations, `fmax` and `fmin`. `compiler/mir/floatpick.ail` puts them in place of the calls that are left after
the loop passes, so those passes still know the calls and vector loops stay as they were. A small function that calls
them counts as one that calls nothing, so it can be copied into its callers.

The result is one of the operands, bit for bit what the call gave: a NaN is the greatest value, and of two equal
values (`-0.0` and `0.0`, or two NaNs) it is the receiver.

- **x86-64** (`compiler/x64/gen_pick.ail`): `vmaxsd` and `vminsd` give their last operand when the two are equal or one
  is a NaN. With the receiver last that is right except when the operand that must win or lose as a NaN is one, so a
  test for that goes first and its case is out of line. With a constant there is no test: `x.max(0.0)` is one
  instruction.
- **ARM64** (`compiler/a64/gen_pick.ail`): `fcmp`, `fccmp`, `fcsel`, no branch.

`AIL_OPT_OFF=floatpick` leaves the calls. `abs`, `sqrt`, `floor`, `ceil` and `round` were single operations already.

## Alternatives

- **The chips' own minimum and maximum alone** (`vmaxsd`, `fmax`, `fmaxnm`). Each differs from the rule for a NaN or
  for `-0.0` against `0.0`. Rejected.
- **Selects by masks on x86-64**, as the lanes do. No branch, but six instructions that wait for each other; the test
  for a NaN is predicted right in any real program. Rejected.
- **Copy the runtime function into its callers.** Its four compares and branches come along. Rejected.
- **Lower to the operations at once.** Every loop pass would have to learn them beside the calls it knows. Rejected.

## Consequences

Times on a cloud x86-64 host, least of 5 runs, nanoseconds an element (before, after): `x.max(0.0).min(1.0)` summed
over a list 2.98, 0.49; the larger of two lists' elements summed 1.60, 0.51; the bounding box of points in a struct
2.53, 1.66. Checking the compiler's own source takes the same number of instructions.
`tests/native/run/float_pick_edges.ail` compares every pair of 15 awkward values, in registers, in memory and as
constants, with the rule worked out on their bits.
