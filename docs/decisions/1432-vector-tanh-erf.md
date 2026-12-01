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
