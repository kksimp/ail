# 1483. Field lists before the bounds guards; stepped `bytes` reads in the guard

- **Status:** Accepted
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 23 Native code generation
- **Spec rules:** [native.bce.20, native.bce.21](../spec/23-native.md)
- **Amends:** [ADR 1320](1320-struct-field-list-loads-hoisted.md), [ADR 1330](1330-vector-exp-and-vector-registers.md) (its native.bce.21 part)

## Context

Issue #1598, items 3 and 4 (ail-llm's quantized row kernel). The status sweep on main d44f1b5c found item 3 done for
lists passed as parameters (`pk[c + k]` with `c += 8` is versioned, native.bce.19) but three gaps left:

- A list field of a struct parameter (`m.pk[c]`) kept every bounds test: its field load moved out of the loop
  (ADR 1320) only after the bounds pass had run, so the pass saw a list defined inside the loop.
- A binary read of `bytes` at a second loop-carried value (`d.i64_le(at)` with `at += 8`, the kernel's own shape)
  kept its two range tests on every pass: native.bce.21 knew the counter, a fixed value, a constant and `a + i` only.
- A field load did not move out of a loop with such a read: `load64` and `pload32` counted as writes in the passes
  that move loads (licm.ail, hoist.ail) and in load forwarding.

## Decision

- The field loads a loop repeats move out (licm.ail) before the bounds pass too, so a field's list is fixed for the
  guards like a parameter.
- native.bce.21 accepts a read at a loop-carried value that grows by a constant, as native.bce.19 does for `xs[m + k]`:
  the guard tests `0 <= m0` and `m0 + S * (passes - 1) + w <= len` once.
- The read primitives (`load8`, `load64`, `loadf`, `loadf32`, `pload8` to `pload64`) write nothing: they no longer stop
  a load from moving or make forwarding forget what it knew.

Callgrind on Linux x86-64 (cloud container), the #1598 reproducer (`row`, eight terms a word) and a four-term `rowm`
over `m.pk` and `m.d`, 450,000 words each: `row` 72 to 65 instructions a word, `rowm` 4 fewer a word.

## Rejected alternatives

- Moving the bounds pass after the header hoisting: hoisting rewrites `get` into `ldx`, which the bounds pass no
  longer recognises; moving only the field loads first keeps both passes as they are.
- A `bytes`-only stride form: the existing `ivstep` need already tests a strided index; the read only names its width
  as the offset.
