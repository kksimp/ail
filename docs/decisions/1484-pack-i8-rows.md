# 1484. `pack_i8_rows`: 8-bit activation packing in the GGUF rows order

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); ail-llm speed ask #2133
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.58](../spec/04-types.md), [type.bytes.59](../spec/04-types.md) (amended 2026-12-03)
- **Relates to:** [ADR 1411](1411-pack-planes-pack-i8.md), [ADR 1346](1346-rows-fold-kernels.md), [ADR 1453](1453-rows-q6k.md)

## Context

ail-llm's GGUF prompt path packs every token's activations in a scalar AIL loop (`gpack`), about 15% of a 792-token
prompt on the M2. `pack_i8` (ADR 1411) cannot replace it: it writes a group's even inputs before its odd ones (the MLX
layout), and its correction is `7.5 * (sum - s * k)`, while `rows_q4_0`, `rows_q8_0`, `rows_q4_k` and `rows_q6_k` read the
inputs in their own order and want `mid * (sum - s * k)` with `mid` -0.5 (0 for Q8_0). Dividing 7.5 back out is not the same bits.

## Decision

- `sx.pack_i8_rows(x, group, mid)` on `List[float]`: `pack_i8`'s scales, digits and traps, the digits in input order,
  `sx` the scales then the corrections `mid * (sum - s * k)`. The receiver-and-result shape of ADR 1411 is kept.
- The x86-64 and ARM64 kernels of ADR 1411 gain a natural-order form (`rt.vec_pack_i8n`): the same code without the even and
  odd shuffle. `mid` is applied after the kernel, so the kernel's numbers stay those of the definition.
- `sx.pack_i8_rows_block(x, group, mid, tokens)` (amendment, 2026-12-03): up to 16 tokens one after the other, packed each
  as above, returned in `block_i8`'s lanes with `sx` and `cx` interleaved (`group_index * tokens + token`), which is what the
  rows calls take for a prefill block. It replaces the caller's per-token concatenation, `block_i8` call and interleaving
  loops. A separate name, not a fourth argument to `pack_i8_rows`: the built-in method table has one signature a name.
- `sx.pack_i8_rows_block_of(xs, t0, group, mid, tokens)` (amendment, 2026-12-18): the same block from the rows
  `xs[t0..t0 + tokens]` of a `List[List[float]]`, read in place. ail-llm keeps a prompt's activations one list a token and
  joined each block into one list first; on a 4-thread Granite H prompt that copy was 2.2% of the CPU. A new name, for the
  same reason as above; rejected: a `List[float]` view of several rows (no such type), and packing token by token into the
  block's lanes from the caller (the interleave needs every token's planes first).
- On a 2.3 GHz x86-64 container, one thread, groups of 32: 17 us for 8,960 inputs against 30 us for the plain AIL loop
  (ail-llm's loop with pushes is slower still); 1,536 inputs about 3 us for both. The in-order `sum` of each group is a chain
  of dependent adds and bounds both; M2 numbers are not measured.

## Rejected alternatives

- A flag on `pack_i8` for the order: a boolean argument reads worse than a name, and the corrections differ too.
- Handing back the plain `sum - s * k` and letting the caller scale it: every caller multiplies by its `mid` anyway, and an
  extra pass over `sx` costs a loop the call exists to remove.
- Taking the tokens column by column (`x[c * tokens + t]`): the kernel streams a token's inputs in order, so that layout
  would need a gather inside the call; callers that hold columns already gather each token's list.
