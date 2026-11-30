# 1380. Bit counts on integers

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 04 Types (numbers)
- **Spec rules:** [type.num.17](../spec/04-types.md)
- **Extends:** [ADR 1227](1227-int-and-float-math-helpers.md)

## Context

Issue #1735. Programs wrote bit length, trailing-zero and popcount loops or tables by hand. LZ match extension (XOR
two words, count the trailing zero bytes), entropy-coder normalisation and log2 price tables all need them, and a
loop is a dozen or more dependent steps where both targets have one instruction.

## Decision

`x.leading_zeros()`, `x.trailing_zeros()` and `x.count_ones()` on `int` and every sized integer. Each returns an `int`,
counts in the width of the receiver's type (a negative value counts its two's complement bits), gives the width for 0
and never traps. They lower in `mir/lower_bits.ail` (ADR 0823) to one prim each: `clz64`, `ctz64`, `popcnt64`.
x86-64 emits `lzcnt`, `tzcnt` and `popcnt` (all in x86-64-v3, ADR 0005); arm64 emits `clz`, `rbit` then `clz`, and
`cnt` plus `addv` on a vector register, since ARMv8.2-A has no scalar popcount (ADR 0006). A narrow value is masked
to its width first (a signed one lives sign-extended); `trailing_zeros` sets the bit above the width so 0 gives the
width.

Measured on Linux x86-64 (cloud container), a dependent chain of 10^8 bit lengths of 20-bit values: the shift loop
0.87 s, `64 - x.leading_zeros()` 0.27 s.

## Rejected alternatives

- Names `clz`/`ctz`/`popcount`: the issue's and Rust's longer names read without a glossary, and `count_ones` says
  what it counts. Token cost is a tie on representative code (rare constructs).
- Returning the type of the receiver: the count is an index or shift amount, used as an `int`.
- Undefined or trapping at 0: the width is what the instructions give on both targets and what the match-length use
  needs (equal words give 64 / 8 = 8 bytes).
- A runtime call (as `log2` does): the call costs more than the instruction it wraps.
