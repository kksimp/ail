# 1381. The LZ match copy inside a `List[u8]`

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 04 Types (bytes)
- **Spec rules:** [type.bytes.45](../spec/04-types.md)

## Context

Issue #1736. Every LZ decoder copies a match from earlier in its own output, where the ranges may overlap and the
overlap must repeat the pattern. Written as `for i in 0..n: xs[o + i] = xs[at + i]` it is a byte loop with two bounds
checks a byte; an LZ decoder spends a fifth of its time there.

## Decision

`xs.copy_forward(from, to, n)` on a `mut` `List[u8]`: byte `to + i` takes byte `from + i` for `i` from 0 up, exactly the
loop above. The ranges are tested once and the call traps before writing when either is outside the list. The runtime
(`rt/native/bytelist.ail`) copies 8-byte words whenever the 8 source bytes are final: non-overlapping ranges go to
`copy_bytes`; a destination below its source, or at least 8 above it, copies words at that distance; a distance `d`
under 8 first lays down `d * ceil(8 / d)` bytes one at a time, then copies words at that multiple of `d`, which the
pattern makes equal.

Measured on Linux x86-64 (cloud container), 200 passes filling a 1 MB list with matches at distances 1 to 4,096:
lengths 4 to 67, 0.122 s for the loop and 0.083 s for `copy_forward`; lengths 4 to 259, 0.083 s and 0.029 s (both
times include building and hashing the list).

## Rejected alternatives

- The name `copy_within`: Rust's `copy_within` and JavaScript's `copyWithin` are `memmove`, where an overlap does not
  repeat. A reader who knows either would predict the wrong bytes, and that costs AI understanding (criterion 1).
  `copy_forward` names the order that defines the result.
- Recognising the loop in the optimizer: it helps only the exact shape, and the reader cannot see whether it fired.
  It can still come later; the method gives the same bytes.
- Every list element type: the issue and its users are byte buffers; lists of other numbers can follow with the same
  rule if a user needs them.
- Inline MIR for short matches: the call costs a few nanoseconds against 0.6 ns a byte saved; not worth the code in
  `lower.ail` until a profile shows the call.
