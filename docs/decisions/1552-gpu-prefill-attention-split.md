# 1552. A prefill batch's attention past position 2048 in the decode step's split shape (std.gpu.55)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-07
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.51](../spec/std-gpu.md), [std.gpu.55](../spec/std-gpu.md)
- **Relates to:** [ADR 1468](1468-gpu-float-batched-product.md), [ADR 1487](1487-gpu-tree-verification.md), [ADR 1491](1491-gpu-attention-split.md)
- **Amended by:** [ADR 1938](1938-gguf-on-metal-side-by-side.md)

## Context

A `Prefiller` with half-precision activations runs a batch's attention as one job, `attn_two_tok`: a threadgroup of 512 for
each token and head, its scores in a threadgroup array of 2048. Past position 2048 it fell back to the four jobs of
`Prefill32.attn`, with a scratch of `ntok * nh * (maxn + hd * nb)` floats. On the M2 (1.5B shape, 28 layers, batches of 64)
prompt speed was about 500 tokens a second up to 1024 tokens and 436 at 2048, then 163 at 2560, 105 at 3072 and 66 at 4000:
each token past 2048 cost 21 to 29 ms. A tree pass (`run_tree`) needs the one-job attention and trapped past 2048.

## Decision

- Past `ATTN_TWO_MAX` (2048, `pos0 + ntok` above it) the batch's attention is two jobs in the shape of the decode step's
  `STEP_ATTN3` (`attn_split_h`, ADR 1491), for every token and head of the batch: `attn_split_tok` runs `nc` threadgroups of
  256 a head, part `k` taking the positions `k, k + nc, ...` up to the token's own, each writing its largest score, the sum of
  its exponentials and its unnormalised sums into the scratch; `attn_merge_tok` (a threadgroup a token and head) rescales and
  adds the parts into the attention's output, f32 as `attn_two_tok`'s.
- `nc` is 16, as `STEP_ATTN3`, so a token's parts are those of `attn_split_h` at its position; where a part would hold more
  than its 256 positions (`pos0 + ntok` above 4096) `nc` is `ceil((pos0 + ntok) / 256)`. Any `maxn` takes the split; the
  parts, `ntok * nh * nc * (hd + 4)` floats, fit the scratch the four jobs had.
- `attn_split_tree_tok` is the same with a tree pass's masks (`attn_tree_tok`'s), so `tree_ok` no longer stops at 2048: it
  holds for half-precision activations, positions inside the caches, `hd / 4` at most 32 and dividing 512, and no model
  options.
- `attn_split_body` and `attn_merge_body` are shared with the decode step's kernels, which pass `AS_NC` as `nc`: their
  numbers do not move. Below 2048 a batch still runs `attn_two_tok`, so short prompts' numbers do not move either.

The numbers are those of `Decoder.step` within the float mode's error, as std.gpu.55 already says: past 2048 the step runs
the four jobs of the f32 attention, and the split sums in another order.

## Rejected alternatives

- **A flash-attention kernel (online softmax over tiles of keys, several queries a threadgroup)**: fewer reads of the keys
  for a batch, but a new shape of sums to check against the step, and more code; the split removes the cliff with the
  decode step's own kernel body. It stays an option if batches of 64 at long positions are still slower than wanted.
- **A larger `sc` array in `attn_two_tok`**: 4096 floats of threadgroup memory a threadgroup of 512 halves the threadgroups
  a core holds, and only moves the limit; 12 threadgroups a token still walk every position.
- **Contiguous chunks of positions a part**: the decode step's every-`nc`th assignment keeps the parts of `attn_split_h`, and
  every part has work for every token of the batch.
- **The split from position 640, as the step**: it would move the numbers of short prompts; the measured cliff is past 2048.

## Not changed

`Decoder.step` past position 2048 still runs the four jobs (`STEP_ATTN1` stops there); a model with options (std.gpu.62)
keeps `attn_opt_jobs`.
