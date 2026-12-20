# 1660. `out.mm32_panels(...)`: register-blocked `f32` products with fused multiply-adds

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer asked for the music engine's models at PyTorch speed or better (ail-llm parity push, 2026-12-19). Number provisional until the integrator assigns one.
- **Topic:** 04 — Types (bytes)
- **Spec rules:** [type.bytes.100](../spec/04-types.md)
- **Relates to:** [ADR 1584](1584-scores32-half-weights.md) (`scores32_f32`, type.bytes.77), [ADR 1328](1328-tensor-f32-matmul-register-blocked.md) (the 6x16 `Tensor[f32]` kernel), [ADR 0008](0008-isa-priority-policy.md)

## Context

Model runners multiply blocks of tokens by `f32` weight rows (a voice converter's diffusion transformer: 1,722 tokens
by 768 x 2,304 rows, 60 passes). `scores32_f32` (type.bytes.77) is a dot form: four tokens by three rows, each dot in
16 partial sums, the rows widened chunk by chunk; it loads both factors for every multiply-add and runs 65-78 GFLOP/s a
core on a 4-core AVX2 Xeon. `Tensor[f32].matmul` (std.tensor.7) keeps a 6x16 tile in
registers but its order is a rounded multiply then a rounded add, which takes two vector instructions per product,
and it builds tensors from lists. PyTorch's AVX2 `f32` GEMM reaches about 100 GFLOP/s a core on the same box.

## Decision

- **`out.mm32_panels(q, qb, rep, k, w, wb, n)`** on a `List[float]`: `rep` heads of `k` numbers (rounded to `f32`)
  times `n` weight rows packed in panels of sixteen rows (number `p` of the panel's sixteen rows side by side), each
  number the in-order chain `d = fma(h[p], w[r][p], d)` from 0.0. The packing is the caller's, once at load; the
  order is a plain chain, so a kernel with the sums in registers needs nothing but one fused multiply-add a product.
- **Runtime** (`compiler/rt/native/nn_mm32p.ail`): blocks of 96 heads by runs of 512 numbers; each block's run is
  narrowed to singles in tiles of six heads (`[p][r]`); for each panel `rt.vec_mm32f` keeps six heads by sixteen rows
  in registers over the run; the sums stay in singles between runs (an `f32` accumulator stored and reloaded is the
  same chain), then are widened into `out`. Threads are the caller's (`par` over chunks of tokens).
- **Kernels**: x86-64 (`compiler/x64/kernels_mm32f.ail`) holds the tile in ymm0-11, two loads of the panel and six
  broadcasts a step, `vfmadd231ps`; ARM64 (`compiler/a64/kernels_mm32f.ail`) holds it in v0-v23, four loads of the
  panel and two of the tile a step, `fmla` by element. The AIL body of `vec_mm32f` is the definition both equal.

## Measurements

4-core cloud Xeon (AVX2 only used), best of 3, GFLOP/s, see the PR for the table: one thread 87-95 against
`scores32_f32` 66-78 on 3,444 tokens by 768 x 2,304 and 2,048 x 768.

## Rejected alternatives

- **Change `scores32_f32`'s kernel.** Its 16-partial order is fixed by type.bytes.77 and ail-llm's checked models
  depend on its bits; a broadcast kernel cannot give them.
- **A fused `Tensor[f32]` product.** Needs tensors built from lists on every call and a second order for
  std.tensor.7; the list form is what model runners hold.
- **Packing inside the call.** Weights are constant; packing them once at load costs nothing a pass.
