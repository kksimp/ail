# 1439. In-place stores on a `List[u8]`: `xs.set_u16_le(at, v)` and its kin

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); no syntax change, only new methods named after
  the reads and pushes of `type.bytes.15` and `type.bytes.17` (issue #2021)
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.53](../spec/04-types.md)
- **Relates to:** [ADR 1215](1215-bytes-binary-reads-and-pushes.md), [ADR 1382](1382-list-u8-reads-and-common-prefix.md)

## Context

A context-mixing mixer (Clove's max mode on `std.lane` `I16x16`) writes its per-bit inputs, 19 numbers within ±2047, into a
`List[u8]` as little-endian 16-bit numbers so that `I16x16.load_u8` can load them. A `List[u8]` could be read as a 16-bit
number in place (`type.bytes.15`) and appended to with `push_u16_le`, but not written in place, so each input was two byte
stores plus a mask and a shift: 8 instructions, about 126 instructions per coded bit, 7% of the mode's total.

## Decision

`xs.set_KIND_ORDER(at, v)` on a `mut List[u8]`, for every kind and order of the pushes (`u8`, `i8`, and `u16`, `i16`, `u32`,
`i32`, `u64`, `i64`, `f32`, `f64`, `f16` with `_le` and `_be`): the store the push does, at `at`, after the bounds test of the
read of the same name. The value has the push's type and range check. The list never grows. It lowers to one store (a
byte swap first for `_be`), in `compiler/mir/lower_bytesint.ail`, sharing the store and the range check with the pushes.

## Rejected alternatives

- **A lowering for `I16x16.load_ints(xs List[int], at)`** (option 2 of the issue): a separate feature in `std.lane`, with a
  saturation question the issue itself leaves open. It does not help code that already holds a `List[u8]`.
- **`v.to_u8()` without the mask, a wrapping conversion** (option 3): saves one instruction of eight and adds a conversion
  whose name has to be explained next to the checked ones.
- **`xs[at..at + 2] = ...` slice assignment:** a syntax change.
- **`set_bf16_le`:** there is no push for it either (`type.bytes.20`).
