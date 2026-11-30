# 1371. Fused dot and fold kernels on Metal

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** GPU
- **Spec rules:** std.gpu.37, std.gpu.38 ([std-gpu.md](../spec/std-gpu.md))
- **Extends:** [ADR 1352](1352-gpu-quant-kernels.md), [ADR 1369](1369-gpu-f32-profile.md)

## Context

With the f32 profile (ADR 1369) a decode step runs a block kernel that writes `i32` sums, then `Ops32.fold` reads them back
with the scale buffers and forms one `f32` per row. The fold is about 39 ms of a 73 ms token and is bound by memory, not
arithmetic. The sums need not exist in memory.

## Decision

`std.gpu.quant` adds kernels for u4i8 (modes 0 and 1), Q4_0 and Q8_0 (modes 2 and 3) and Q4_K (mode 4). One threadgroup of
32 threads makes one (row, lane) output. Thread `t` of a round does the integer sum of group `g0 + t` exactly as the block
kernel does, forms the term with the shared `ft_term` (the expressions of `fold_f32`), and thread 0 adds the 32 terms in
group order from `0.0f`. The result equals `Ops32.fold` of the block kernel's sums bit for bit (std.gpu.37). Jobs check
their arguments (std.gpu.38). The MSL is generated from `tools/gpu/msl/foldterm32.h` and `fused32.h` by
`tools/gpu/gen_quant_msl.py` and checked on the host against `fold_f32` by `tools/gpu/test_fused32.cpp`.

## Rejected alternatives

- Keep two kernels and speed up the fold: the traffic of the sums stays.
- Add terms with a SIMD-group reduction: the order differs from `fold_f32`, so the bits differ.
- Fused fold in f64: Metal has no double; the f32 profile defines the bits.

## Consequences

Per-row work is one extra threadgroup of 32 threads per output; a multi-row form is left for the Mac numbers. The K formats
other than Q4_K follow when their block kernels land.

## Amendment 2026-11-30: rows a threadgroup, sized threadgroup memory, defaults

Measured on an Apple M2 (head of 151936 rows, microseconds, block kernel + fold against fused):

- Fused u4i8: 1 lane rpt 1, 2, 4: 3025, 2761, 2598 (block + fold 3573); 8 lanes 19999, 19975, 22333 (27399).
- Fused Q8_0: 1 lane 7030, 5231, 4351 (6122); 8 lanes 28433, 27332, 26905 (27867).
- Fused Q4_0: 1 lane 5032, 3966, 3450 (4121); 8 lanes 26457, 25758, 28014 (26508), so rpt 4 at 1 lane and rpt 2 above.
- Fused Q4_K, 1 lane: 3549, 3159, 2889 (2938); 8 lanes: 20078, 22819, 29725 (20418).

Two changes made these numbers. The threadgroup makes `rpt` (1, 2 or 4) rows, so the in-order adds of different rows run on
different threads at once (the add order of each output is unchanged). The threadgroup arrays are sized by `rpt * lanes`,
compiled into the pipeline by `fused_*_sized_pipeline`, because a dispatch pays for the threadgroup memory a kernel declares
(2 KB against 16 KB took a layer kernel from 45 to 133 ms). A staged copy of the weights through threadgroup memory was
slower and was reverted. `fused_*_default_rpt(lanes)` give the measured choices. Q4_K at 8 lanes stays on the two-job form
unless rpt 1 is wanted (a tie).

Rerun with the cheaper dispatch (kksimp/ail 3d3da161; mlp / head, microseconds): u4i8 1 lane rpt 1, 2, 4: 208/2909, 190/2642,
219/2523 (block + fold 249/3462), so the default at 1 lane is rpt 2; Q4_K 1 lane: 231/3533, 240/3133, 202/2799 (212/2851) and
8 lanes rpt 1 1207/19770 (1362/19971); Q4_0 and Q8_0 as above, 1 lane rpt 4.
