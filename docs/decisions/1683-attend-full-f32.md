# 1683. `out.attend_full_f32(...)`: full attention through the panel kernel

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); asked for in kksimp/ail#2895 (a voice
  converter's diffusion transformer)
- **Topic:** 04 — Types (bytes)
- **Spec rules:** [type.bytes.102](../spec/04-types.md)
- **Relates to:** [ADR 1564](1564-attend-f16-single-precision.md) and [ADR 1583](1583-attend-f16-keys-in-lanes-soft-cap.md) (`attend_f16`, `attend_f32`,
  type.bytes.65), [ADR 1660](1660-mm32-panels.md) (`mm32_panels`, whose kernel this uses),
  [ADR 0008](0008-isa-priority-policy.md)

## Context

`attend_f32` (type.bytes.65) keeps a running softmax: for every block of 16 positions each row finds a maximum, may
rescale its sum and outputs, and takes a tree sum. That order suits a decode step, where a call has a few rows and a
growing cache. The issue reports about 28 GFLOP/s a thread for it on full attention (12 heads of 64 numbers, hundreds
to thousands of positions, every query of a head in one call) against about 42 for PyTorch on the same x86-64 machine,
where `mm32_panels` runs at 90 or more. The order is fixed bit for bit, so it cannot change under the existing name.

## Decision

- **A new method, `out.attend_full_f32(q, qb, rows, hd, n, ks, kb, step, vs, vb, vstep, scale)`**, over the same cache
  layout, with no causal limit, window, soft cap or slope. Its order: each score one fused chain over the features, one
  maximum a row, `exp32` of the difference, the sum in position order, each output one fused chain over the positions,
  one division. Every step is defined, so x86-64 and ARM64 give the same bits, and a row does not depend on the
  others, so any split over threads does too.
- **Sixteen queries side by side** (`compiler/rt/native/att32s.ail`). The keys, in tiles of six positions, times a panel
  of sixteen queries give scores `[position][query]`; the softmax works down the columns; that same matrix is the panel
  the values, in tiles of six numbers, are multiplied by. Both products are `rt.vec_mm32f` unchanged, and the weights
  are never laid out again. The weights' panel goes in runs of 512 positions, which stay in the first cache level.
- **One new kernel, `rt.vec_att32s`** (x86-64 and ARM64): the scale, maximum, `exp32` and sum of sixteen queries, and
  the final division. Its AIL body is the definition.
- **Threads are the caller's**, as for `attend_f32`: one call a head, or a range of a head's rows.

## Measurements

None yet: this is written to be timed on the project's machines, one and twelve threads against `attend_f32`.

## Rejected alternatives

- **Change `attend_f32`'s order.** Checked models depend on its bits.
- **The queries in tiles of six and the keys in panels of sixteen.** The softmax then runs along rows, with sums across
  lanes, and the weights must be laid out again for the second product, which costs about as much as the scores.
- **A tree or lane-wise sum of the weights.** With queries side by side the plain in-order sum is already one add a
  vector.
- **The caller composing `mm32_panels` and `softmax_rows`.** `softmax_rows` works in doubles, and each step would widen
  and narrow every score.
