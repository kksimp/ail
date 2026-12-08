# 1351. A decode token on the GPU with the CPU's bits: software binary64 in MSL

- **Status:** Accepted (slice 1)
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** GPU
- **Spec rules:** std.gpu.10 to std.gpu.13 ([std-gpu.md](../spec/std-gpu.md))
- **Extends:** [ADR 1349](1349-gpu-integer-kernels.md), [ADR 1322](1322-accel-capability-offload.md); kksimp/ail#1599, #1649 and the ail-llm ask of 2026-11-29 (item 4)

## Context

A decode token must not return to the CPU between kernels, and its result must equal the CPU's bits (`samebits`). The
CPU computes the row fold, RMSNorm, softmax and SwiGLU in `float` (binary64) with `exp` from fdlibm. Metal has no `double`.

## Decision

Every number on the device is binary64 bits in a `ulong`, and the kernels do each operation in software
(`tools/gpu/msl/sf64.h`): add, multiply, divide, square root, `exp` (fdlibm step for step, as `compiler/rt/native/math.ail`),
conversions from integers, halves and bfloat16, rounding nearest even and never fused. A kernel writes the CPU's expression
in the CPU's order: the row fold adds the groups in order, the 16-lane `dot` order (`std.tensor.5`) is a 16-thread
partial sum with the same halving, the softmax sum is serial. The same source compiles as C++, and
`tools/gpu/test_msl.sh` checks the arithmetic against hardware doubles (16 million operand pairs, edge cases, every
conversion), `exp` against AIL's (30,000 arguments) and each kernel against the CPU's expression, with no GPU. The
generated MSL string lives in `std/gpu/decode.ail` (`tools/gpu/gen_msl.py`, `--check`). Ops are `gpu.Job`s over device
buffers, chained in one `run_all`; `Job.tg` sets the threadgroup size. The fold takes the sums of any integer kernel,
so the Q4_0, Q8_0 and Q4_K lanes need no fold of their own.

## Rejected alternatives

- **f32 on the device:** about 3x less work per fold, but the bits differ from the CPU's, so `samebits` and the exact mode
  would be lost. It stays possible as a separate opt-in later.
- **Integer fixed-point fold:** the CPU rounds after each product and sum; a fixed-point sum is a different number.
- **Fold on the CPU from device sums (ADR 1349's interim):** a round trip every product.
- **Hardware `double`-like emulation by double-float pairs:** not the same rounding, so not the same bits.

## Consequences

Cost is unmeasured on a GPU: about 170 integer operations a group for the fold, one serial exp-sum per attention head, a
serial RMSNorm sum in mode 0 (mode 1, `x.dot(x)`, runs 16 lanes and is the recommended order for ail-llm, which would
change its hashes once on every target). Not done: the f64-KV attention, device activation packing (other lanes), the
Mac measurements.

## Amendment 2026-12-08: fold modes for the other K-quants (kksimp/ail#2473)

Decided by: AI (delegated, ADR 0076).

`fold_f64` gains five modes so a mixture-of-experts layer on the block kernels reads back one double a row in every
K-quant format: 5, the two-sum K-quants (Q4_K, Q5_K, Q2_K) with three digit planes in lanes 0 to 2; 6 and 7, Q6_K with
three planes and one; 8 and 9, Q3_K alike. Q6_K and Q3_K fold 16 sums a super-block in pairs, with ail-llm's `rows16`
expressions, and read `d` and the scales from the blocks themselves (`sc` is the weight buffer and `FoldScales` gives the
block's byte offset), so no scale table is built. `tools/gpu/test_ops.cpp` checks every mode against the CPU's
expression; `std.gpu.msl` translates the kernel for Vulkan and CUDA.

Rejected: a separate `fold_k` kernel per format. One kernel with the format as a mode keeps one pipeline and one call.
