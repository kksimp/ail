# 1403. Vector forms of the mixer lane operations

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); kksimp/ail#1816 (Clove's mixers), the follow-up named in [ADR 1387](1387-std-platform-batch-list-moves-bigint-bits-web-line-breaks-mixer-lanes.md)
- **Topic:** std.lane
- **Spec rules:** [std.lane.14](../spec/std-lane.md), [std.lane.15](../spec/std-lane.md), [std.lane.16](../spec/std-lane.md) (amended: lowered, no new rule)
- **Relates to:** [ADR 1332](1332-std-lane-byte-lanes.md), [ADR 1387](1387-std-platform-batch-list-moves-bigint-bits-web-line-breaks-mixer-lanes.md)

## Context

ADR 1387 added the mixer operations as AIL definitions, correct but slow: a mixer step through the definitions costs about as much as the
scalar code it replaces. Clove's three mixers need one instruction each.

## Decision

- One new MIR op, `lalu a, b` (`imm` 1 and 2: subtract 16-bit and 32-bit lanes, 3: subtract 16-bit lanes with signed saturation, 4 and 5:
  low 16 and 32 bits of each product, 6: high 16 bits of each signed 16-bit product), lowered from `wrapping_sub`, `sat_sub` (`I16x16`),
  `wrapping_mul` and `mulhi`. x86-64: `vpsubw`, `vpsubd`, `vpsubsw`, `vpmullw`, `vpmulld`, `vpmulhw`. ARM64 (a 32-byte value is two halves):
  `sub`, `sqsub`, `mul`, and `smull`/`smull2` then `uzp2` for the high halves (two spare registers saved around it).
- `I16x16.load_u8(xs, at)` and `v.store_u8(mut xs, at)` on a `List[u8]` are one `lload` or `lstore` of the list's data after two compares
  (`0 <= at <= len - 32`); a failure calls `rt.lane_list_trap`, which prints the `std.lane.14` trap. x86-64 had no `lstore`: added.
  `forward.ail` forgets what it knows of elements and raw memory at an `lstore`.
- Every result is the bits of the AIL body (the `lane_mixer` test and `lane_list_ops` against the compiler without the forms, on both targets).

## Not lowered

- `mulhrs`: `sqrdmulh` saturates `-32768 * -32768` to 32767 where `vpmulhrsw` and the definition give -32768; the two targets would differ.
- `load_ints` and `store_ints` (eight-byte numbers narrowed to lanes: no single instruction), `I32x8.sat_sub` (no saturating 32-bit subtract in AVX2).

## Rejected alternatives

- One MIR op per instruction: six more touchpoints in the splitter, the fuser and both generators for no gain over one op with a code.
- Calling an `rt` function for the store: removes the instruction count the issue asks for.
