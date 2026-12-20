# 1432. `tanh` and `erf` in vector lanes

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); asked for on #1632 (the later comment:
  tanh, erf, sigmoid in lanes); not syntax
- **Topic:** 7 — Optimisation
- **Spec rules:** [native.vec.11](../spec/23-native.md)
- **Extends:** [ADR 1330](1330-vector-exp-and-vector-registers.md), [ADR 1431](1431-float-tanh-erf.md)

## Context

GELU (`erf`) and soft caps (`tanh`) sit in the loops of a model's forward pass. With the scalar call in the body the
loop stayed scalar. `exp` already runs in lanes with the scalar function's bits (ADR 1330).

## Decision

1. compiler/mir/vecmath.ail expands `rt.float_tanh` and `rt.float_erf` calls in a native.vec.4 body to lane
   operations, the operations of the scalar functions in the same order, every branch computed and picked by a mask
   (the `exp` machinery of vecexp.ail: `vfcmp`, `vround`, `vshl`, integer lane add and subtract, select as
   `b ^ ((a ^ b) & mask)`). The comparisons on the high word that fdlibm makes become comparisons with the double of
   that high word and a zero low word.
2. `tanh` saturates at `|x| > 19.5`, where the scalar result is exactly 1; only a NaN lane leaves the vector loops,
   with the same mask and fallback as `exp`. `erf` computes the two `exp` for the lanes of 1.25 <= `|x|` < 6, whose
   arguments are in range.
3. `AIL_OPT_OFF=vexp` covers both. No syntax change.
4. Test: tests/native/run/vmap_tanh_erf.ail compares the loop forms with the scalar functions bit for bit (including
   the sign of zero) over random arguments in every branch, the branch boundaries, infinities and NaN, at lengths
   from 1 to 4003; run on x86-64 and on ARM64 (qemu).

5. **ARM64 stays scalar for these two** (measured on the Mac, 4096 elements x 3000 passes: `tanh` 145 ms in lanes
   against 137 scalar, `erf` 242 against 149). A loop whose body calls `tanh` or `erf` enters its vector loops only
   when `target() % 3 == 0` (the two x86-64 targets); the entry test is a constant of the backend. `exp` is not
   affected.

## Rejected alternatives

- **A new kernel per function.** The lane expansion composes with other lane operations in the same loop (GELU is
  one expression); a kernel does not.
- **A polynomial approximation of our own.** The bits would differ from the scalar function.
- **Leaving NaN lanes to compute.** The scalar functions return the argument, but a NaN is rare and the fallback
  already exists.

## Consequences

Measured on x86-64 (AVX2, two lanes), 4096 elements, cloud container: `tanh` 127-147 ms against 182-186 ms scalar,
`erf` 212-218 ms against 233-259 ms (3000 passes). The gain is modest because every branch of the scalar function is
computed in every lane and the divides do not shrink; four lanes and fewer divides are the next lever.

## Amendment (2026-12-20, provisional: number from the integrator): `erf` stays scalar

Measured on the cloud x86-64 container (Vec4 lanes, one thread, 8M numbers a pass): the lanes of `erf` took 12.5-14.5 ns a
number against 12.0-12.1 ns for the scalar call on arguments spread over [-2.8, 2.8], and 14.6-15.1 ns against 4.8-6.2 ns on GELU-sized
arguments (|x| < 1.13), where the scalar function takes its cheap first ranges. The lanes compute all four ranges with
seven divides (three quotients, `1 / x^2`, `r / x` and one in each `exp`); one division for the three quotients made no
measurable difference. Ail-LLM's Demucs port (GELU over the transformer's activations, 4 threads, 20 s song) ran
12.4-12.6 s with `erf` scalar against 12.9-13.1 s with it in lanes, the stems bit-identical. So compiler/mir/vecmap.ail
no longer takes `rt.float_erf`, and vecmath.ail's `erf` expansion is removed; `tanh` and `ln` keep their lanes.
Rejected: a branch in the vector body that skips the ranges no lane needs (the lane pass is one block); measured
first with only the two cheap ranges in lanes, 6.6 ns against the scalar 4.8 ns, so it would not pay either.
