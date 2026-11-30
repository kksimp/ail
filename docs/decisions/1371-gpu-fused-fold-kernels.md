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
