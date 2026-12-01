# 1430. Native: packed 4-bit dot loops run as one `dot_u4i8` kernel call

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #1632 item 1 from the ail-llm
  side, runtime speed only, no syntax change, no change to any result or trap
- **Topic:** 25 — Optimization strategy
- **Spec rules:** [native.vec.10](../spec/23-native.md)
- **Extends:** [ADR 1426](1426-byte-dot-loops.md), [ADR 1326](1326-bytes-packed-nibble-dot.md)

## Context

A format written as a loop (`s += (b & 15) * x.i8(k) + (b >> 4) * x.i8(h + k)`, the low and high nibble of a
packed byte against two runs of `i8` activations) ran at scalar speed, though the kernel behind
`w.dot_u4i8(x)` does it. The kernel's second run may start at any distance `h`.

## Decision

The pass of ADR 1426 also takes that loop: bytes `b` of `w` read as `u8`, the low nibble times the `i8` byte of
`x` at the counter, the high nibble times the `i8` byte of `x` at the counter plus a loop-invariant `h`, the two
products added to a carried `int` sum. It calls `rt.bytes_dot4h(w, 0, x, 0, n, h)` (compiler/rt/native/bsum.ail),
which gives whole sixteens to `dot_u4i8_k` in runs of at most 2^20. The bounds checks of the loop were removed by
versioning (native.bce.1), so the reads are in range. A term is under 3,840, so the guards of ADR 1426 (count
from 32 to 2^40, start within 2^62 of 0) keep every partial sum in range and the trap where it was.

## Rejected alternatives

- **The nibbles in lanes of native.vec.6.** Needs loop-carried vector sums; planned separately.
- **Only `h = n`.** `bytes_dot4` is that case; a general `h` costs nothing in the kernel.

## Result

See the PR for the x86-64 timing. Test `tests/native/run/vec_nibble.ail` compares against a list reference for n
from 0 to 4099 and four `h`, with the pass on and off.
