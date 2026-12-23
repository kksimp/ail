# 1677. Model options of the GPU decoder and prefiller

- **Status:** Accepted
- **Date:** 2026-12-08 (std.gpu.62: 2026-12-07) (landed; recorded after the fact on 2026-12-22)
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** GPU
- **Spec rules:** std.gpu.62 to std.gpu.65 ([std-gpu.md](../spec/std-gpu.md))
- **Landed in:** #2371, #2467, #2472, #2475 (the last three in chain134, #2480)
- **Relates to:** [ADR 1552](1552-gpu-prefill-attention-split.md)

## Context

`std.gpu.token` ran only plain Llama-shaped models: RMSNorm before each part, SwiGLU, one residual scale, one window. Other
dense decoders fell back to the CPU in Ail-LLM.

## Decision

1. The differences are options of `TokenCfg` and `TokenLayer`, each with a default that is the plain model:
   - std.gpu.62: norms on each query and key head, GeGLU, norms after each part, an attention scale and soft cap, a
     sliding window with its own rotation frequencies, and a query width other than `dim`.
   - std.gpu.63: a residual scale, and layers with no norm before a part.
   - std.gpu.64: LayerNorm with biases, parallel blocks, and plain feed-forwards.
   - std.gpu.65: ALiBi, a slope for each query head.
2. `Decoder.plain()` says whether a model has none of them. A plain model keeps its plan unchanged. A model with any runs a
   plan of its own in `Decoder.step`, in the float modes with K-quant matrices only, and the generic attention in
   `Prefiller.run`.
3. The options' own kernels use no SIMD-group operations, so they also run where the matrix products cannot, and could
   be checked on a CPU Vulkan driver.

## Measured

std.gpu.62 on an M2, tokens a second, from the pull request: Qwen3-1.7B 58.4 (24.1 a step through the prefiller, CPU
15.6), gemma-2-2b-it 34.5 (18.1, CPU 14.6), with the tokens of the CPU path in 27 of 27 comparisons, and plain models as
fast as before. The pull requests for std.gpu.63 to 65 give no speeds: their kernels were checked against a
double-precision reference, and the whole-model tests (`std_gpu_token_res`, `std_gpu_token_ln`) were left to the hosts with
a GPU.

## Rejected alternatives

The pull requests record none. In particular they do not say why models with options are limited to the float modes and
K-quant matrices.

## Amendment (2026-12-22): mixture-of-experts feed-forwards

Decided by: AI (delegated, ADR 0076). `TokenLayer.moe` (std.gpu.62) runs a layer's experts on the device.

- One job picks the experts of each token from the router's logits, so a token stays one submission. Reading the logits back to
  pick on the CPU costs a round trip a layer.
- The products read the expert's index from that job's buffer and find its rows in the stacked matrix. Every expert is on the
  device; a model larger than its memory is not this path's (Ail-LLM splits those between device and CPU).
- The shared expert is the layer's `gu` and `down`, so it takes the tuned products and the options a dense layer has.
- A thread makes one number and dequantises 32 weights at a time, as gemmb.h does, in every format. The speed is not measured.
- Rejected: a batch sorted by expert, so an expert's weights are read once for all its tokens. It needs a job whose size the CPU
  does not know when it encodes; worth measuring once a device has shown the batch to be the slow part.
