# 1349. Integer kernels on Metal: `block_u4i8` as a `std.gpu` dispatch

- **Status:** Accepted (slice 1)
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** GPU
- **Spec rules:** std.gpu.9 (provisional number, [std-gpu.md](../spec/std-gpu.md))
- **Extends:** [ADR 1322](1322-accel-capability-offload.md); kksimp/ail#1599, #1649, #1638

## Context

ail-llm's one-token products are bound by the CPU memory wall. Its kernels are integer (`block_u4i8`, `sums_q*`). The
`par` offload (ADR 1322) is for `float` comprehensions and has no packed-nibble reads.

## Decision

Slice 1 adds the explicit route: hand-written MSL for `block_u4i8` in `std.gpu` (`Device.upload`, `Device.u4i8_pipeline`,
`gpu.u4i8_job`, `Buffer.read_sums`). Weights are uploaded once; a job's output is a device buffer the next job reads,
so a pass is one `run_all`. Integer math only: sums equal the CPU's (checked by `tests/cases/std_gpu_u4i8.ail` on a Mac).
Using it is the program's explicit choice, so `--accel` is not involved; `--accel` stays the opt-in for the `par` offload.

## Rejected alternatives

- **Teach the `par` emitter packed nibbles first:** a larger change to `compiler/msl` for one kernel shape.
- **Fold to f64 on the GPU:** Metal has no `double`; a bit-exact fold needs emulated f64 and is a separate decision.

## Consequences

Not done yet: Q4_0, Q8_0 and Q4_K kernels, a faster (SIMD-group) form of the kernel, activations quantised on the device,
and the finished float of a row. The kernel is untested on a GPU; the Mac run decides its speed work.

See also [ADR 1352](1352-gpu-quant-kernels.md): the Q4_0, Q8_0 and Q4_K kernels (`std.gpu.quant`).
