# 1674. Lane shifts by a variable count, `mulhrs`, narrows, permutes and casts

- **Status:** Accepted (experimental)
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** std.lane
- **Spec rules:** [std.lane.4, std.lane.15, std.lane.16, std.lane.20, std.lane.21](../spec/std-lane.md)
- **Relates to:** [ADR 1332](1332-std-lane-byte-lanes.md), [ADR 1403](1403-lane-mixer-vector-forms.md), [ADR 1490](1490-lane-min-max-abs-i32-lists.md)

## Context

The H.264 encoder (kksimp/ail#2862) met three gaps. A shift whose count was not a literal, even one picked once per block, ran the
list-based AIL body with nothing said at build time. `mulhrs` did too, though `mulhi` was one instruction. And two vectors of 16-bit lanes
could not be narrowed to bytes, a word could not cross the 16-byte halves, and a vector could not be read as another lane type without a
store and a load through a `List[u8]`.

## Decision

- **Shifts by any count.** The count is tested against 0 and the lane width, then one shift by a register: x86-64 `vpsllw`, `vpsrlw`,
  `vpsraw` and the `d` and `q` forms with the count in an xmm register, ARM64 `ushl` or `sshl` by a splat of the count (negated for a right
  shift). An 8-bit lane is a 16-bit shift and a mask made from the count, as for a literal. A count that becomes a constant after inlining
  is the immediate form.
- **A count out of range traps on every target**, as the `requires` of the body always said. x86-64 gives 0 or the sign for such a
  count and ARM64 uses its low signed byte, so any answer but a trap would differ or cost more instructions than the test. The trap
  message prints the receiver, so the cold block builds a new object for it and the vector stays in its register on the hot path.
- **`mulhrs`** is `vpmulhrsw`; on ARM64 `smull` and `smull2`, then `rshrn` and `rshrn2` by 15.
- **Narrows** `narrow_u8`, `narrow_i8` (`I16x16`) and `narrow_i16` (`I32x8`) saturate and keep the lanes in order: the receiver's, then
  the argument's. They undo `widen`.
- **Moves** `permute64(p0, p1, p2, p3)` and `pick128(b, lo, hi)`, on `U8x32` as the bitwise operations are. They are vector code for literal
  numbers, which is every use known.
- **Casts** `as_u8x32`, `as_i8x32`, `as_i16x16`, `as_i32x8`. Each body copies the four words, so inlining and `lanefuse.ail` already remove
  it; the compiler has no code for them. `as_` marks that bits are kept, where `widen` and `narrow` keep numbers.
- Lowering is in `compiler/mir/lower_lane_move.ail`, code generation in `gen_lane_move.ail` of each target. The new MIR ops are `lnarrow`,
  `lperm` and `lhalf`; on ARM64 `lhalf` is only a renaming of halves.

## Rejected alternatives

- **The order of `vpackuswb`** (the halves of the two operands interleaved): saves one `vpermq` on x86-64, but the result would be a
  surprise to read, and ARM64 would pay to imitate it.
- **`sqrdmulh` for `mulhrs`:** one instruction, but -32768 by -32768 gives 32767 there and -32768 by the definition.
- **Masking the count** (`n % width`), as scalar CPU shifts do: it hides a mistake, and changes what the body does today.
- **A shift by a vector of counts** (`vpsllvd`): AVX2 has none for 16-bit lanes, and nobody has asked for it.
- **A build-time warning for a lane operation that is not vector code:** `ail explain --lanes` (std.lane.13) reports it; with the shifts
  lowered, the forms left are named in std.lane.16 and std.lane.20.
