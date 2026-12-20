# 1660. `scores32_*_singles`: heads already singles, read where they are

- **Status:** Accepted
- **Date:** 2026-12-20
- **Decided by:** AI (delegated, ADR 0076); number to be given by the integrator
- **Topic:** 04 — Types; bytes
- **Spec rules:** `type.bytes.77` ([04-types.md](../spec/04-types.md))

## Context

`scores32_f16`, `scores32_bf16` and `scores32_f32` (ADR 1584) take the heads as a `List[float]` and round them to
singles on every call (`vec_narrow` into scratch) before the kernel reads them. A caller whose heads are already
`f32` values, such as a convolution's weights or a layer's activations kept as singles, pays that copy each call and
holds its heads at twice the size. On a wav2vec2 word aligner (12 layers and 7 convolutions on `scores32_f32`) the
rounding copy was 9% of the run.

## Decision

`sc.scores32_f16_singles(q, qb, rep, kc, kb, step, hd, n, scale)`, `scores32_bf16_singles` and `scores32_f32_singles`
take `q` as a `List[f32]`. The heads are read where they are: the runtime passes their address to the kernels in place
of the scratch copy (`ls` 2 in `rt.nn_scores32`). A single rounds to itself, so the numbers are those of the
`List[float]` form with the same values, same bits on every target. Bounds and traps are the plain forms'.

## Rejected alternatives

- **Accept `List[f32]` in the plain method names** (as `dot_f16_le` does): the checker picks the signature by name
  before the argument's type, and the plain forms' lowering, rt check and `_lists` sibling all key on `List[float]`;
  a separate name keeps each form's lowering one type and the method table explicit.
- **Cache the rounded heads between calls:** the runtime cannot know the list did not change.
