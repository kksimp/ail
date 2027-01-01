# 1913. `std.gpu.token`: caches that grow, and q and k rows in a GGUF file's order

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 21 — Standard library
- **Spec rules:** std.gpu.3, std.gpu.46, std.gpu.51 ([std-gpu](../spec/std-gpu.md))

## Context

Ail-LLM's 8B Q4_K_M model (32 layers, 32 heads of 128, 8 KV heads) owned 1,544 MB beside the mapped file, llama.cpp 268 MB
(kksimp/Ail-LLM issue 839). By the buffers' sizes, about: 537 MB of caches for 4,096 positions, whatever the text; 452 MB of q
and k (and v) matrices copied, because the file's rows turn in neighbouring pairs and the kernels turned halves; 302 MB of
attention scratch in `Prefiller`, sized for the four-job attention that such a model never takes.

## Decision

- `TokenCfg.pairs`: the rotation kernels (`rope_qkv_f32`, `rope_qkv_pf32`, `rope_tok_f32`) take the pairing in a constant they had (bit 1 of the
  bias flag, the sign of the stride), so callers that build these jobs themselves need no change. The
  scores are the same in either order, so nothing after the rotation changes.
- `Decoder.grow(maxn, keep)` and `Prefiller.grow(maxn, keep)` replace the caches one buffer at a time.
- `Buffer.discard()`: a prepared, uncommitted command buffer keeps its buffers alive on Metal, so a replaced cache would stay
  in memory; its pages are marked empty first.
- `Prefiller`'s scratch holds only the split attention's parts where `tree_ok`'s attentions take every batch: 17 MB at 4,096
  positions for the shape above.
- `Prefiller.widen(nmax)`: the activations' buffers (170 MB for batches of 512 on the shape above) are made for the prompts that
  come, not for the longest batch.
- `Decoder.only(ls)`: a few layers of a model as a decoder over the same buffers, for a start-up check that does not read a
  whole large file.

## Rejected alternatives

- **Reordering the rows on the CPU into a cache file.** Another copy on disk for each model, to save one constant.
- **A second set of kernels for pairs.** Two kernels to keep equal and to compile, for one branch on a constant.
- **Caches in blocks of positions.** No copy when they grow, but every attention kernel would index through a table.
- **Reserving the address space for the longest text.** Metal counts a shared buffer whole once a command buffer uses it.
