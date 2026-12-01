# 1431. `x.tanh()` and `x.erf()` on `float`

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); asked for on #1632 from the ail-llm side
  (soft caps, GELU), a non-syntax std API addition, experimental
- **Topic:** 21 — Standard library
- **Spec rules:** [type.num.21](../spec/04-types.md)
- **Extends:** [ADR 0592](0592-std-math-float-methods.md)

## Context

`tanh` existed only inside the tensor activations (`rt.float_tanh`) and `erf` not at all, so a model that needs GELU
or a logit soft cap wrote them with `exp` and no vector form could give their bits. Both are fdlibm functions the
runtime already has the pieces of.

## Decision

1. `x.tanh()` is `rt.float_tanh` (fdlibm s_tanh.c over the existing `expm1`), `x.erf()` is a new `rt.float_erf` (fdlibm
   s_erf.c over `float_exp`, branches on the high word as the C code has them), both in compiler/rt/native/math.ail;
   NOTICE names `s_erf.c` beside the other fdlibm files.
2. The two names join the float math methods of the checker, the hints and the lowering (type.num.21). No syntax.
3. Tests compare with Python's libm to 12 decimals at 23 arguments over every branch of both functions
   (tests/native/run/math_tanh_erf.ail); the golden is Python's output, not the new code's.

## Rejected alternatives

- **`erfc`, `sigmoid`, `softplus`.** `erfc` has no use named yet; `1.0 / (1.0 + (-x).exp())` is the sigmoid and
  already runs in lanes (native.vec.7).
- **A table or minimax approximation of our own.** Bits would differ from the C library on every target for no gain.

## Consequences

Lane forms (native.vec) follow in a separate PR so that a vectorised loop gives the scalar function's bits.
