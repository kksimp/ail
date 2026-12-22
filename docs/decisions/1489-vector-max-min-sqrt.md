# 1489. `max`, `min` and `sqrt` of `float` in vector lanes

- **Status:** Accepted
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); lane L of the 2026-12-03 backlog
  (vectoriser gaps after #1628); not syntax
- **Topic:** 7 — Optimisation
- **Spec rules:** [native.vec.12](../spec/23-native.md)
- **Extends:** [ADR 1142](1142-element-wise-vector-loops-and-list-alias-classes.md),
  [ADR 1144](1144-four-element-vector-passes.md), [ADR 1330](1330-vector-exp-and-vector-registers.md)

## Context

An element-wise loop that called `max`, `min` or `sqrt` on a `float` stayed scalar: native.vec.4 took only
`+ - * /`, `mul_add`, sign operations and the math calls of native.vec.7 and native.vec.11. `max` and `min` are
calls (`rt.float_max` over `rt.float_cmp`), so `y[i] = x[i].max(0.0)` (a ReLU) and clamps cost a call per element;
`sqrt` (norms, `rsqrt` of RMSNorm-style code) ran one element at a time.

## Decision

- `compiler/mir/vecminmax.ail`: in a loop of native.vec.4, `a.max(b)` and `a.min(b)` with at least one operand
  computed in the body (the other may be loop-invariant or a constant) become two `vfcmp` that find the NaN lanes,
  one ordered `vfcmp`, and a select (`b ^ ((a ^ b) & mask)`). `max` takes `b` where `a < b` or where `b` is a NaN and
  `a` is not, else `a`; `min` takes `b` where `a > b` or where `a` is a NaN and `b` is not. These are exactly
  `float_max` and `float_min` over `float_cmp` (type.num.11: a NaN is the greatest value; of equal operands the
  receiver), so every lane is one operand bit for bit, signed zeros and NaN payloads included. No lane leaves the pass.
- `sqrt` becomes one new lane operation, `vsqrt`: `vsqrtpd` (xmm and ymm) on x86-64 and `fsqrt v.2d` on ARM64, the
  vector forms of the scalar instructions `sqrt` already uses, so each lane is the correctly rounded result and the
  same NaN.
- `AIL_OPT_OFF=vminmax` keeps such loops scalar.

Measured on the cloud x86-64 host (one core, 4,096 elements, 20,000 passes, same build with the knob as baseline):

| Loop | lanes | scalar |
|---|---|---|
| `y[i] = x[i].max(0.0)` | 0.24 to 0.39 ns/elem | 2.32 |
| `y[i] = lo.max(x[i]).min(hi)` | 0.43 to 0.56 | 4.03 |
| `y[i] = x[i].sqrt()` | 0.81 | 1.58 |

`tests/native/run/vmap_minmax.ail` checks every pair of twelve special values (zeros of both signs, infinities, three
NaN payloads, subnormals) and 1,001 random pairs against the scalar calls, for lengths 1 to 1,145.

## Rejected alternatives

- **`maxpd`/`minpd` and ARM64 `fmax`/`fmin`.** One instruction, but neither matches `cmp`: `maxpd` returns its second
  operand for a NaN in either and for equal zeros, and `fmax` propagates either NaN and orders `-0.0` below `0.0`. A
  fix-up costs the same compares as the select, so the select is used on both.
- **Inlining `float_max` into scalar code instead.** Helps the scalar loop (no call), but the loop stays one element a
  time; the lanes do both, and the scalar tail still calls the runtime function, whose bits the lanes match.
- **Leaving `sqrt` to an `rsqrt` estimate.** Faster, but not the scalar bits; the defined result comes first.

## Amendment, 2026-12-22 (kksimp/ail#2733)

A comprehension that called `max` or `min` twice kept its list length in memory: `pushes.ail` took any call but the math
functions of native.vec.7 as one that might read the list. `max` and `min` of two floats allocate nothing and read no
list, so they pass too, and `[y[i].max(0.0) * y[i].max(0.0) for i in ...]` runs on lanes as the index loop does.
