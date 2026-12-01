# 1426. Native: byte dot loops run as one `rt.bytes_dot` call

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #1632 item 1 from the ail-llm
  side, runtime speed only, no syntax change, no change to any result or trap
- **Topic:** 25 — Optimization strategy
- **Spec rules:** [native.vec.9](../spec/23-native.md)
- **Extends:** [ADR 0845](0845-vectorization-order-and-idioms.md), [ADR 1324](1324-bytes-integer-dot.md)

## Context

`s += a.u8(i) * b.i8(i)` over two `bytes` ran at 0.62 ns per element: no byte reads, `*` or carried sum in the
lanes of native.vec.6. The std kernel `a.dot_u8i8(b)` does the same sum at 0.08 ns, but only when the program
calls it by name.

## Decision

1. After bounds-check versioning (native.bce.1) a counted loop from 0 whose body only reads byte `i` of two
   `bytes` as `u8` or `i8`, multiplies the two, and adds to a carried `int` sum is replaced, behind guards, by
   one `rt.bytes_dot` call (the kernel of type.bytes.19). `u8*i8` and `i8*i8` take it; `u8*u8` does not.
2. The sum is exact, so any order gives the scalar value. The trap must stay (expr.arith.1): each product is
   within 2^15, so with 32 <= n <= 2^40 every partial sum stays within 2^55 of the start value, and a start
   value within +-2^62 can neither overflow on the way nor at the end. When a guard fails the original loop runs
   and traps where it always did.
3. Two more forms take the same guards: `u8` times `u8` and a plain sum of `u8` reads. They call `rt.bytes_dot_u8u8`
   and `rt.bytes_sum_u8` (compiler/rt/native/bsum.ail), whose blocks of 32 are two small kernels, `rt.vec_dot_u8u8`
   (zero-extend, `vpmaddwd`; `ushll` and `umlal` on ARM64) and `rt.vec_sum_u8` (`vpsadbw`; `uaddlp` and `uadalp`),
   in compiler/x64/kernels_bsum.ail and compiler/a64/kernels_bsum.ail. A `u8` sum has no bound problem at all.
4. The pass is `compiler/mir/vecbdot.ail`, one call in `inline.ail`; `rt.bytes_dot` is now a runtime root.
   `AIL_OPT_OFF=vbdot` keeps the loop. A taken loop jumps into its own header with the counter at the bound, so the
   loop's exit edge gives every use after it the final values.

## Rejected alternatives

- **Byte reads and `*` in the lanes of native.vec.6.** The general form (widening loads, narrow multiplies,
  lane widths from ranges) needs new vector operations in both back ends; left for a later PR. This idiom
  covers the dot products that matter to ail-llm now and shares the kernel's assembled loops.
- **A pass over `List[int]` sums with masks.** Needs the same range reasoning; later.

## Result

x86-64 cloud container, 1 M bytes, 100 calls on slices (`/tmp` micro): 51-75 ms with `AIL_OPT_OFF=vbdot`,
17 ms with the pass, setup included. Test `tests/native/run/vec_bdot.ail` compares against a list reference for
n from 0 to 4099 and checks the start-value guard.
