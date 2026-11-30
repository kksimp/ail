# 1396. A fused product and fold for batched prefill

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** GPU
- **Spec rules:** std.gpu.42 ([std-gpu.md](../spec/std-gpu.md))
- **Extends:** [ADR 1370](1370-gpu-prefill.md), [ADR 1371](1371-gpu-fused-fold-kernels.md)

## Context

The Mac run of the batched prefill (ADR 1370, 1 digit, 28 layers) spent 944 ms in `u4i8` and 545 ms in `fold_tok_f32` of 1505 ms for 128 tokens. The fold reads every integer sum back (about 24 GB for the model's weight blocks times 128 tokens), so it is bound by memory, as the decode fold was (ADR 1371).

## Decision

`prod_tok_u4i8_f32` forms the term of each (row, group, token) from the integer sums in registers and adds the terms in group order, as `fold_f32` does, one threadgroup of 32 threads a row and a block of 16 tokens, reading the activations `pack_tok_f32` writes (plane-major lanes). The bits equal `u4i8` then `fold_tok_f32`; the plan replay checks each batch shape in both forms. The sums-buffer path stays, selected by the plan, so the Mac run times both.

## Rejected alternatives

- Reuse `fold_u4i8` of ADR 1371 as it is: it makes one lane group of at most 16 lanes with the planes as separate buffers and a row-major output; the batch needs token-major output and any number of tokens.
- Faster `u4i8` first (matrix units): a larger design, left until the fold's traffic is gone.

## Consequences

The sums buffer is not allocated in the fused form. The compute of the integer product (about 200 GMAC/s) is then the ceiling; whether it beats the two-kernel form is for the Mac numbers to say.
