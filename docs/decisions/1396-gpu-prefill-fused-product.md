# 1396. A fused product and fold for batched prefill: tried and dropped

- **Status:** Rejected
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** GPU
- **Extends:** [ADR 1370](1370-gpu-prefill.md), [ADR 1371](1371-gpu-fused-fold-kernels.md)

## Context

The Mac run of the batched prefill (ADR 1370, 1 digit, 28 layers, 128 tokens) spent 944 ms in `u4i8` and 545 ms in `fold_tok_f32` of 1505 ms. The fold reads every integer sum back, so it is bound by memory; ADR 1371's fused product removes that traffic for decode.

## What was tried

A kernel that formed each term from the integer sums in registers (one threadgroup of 32 threads a row and a block of 16 tokens, the weights held in registers, one pass for the three digit planes), bit-equal to `u4i8` then `fold_tok_f32` in the plan replay. On the M2, 28 layers, 128 tokens: the sums form ran 86 tok/s (1 digit) and 38 tok/s (3 digits); the fused kernel 24 to 30 tok/s and 7 to 8 tok/s, 3 to 5 times slower, also after the weights were kept in registers.

## Decision

Drop it. The sums form stays the only form. The product of the batch is compute-bound in `u4i8` (about 200 GMAC/s), where the fused kernel's thread a group walks the activations with a stride of the batch width and loses what the sums traffic costs.

## Rejected alternatives

- Keep it as an opt-in: slower at every size and one more kernel to keep bit-equal.
- A larger fused kernel with matrix units: a separate design, taken up with the speed of `u4i8` itself.

## Consequences

The one-digit term of `fold_tok_f32` is now mode 1 of the fold (`s * (sx * v + 0) + b * xs`), as the decode token's CPU reference has it since ADR 1369's layer work; this was a drift found while testing the kernel. Rule number std.gpu.42 is not used.
