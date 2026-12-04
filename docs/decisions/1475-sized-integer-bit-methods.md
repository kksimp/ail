# 1475. Bit methods on the sized integers

- **Status:** Accepted
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the coordinator approved the scope
- **Topic:** 04 Types (numbers)
- **Spec rules:** [type.num.23](../spec/04-types.md), [expr.bit.3](../spec/05-expressions.md)
- **Extends:** [ADR 0194](0194-sized-numeric-types.md), [ADR 0465](0465-bit-operations-as-int-methods.md), [ADR 1070](1070-bit-operators.md)

## Context

Issue #2030, item 3 (Clove). `u64_le` gives a `u64`, but no sized integer had `bit_and`, `bit_or`, `bit_xor`,
`bit_not`, `shl` or `shr`, so word compares in a match finder used `i64_le` instead, and keeping a byte unsigned took
a shift and a mask of 255 on each side. type.num.14 already says a sized integer has the methods of `int`.

## Decision

Every sized integer (`i8` to `i32`, `u8` to `u64`) has the six bit methods, computed in the type's width, and so the
operators of expr.bit.3, which are those methods:

- `bit_and`, `bit_or`, `bit_xor` take the same type; `bit_not` flips the bits of the width.
- `shl(n)` and `shr(n)` take an `int` count that must be in `0..width`, else they trap as `expr.bit.2` does, with the
  width in the message. `shl` drops the bits that leave the width (as `wrapping_mul` by a power of two would). `shr`
  is logical on an unsigned type and arithmetic on a signed one, which is what the value means in its type.
- Nothing else traps.

Lowering (`compiler/mir/lower_sizedbits.ail`): a sized value lives sign- or zero-extended in a 64-bit register, so
and, or and xor are one instruction, `bit_not` an xor with the width's mask on a narrow unsigned type, and a shift is
the 64-bit shift plus the width wrap of `wrapping_*`. A logical `u64` shift is built from the arithmetic one (low 63
bits shifted, the top bit placed apart), with no new MIR instruction.

## Rejected alternatives

- `u64` only, as the issue asked: one more exception to learn, against type.num.14, which promises the sized integers
  the methods of `int`.
- An arithmetic `shr` on unsigned types (the 64-bit `int` behaviour): `x.shr(1)` of a `u64` above 2^63 would give a
  value no `u64` shift gives in any language and break the reason for the type.
- A count of the receiver's type: a count is not a value of the type (`x.shl(3)` on a `u8` and on a `u64` count the
  same way); an `int` matches `int.shl` and keeps one rule for the range.
- A new `ushr` MIR instruction for `u64`: touches the shared `mir.ail` and both code generators for a rare form; the
  arithmetic form costs four extra instructions, and a constant count folds.
