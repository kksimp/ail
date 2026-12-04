# 1490. Lane minimum, maximum and absolute value, and `List[i32]` lane loads

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the coordinator approved the work for the AV1 decoder (ail#1759)
- **Topic:** std.lane
- **Spec rules:** [std.lane.18](../spec/std-lane.md), [std.lane.19](../spec/std-lane.md)
- **Relates to:** [ADR 1332](1332-std-lane-byte-lanes.md), [ADR 1403](1403-lane-mixer-vector-forms.md), [ADR 1433](1433-avif-decoder-av1-intra.md)

## Context

The AV1 decoder's CDEF filter clamps every tap difference (`constrain`, AV1 7.15.2) and the result to the minimum and maximum of the
taps; the inverse transforms clamp to a bit range. Both are lane work, but `std.lane` had no lane minimum, maximum or absolute value,
and its only list loads were bytes (`load_u8`) or eight-byte numbers narrowed one by one (`load_ints`, not lowered). The constraint
itself is `clamp(d, -t, t)` with `t = max(0, s - (|d| >> k))`, so min, max and abs are all it needs.

## Decision

- `min`, `max` (two operands) and `abs` (one) on `I16x16` and `I32x8` (std.lane.18), as AIL bodies. The absolute value of the lowest
  number is itself, as `vpabsw`, `vpabsd` and NEON `abs` give it.
- `I32x8.load_i32(xs List[i32], at)` and `v.store_i32(mut xs List[i32], at)` (std.lane.19): eight elements, whose list layout is
  already four bytes each (ADR 1385), so a load is one 32-byte read; a range not wholly inside the list traps.
- Lowering in `compiler/mir/lower_lane_minmax.ail`: `lalu` with `imm` 7 to 12 (`abs` repeats its operand so the op keeps two); x86-64
  `vpminsw`, `vpmaxsw`, `vpminsd`, `vpmaxsd`, `vpabsw`, `vpabsd` (`compiler/x64/gen_lane_minmax.ail`); ARM64 `smin`, `smax`, `abs` on
  `.8h` and `.4s` per half (`compiler/a64/gen_lane_minmax.ail`). The loads reuse `lload` and `lstore` after the two compares of
  ADR 1403, the index scaled by four.
- Tested by `tests/cases/std_lane_minmax`: register and list-kept lane values (the bodies) against expected output computed in
  Python from the definitions.

## Rejected alternatives

- **A `List[i16]` element type for 16-bit loads:** the language has no `i16` element; `I32x8` rows of eight cover the decoder's
  8-wide blocks, and a 16-bit load can follow if a user needs one.
- **Lowering `load_ints`:** narrowing eight-byte numbers takes several instructions per lane on AVX2 (no `vpmovqd` before AVX-512)
  and gives no speed over a scalar loop.
- **A sign-copy operation (`vpsignw`):** NEON has no single instruction for it, and `constrain` needs only the clamp form.
