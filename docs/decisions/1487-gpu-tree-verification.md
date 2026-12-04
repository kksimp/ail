# 1487. Tree verification in the GPU Prefiller (std.gpu.51)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer approved the idea (issue 2146, from the ail-llm ideas review)
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.51](../spec/std-gpu.md)
- **Relates to:** [ADR 1438](1438-std-gpu-token-decoder.md), [ADR 1468](1468-gpu-float-batched-product.md), [ADR 1476](1476-gpu-small-prefill-batches.md)

## Context

`Prefiller.run` checks a draft as one chain: token i sees tokens 0 to i - 1 of the batch. A chain of k guesses wastes the
rest of the pass after its first miss. A tree of candidates (several continuations sharing prefixes) accepts more tokens a
pass at the same cost, as in Medusa and EAGLE; it needs a position and an ancestor mask a token, and the accepted branch's
keys and values in place afterwards (issue 2146).

## Decision

- `Prefiller.run_tree(xs, pos0, parents)`: `parents[i]` is the batch index of token i's parent (below i) or -1. Token i is at
  position `pos0` plus its depth (RoPE), writes its keys and values to slot `pos0 + i`, and attends to the positions below
  `pos0` and its ancestors' and its own slots. Returns the chosen token after each token (the batched head).
- The attention is `attn_tree_tok`: `attn_two_tok` with a 64-bit mask a token over the batch's slots; a masked position's
  score is minus infinity, so its weight is exactly 0. The mask costs one compare a position in `attn_two_body` for the other
  callers (their mask base is past every position).
- `Prefiller.keep(pos0, path)` gathers the accepted branch's rows into buffers of the `Prefiller`'s own and writes them back
  to slots `pos0 ..` (`kv_pick`, four jobs a layer), as the rows may overlap; a path already in place costs nothing.
- A tree pass needs the one-job attention (`Prefiller.tree_ok`: half-precision activations, positions below 2048); the four
  jobs of the exact profile have no mask, and the exact profile's bit promise would not hold for a tree.

## Consequences

- A tree token's numbers are those of its branch run as a chain within the float mode's error: its slot, so the attention's
  partition of the positions, differs from the chain's.
- The runner (ail-llm) builds the tree, finds the longest branch that matches the model's picks, and calls `keep`.

## Rejected alternatives

- **Writing each token's keys and values at its depth's slot**: siblings would share a slot.
- **A second pass over the accepted branch**: it costs a pass; moving rows costs four small jobs a layer.
- **A mask matrix in the cache's layout**: 64 bits a token cover the largest batch (64).
