# 1415. `Tensor[f32].matmul`: a register-blocked ARM64 kernel, same bits

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the ARM64 follow-up named in ADR 1328 for kksimp/ail#1630
- **Topic:** 17 — Standard library
- **Spec rules:** [std.tensor.7](../spec/17-std.md) (unchanged: same order, same bits)
- **Relates to:** [ADR 1328](1328-tensor-f32-matmul-register-blocked.md), [ADR 0815](0815-native-tensors.md), [ADR 0008](0008-lockstep-architectures.md)

## Context

ADR 1328 blocked the x86-64 kernel and left ARM64 on one row of the result at a time, which stores and reloads the
row on every `p`. On the M2 with `AIL_THREADS=1`, a 1536 x 1536 by 1536 x 128 product ran at 9.2 GMAC/s, 7.1 at
127 columns and 7.8 for 1024 cubed (default threads: 28, 21.7, 19.2).

## Decision

`rt.vec_mm32q(c, a, b, n, k)` (`compiler/a64/kernels_mm32q.ail`) computes four rows. Sixteen columns of the four rows
(sixteen `q` registers, v0 to v15) stay in registers across the whole `p` loop, which stores nothing; each pass loads
`b(p, j..j + 16)` once for the four rows (v16 to v19), broadcasts `a[r][p]` once per row and multiplies, then adds, in
separate instructions (no `fmla`: std.tensor.7 defines a rounded product and a rounded sum). The last columns go four
at a time (one register per row), then one at a time. `vec_mm32b` (the AIL body) takes the rows four at a time through
it and the last `m mod 4` rows through `vec_mm32`; its entry saves d8 to d15 (the callee-saved halves of v8 to v15).
Every element still starts at 0.0 and adds its products for `p` from 0 up, so the bits are the plain loop's.

## Checks

The kernel's machine code was run under a CPU emulator on Linux against a NumPy loop that rounds each product and
each sum to `f32`, for 55 widths (1 to 19, 33, 64) and five depths (0, 1, 2, 5, 17): every bit equal, no store past the
result, d8 to d15 unchanged. The native test `tests/native/run/tensor_matmul_f32_blocked.ail` (443 shapes against the
loop, with signed zeros, infinities and NaNs) and the speed run on the Mac (`AIL_THREADS=1`, `tools/perfbench/micro/matmul32.ail`) are the gate; the PR records their results.

## Rejected alternatives

- **`fmla`.** Fused multiply-add changes the rounding (ADR 1328).
- **A 4 x 8 block.** Eight accumulators leave half the register file idle; 4 x 16 uses v0 to v15 for the sums and v16
  to v27 for the operands, with no spill.
