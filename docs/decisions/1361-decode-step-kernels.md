# 1361. Decode-step kernels on the CPU: attention over a half-precision cache, `softmax_rows`, `rms_norm`, `rope`, `silu_mul`

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority (kksimp/ail#1698, ail-llm's decode time outside the matrix products). Numbers assigned by the integrator.
- **Topic:** 04 — Types; Language models
- **Spec rules:** type.bytes.38, type.bytes.39 ([04-types.md](../spec/04-types.md));
- **Relates to:** [ADR 1331](1331-f16-stores-and-map-hints.md), [ADR 1316](1316-list-dot-and-mul-add.md), [ADR 0827](0827-tensor-softmax.md)

## Context

A decode token of a pure-AIL runner costs about 14 ms on the M2 outside the matrix products. Most of it is attention
over the key and value cache (28 layers, 12 query heads sharing 2 key and value heads, hundreds of positions), written
as a loop over positions with a slice and a call of `dot_f16_le` each, and the same loop for the softmax and the
weighted sum of values. Each key is widened from half precision once for each of the 6 query heads that read it. RMS
norm, rotary embeddings and SwiGLU run as AIL loops.

## Decision

Six methods on a `List[float]`, no syntax and no type, experimental in 0.3, native only. Every number is made by an
operation that already gives the same bits on x86-64 and ARM64 (`dot`'s 16 partial sums, fdlibm `exp`, one IEEE
operation per elementwise step), so the results are the same on both targets with no fused multiply-add and a fixed
order of sums, and `scores_f16` and `mix_f16` are bit for bit the loops a caller writes with `dot_f16_le`.

- **`sc.scores_f16(q, qb, rep, kc, kb, step, hd, n, scale)`** (type.bytes.38) pushes the scores of `rep` query heads
  (grouped-query attention: the heads of one key head are contiguous) against `n` keys `step` bytes apart, head by head.
- **`ys.softmax_rows(w)`** replaces each row of `w` by its softmax, the softmax of ADR 0827: the shift
  by the largest element, `exp`, the sum in element order, the division.
- **`out.mix_f16(wt, t0, wstride, rep, vc, vb, vrow)`** adds the weighted sum of value rows for `rep` heads. The value cache
  is the transposed one ail-llm keeps (the positions of a dimension are contiguous), so each output number is one
  `dot_f16_le` of the weights and a row.
- **`x.rms_norm(w, eps)`**, **`v.rope(nh, hd, cs, sn)`** and **`g.silu_mul(u, a, b)`** (type.bytes.39). `rms_norm` takes the
  sum of squares in `dot`'s order (a change from a left-to-right sum, because that order can be vectorised and is the
  one `dot` already fixes); a caller that must keep its old bits keeps its loop.
- **A new kernel `rt.vec_dot16hx2`** (new files `compiler/x64/kernels_nn.ail` and `compiler/a64/kernels_nn.ail`, one
  registration line in each `kernels.ail`, AIL definition in `compiler/rt/native/nn.ail`) is `rt.vec_dot16h` for two
  query heads at once: each block of 16 halves is widened once (`vcvtph2ps` and `vcvtps2pd`; `fcvtl` and `fcvtl2`) for
  both. The two sums are the ones two calls of `vec_dot16h` give, bit for bit. An odd head and the tail of a head (under 16
  numbers) use the one-head form. The x86-64 kernel keeps off xmm8 to xmm13, which AIL functions keep across a call.
- Lowering is in the new file `compiler/mir/lower_nn.ail` (one dispatch line in `lower.ail`), the runtime in
  `compiler/rt/native/nn.ail`, each call after a check that traps with the rule's name.

## Measured

`tools/perfbench/micro/nn_decode.ail`, x86-64 cloud container (noisy), 12 query heads of 128 with 2 key heads, 512
positions, best of 300; the caller loop against the method:

| | caller loop | method |
|---|---|---|
| scores, 6 heads | 83 us | 61 us |
| softmax, 6 rows of 512 | 24 us | 17 us |
| mix, 6 heads of 128 | 67 us | 51 us |
| `rms_norm` 1536 | 4.2 us | 2.2 us |
| `silu_mul` 8960 | 48 us | 43 us (`exp` dominates) |
| `rope` 14 heads of 128 | 2.6 us | 3.1 us (no gain: left as one call) |

A wider kernel (three or six heads at once) and a fused scores, softmax and mix per head are the next steps if the Mac
numbers say the widening and the call overhead still matter. Not measured here: the M2.

## Tests

`tests/native/run/nn_decode.ail` (186 comparisons against the caller-side loops, every head width 1 to 128 around the
16-number block, 1 to 6 heads, odd and even `rep`, strides, empty cases, scores 800 apart) with its golden, which the
ARM64 build reproduces under `qemu-aarch64`; three trap tests.

## Rejected alternatives

- **One fused `attend` call per head over a list of cache blocks.** The block list is a caller type; three methods
  compose with any cache layout and keep the softmax usable on its own.
- **A `std.nn` module.** The calls need the runtime's list and bytes layout and the kernels, which methods already have.
- **Lowering `rope` and `silu_mul` to assembled kernels now.** They already run on the vector kernels for the
  elementwise steps and `exp`; `rope` showed no gain from them, so its cost is the call and the passes. A fused kernel is
  a follow-up.
- **`f32` caches and `bf16`.** Not asked for; ADR 1331 chose half precision.

## Amendment 2026-11-30: all keys of a head pair in one kernel call

`rt.vec_dot16hxk(blk)` (the same files) is `rt.vec_dot16hx2` for `n` rows of half-precision numbers in one call: the
sums of a row are stored at `out + 16 * t`, and the runtime adds each row's tail (under 16 numbers), scales and files them
in order. `scores_f16` calls it once for a pair of heads over all positions and `mix_f16` once over all value rows, so the
call, the argument setup and the per-row loop are no longer paid for each key. The sums are the same operations in the same
order, so the golden is unchanged on x86-64 and on ARM64 under qemu. Measured on x86-64 (cloud, noisy): scores 61 to 57 us,
mix 51 to 50 us: the cost there is the arithmetic, not the call. M2: see the pull request. A wider kernel (three heads)
needs more than the ten float registers that AIL leaves free, so it would have to save xmm8 to xmm13 (`kernels_save`).
