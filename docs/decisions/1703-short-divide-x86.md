# ADR 1703: x86-64 divides in 32 bits when the operands fit

- Status: Accepted
- Date: 2026-12-23
- Decided by: AI (delegated, ADR 0076)

## Context

On Intel cores before Ice Lake a 64-bit `idiv` is several times slower than a 32-bit `div`. On an i5-7500T the
interpreter benchmark (`tools/perfbench/big/vm.ail`, one `%` per trial division) ran in 1.666 s against clang's
1.325 s. clang with its 32-bit shortcut turned off took 1.646 s, so the divide was the whole gap.

## Decision

`int` `/` and `%` by a value not known at compile time use `div r32` when both operands are in 0 .. 2^32 - 1
(native.div.1). The test is `or` of the two, a shift and a branch. Where the value ranges (ADR 1063) prove both
operands in that range, there is no test. `AIL_OPT_OFF=div32` keeps the 64-bit `idiv`.

ARM64 is unchanged: clang has no such shortcut there, and the lockstep rule (ADR 0008) asks for the best code on
each target.

## Measured (i5-7500T, medians of 11)

| program | before | after |
|---|---|---|
| vm 700000 | 1.666 s | 1.427 s (gcc 1.628, clang 1.325) |
| `%` on operands above 2^32 | 1.027 s | 1.037 s |

A Xeon at 2.30 GHz with a fast 64-bit divide shows no difference on either.

## Rejected alternatives

- No shortcut: leaves 14% on the interpreter benchmark on common older cores.
- Choosing by CPU at run time: the test it would replace costs about as little as the choice.
