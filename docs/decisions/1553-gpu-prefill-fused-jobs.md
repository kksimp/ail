# 1553. A prefill layer's residual add with the norm after it, and RoPE with the cache append, as one job each (std.gpu.51)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-07
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.51](../spec/std-gpu.md), [std.gpu.27](../spec/std-gpu.md), [std.gpu.30](../spec/std-gpu.md), [std.gpu.31](../spec/std-gpu.md)
- **Relates to:** [ADR 1370](1370-gpu-prefill.md), [ADR 1468](1468-gpu-float-batched-product.md), [ADR 1476](1476-gpu-small-prefill-batches.md)

## Context

With half-precision activations a 1024-token prompt on the M2 (1.5B shape: dim 1536, 28 layers, batches of 64) took 2140 ms
against 1447 ms for the reference MLX runner. `AIL_GPU_PREFILL_TIMING=1`, each kind timed alone and summed over 16 batches:
products 2405 ms (61%), attention 424 (11%), the rest 1128 (28%): add and RMSNorm 309 (56 dispatches a batch), RoPE and the
cache append 290 (56), RMSNorm 166, SwiGLU 167, the last add 145, head 46. Each of these is a small elementwise job whose cost
is mostly the dispatch and the barrier after it, and a layer ran two adds, two norms, RoPE and the append as six of them.

## Decision

- `add_rms_tok_f32` (tools/gpu/msl/prefill32f.h): `s = a + b`, then `rms_tok_f32` of `s` into `y`, one threadgroup of 64 a
  token. Each thread adds the numbers it then squares and later reads back only what it wrote, and the sum of squares, the
  tree (std.gpu.42) and the scale are `rms_tok_f32`'s lines, so `s` and `y` are the bits of `add_f32` then `rms_tok_f32`.
- The attention's residual add and `ln2` are one job. The add after `down` makes the next layer's `ln1` norm (the final norm
  after the last layer), so the next layer starts at its product. Where the stream products add the residual themselves
  (a batch of up to 4 tokens, ADR 1476) only the norm runs, as before.
- `rope_kv_tok_f32`: RoPE of the query and key heads in place, and a thread that rotates a key pair writes the two rotated
  keys as halves to the cache and the two values of the same index, which is what `kv_append_tok_f32` read from the rotated
  row. The rotated keys still go back into the row.
- A layer goes from six of these jobs to three, 84 dispatches fewer in a batch of 28 layers. The kernels are their own
  library (`layer.PREFUSE32_MSL`, fold32.h and prefill32f.h), compiled by the first pass that uses them.
- `AIL_GPU_PREFILL_FUSE=0` runs the separate jobs, for measuring the two in one build. tests/cases/std_gpu_token_fuse.ail
  compares the tokens, the last token's logits and a step after the batch (the caches) bit for bit, both ways, in the
  exact mode and with half-precision activations.

## Rejected alternatives

- **The residual add in the tiled product's output** (as the stream products do): it changes `GEMMF_MSL`, which another lane
  is changing, and the norm after the add still needs the whole row; the fused norm takes the add with no change there.
- **SwiGLU in the down product's load, or in the gate and up product's output**: the same product kernels; left for when
  that work lands. SwiGLU stays one job.
- **The squares in threadgroup memory**: fewer device writes, but a second form of the norm to keep equal; the row is in the
  cache either way and the dispatch was the cost.
- **Folding the next norm into the add only where nothing else follows**: the final norm is the same job with `lnf`, so
  every layer takes the fused add.

## Not changed

`Decoder.step`, the stream products, the attention jobs and the head; a model with options (std.gpu.62) takes the fused
jobs where its adds are plain adds.
