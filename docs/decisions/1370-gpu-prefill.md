# 1370. Prefill on the GPU: a batch of prompt tokens through the f32 profile, bit-equal to decoding them one at a time

- **Status:** Accepted (slice 1)
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** GPU
- **Spec rules:** std.gpu.27 to std.gpu.36 ([std-gpu.md](../spec/std-gpu.md))
- **Extends:** [ADR 1369](1369-gpu-f32-profile.md), [ADR 1353](1353-gpu-layer-check.md), [ADR 1349](1349-gpu-integer-kernels.md)

## Context

ADR 1369 runs one decode token as one command buffer. A prompt of a few hundred tokens costs that many tokens, each reading
every weight again, and decode is bound by the weights' memory traffic. The integer kernel with several token lanes reads a
row's weights once for all of them (the 151,936-row head reached 232 GMAC/s at 8 tokens on the M2, against 98 for the plain
kernel), so a batch is the way to prefill speed.

## Decision

**Plain batching.** Token `t` of a batch of `ntok` tokens at positions `pos0 ..` gets exactly the numbers of the decode token
at position `pos0 + t`: every kernel of the decode step gains a token dimension in its grid and offsets and changes no
operation (`tools/gpu/msl/prefill32.h`, std.gpu.27 to std.gpu.36: RMSNorm, packing, fold, RoPE, cache append, the four
attention passes, SwiGLU). The residuals add over `ntok * dim` numbers unchanged. So

- the CPU reference is the decode token (`tlayer_cpu`) run token by token with the cache growing, and the check is the
  existing one, vector for vector;
- a cache prefill fills equals the one decoding fills, bit for bit, so prefill and decode can be mixed freely (a long prompt
  in chunks, a restarted session, speculative runs).

**Products.** A batch's activations are packed with the lanes of `ntok` tokens, plane-major (lane `plane * ntok + t`,
`tw = planes * ntok`), and run through the integer kernel of std.gpu.9 as it is (the fast rows kernel takes any `tw`); the
fold (std.gpu.29) reads the planes `ntok` apart and writes the output token-major, with the bias added after the sum as
the decode step adds it. `planes` is 3 (exact digits, `pack_planes_f32`) or 1 (8-bit digits, the scale the largest magnitude
over 127, the layer lane's `planes` 1 of std.gpu.21): both are supported and checked, and the 1-digit form reads a third of
the activation traffic and does a third of the multiplies.

**Attention.** Token `t` attends positions `0 .. pos0 + t`, its own key included, so the batch's keys and values go into the
cache before the attention passes. The four passes take `maxn = pos0 + ntok` for the grid and the scratch stride and
mask by each token's length, so a token's scores, softmax, blocks and sums are those of the one-token kernels with
`n = pos0 + t + 1` (the same block count and order), only addressed by `(token, head)`.

**The last token only.** Prefill needs the logits of the last prompt token: the final RMSNorm, the packing and the output
product run for that token (`base` and `tok0` select it), then `argmax`.

**Checks.** `tools/gpu/layer/layer.ail` builds a prefill plan (`make_prefill`) from made-up weights with the CPU's vectors as
expectations (every layer's output for every token, the logits of the last token, its argmax). The cloud replays the plan as
C++ (`tools/gpu/layer/replay.cpp`, `tools/gpu/layer/run.sh`): 14 small shapes (a batch of 1, an empty cache, a cache and
a batch that do not fill a block of 16 or of 4 positions, head size 20, groups of 16, both digit forms) and one model-sized
layer with both forms, no difference; changing the causal length in the attention kernel makes them differ. On a Mac,
`layer.ail check` runs the same plans on Metal and `layer.ail prefill` times a model-sized one.

## Rejected alternatives

- **A fused prefill kernel set with its own numerics (tiled attention, a different sum order):** would not equal the decode
  step, so the cache and the logits would differ from decoding, and the samebits check would have no reference.
- **Batching only the products:** the per-token dispatches of the other ops would then dominate; the token dimension is a
  few lines in each kernel.
- **The zero fourth plane of the decode layout (`tw = 4 * ntok`):** a quarter of the lanes read and multiplied for nothing.
- **Attention with a ragged grid built per token:** more dispatches; a grid sized for `maxn` with masked threads is one
  dispatch a pass, and the wasted threads (up to half, for a triangle) exit at once.

## Consequences

Not done: Mac timings (the job is `tools/gpu/layer/run.sh prefill`), the choice of batch size and chunking in ail-llm, a
tiled attention for long prompts (the scores of a token still run in blocks of 4 positions), and the model-level accuracy check
of ADR 1369. The kernels are Metal-only for now; Vulkan has no f32 profile.

## Mac run 1 and what changed (2026-11-30)

The first Mac run passed every bit check (8 tokens, 2 layers, both digit forms) but a 128-token, 28-layer, 3-digit batch failed with
`std.gpu.3` (a 5.6 GB sums buffer): the head's 151,936 rows were sized for the whole batch though the head runs the last token only.
The shared sums buffer is now `max(biggest layer product * ntok, head rows * 1 token) * planes * 4`. `fold_tok_f32` is one thread a
(row, token) with the token as the fastest index (it was one 32-thread group a pair, mostly idle). The job script no longer stops at
the first failed case. At 3 digits the product work is three times a token's, so about 45 tokens/s is the ceiling of that form; the
1-digit form (scale from the maximum magnitude) runs the product once and is the fast path.
