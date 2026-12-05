# 1498. `w.matmul_q(kind, m, x)`: a `Tensor[f32]` product that reads quantized weight rows

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); non-syntax, approved by the coordinator; kksimp/ail#2214 part 2
- **Topic:** 17 — Standard library
- **Spec rules:** std.tensor.28 (new)
- **Relates to:** [ADR 1399](1399-tensor-f32-from-bytes.md), [ADR 1328](1328-tensor-f32-matmul-register-blocked.md), [ADR 1346](1346-rows-fold-kernels.md) (the `rows_q4_k` family, type.bytes.30-33)

## Context

ail-llm multiplies quantized GGUF weights by an `f32` activation block. It either quantizes the activations to `i8` and
calls `rows_q4_k`, `rows_q6_k` or `rows_q8_0` (integer dots), or copies each weight block to `f32` and calls
`Tensor.matmul`. The second path makes an `f32` copy of the weights for every use (#1630 ask 4).

## Decision

`w.matmul_q(kind, m, x)` on `bytes`: `kind` is `"q4_k"`, `"q6_k"` or `"q8_0"`, `w` holds `m` rows in the existing GGUF byte
layouts (type.bytes.30, unchanged), `x` is a `k` by `n` `Tensor[f32]`; the result is an `m` by `n` `Tensor[f32]` whose element
`(i, j)` adds `dq(w(i, p)) * x(p, j)` in order of `p`, from zero, as unfused `f32` operations (std.tensor.7's order). `dq`
follows GGUF's reference with each operation rounded to `f32`. Traps use std.tensor.28's messages.

The runtime (`rt/native/tensor_q.ail`) dequantises one row at a time into a reused `k`-element buffer and hands it to
`vec_mm32b`, the register-blocked kernel of ADR 1328, so the sums are those of `a.matmul(b)` and the kernel's speed carries
over. The call runs on the calling thread; callers split the rows of `w`. The `rows_*` family stays the exact integer path.

## Rejected alternatives

- **A new weight tensor type (`Tensor[q4_k]`).** A new element type touches the checker, every tensor operation and the
  collector layout; `bytes` already is the storage ail-llm holds.
- **`Tensor.matmul` taking `bytes`.** An overload on the argument type hides a different dequantisation; a named method keeps local reasoning.
- **Changing `rows_*` to take `f32` activations.** They are specified as integer sums; ail-llm checks them against a reference.
- **Fused multiply-add.** It rounds differently per target (ADR 0008).
- **A view tensor over mapped bytes.** Rejected in ADR 1399.
- **Dequantising inside the kernel's register loop now.** A fused dequant-in-register kernel per format is an optimisation behind
  the same spec; it can replace the row buffer later without changing results.
- **Threading inside the call.** Unneeded for ail-llm, which already splits rows; a later change may add it without changing results.
