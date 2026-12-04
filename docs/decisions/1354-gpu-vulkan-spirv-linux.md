# 1354. `std.gpu` on Linux: a Vulkan host and an in-house SPIR-V emitter (`block_u4i8`)

- **Status:** Accepted (slice 1)
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** GPU
- **Spec rules:** std.gpu.22 (provisional number, [std-gpu.md](../spec/std-gpu.md))
- **Extends:** [ADR 1349](1349-gpu-integer-kernels.md), [ADR 1322](1322-accel-capability-offload.md), [ADR 0958](0958-gpu-compute-first.md); kksimp/ail#1599 item 4

## Context

ADR 1349 put the integer `block_u4i8` kernel on Metal as `std.gpu` calls. Linux has no Metal, and ail-llm runs there too.
The project writes its own backends (ADR 0381, ADR 0010: no external shader compiler in the product).

## Decision

`gpu.open()` on Linux opens a Vulkan device (`libvulkan.so.1`, bound on first use by `ffi.load.1`, so a program that
never opens a GPU does not need it; the module checks the usual library directories first so that a host without a loader
gets a `GpuError`, not a trap). The Vulkan host is written in AIL in `std/gpu/gpu.ail` over `extern c`, every structure
built by hand in `std.mem` words, and gives the same `Device`, `Buffer`, `Pipeline`, `Job`, `run_all` and `upload` as
Metal, so one program runs on both. `Device`, `Buffer` and `Pipeline` carry the Vulkan handles in extra fields; `vk != 0`
or `dev != 0` selects the host.

The shader is SPIR-V 1.3 emitted by the module itself (`spv_u4i8`): a small word-list builder and the opcodes the kernel
uses, no assembler or compiler. The thread is the Metal kernel's (row, group, lane), reads the weights and activations as
32-bit words, takes each byte with `BitFieldUExtract` / `BitFieldSExtract` and adds in 32-bit integers, so the sums
equal the CPU's `out.block_u4i8` exactly. The thread number is `x + y * 2097152` of the global invocation, so a dispatch
of more than 32768 groups of 64 uses `y`; push constants are `rb, g, r0, groups, tw` and the thread count.
`u4i8_pipeline_1` and `u4i8_pipeline_simd` return this pipeline on Vulkan, and `u4i8_simd_job` builds the one-lane job.

Testing in the cloud uses lavapipe (Mesa's CPU Vulkan driver); `tests/cases/std_gpu_u4i8.ail` is the same program and
golden as on Metal, and it compares every sum with the CPU's.

## Rejected alternatives

- **A new std module for the Vulkan host and one for SPIR-V:** each new std module is registered in four compiler tables,
  and a module cannot import the module that imports it; one file keeps the seed compiler working and the API shared.
- **Shader text and an external compiler (glslang, shaderc, `spirv-as`) at run time or build time:** ADR 0010.
- **A 64-bit index (`Int64`):** the capability is optional on devices; a weight buffer over 16 GiB is out of scope for a
  4 GiB-class device.
- **`vkQueueSubmit` with a fence per run:** `vkQueueWaitIdle` after one submit is the same wait for one queue.
- **Taking `--accel` for the explicit kernels:** the program's own call is the choice (ADR 1349); `--accel` stays the
  opt-in of the `par` offload and stays Metal-only (the offload reaches Vulkan in [ADR 1496](1496-gpu-accel-vulkan-spirv.md)).

## Consequences

Amendment 2026-11-29: the Q8_0, Q4_0 and Q4_K kernels of `std.gpu.quant` (ADR 1352) are SPIR-V on Vulkan too, from the same builder
(`spv_begin`, `spv_end`), reached through `Device.quant_pipeline(kind)`; `quant.ail` picks it when `dev.vulkan()`.
Blocks of 18 and 34 bytes are read as half-words of 32-bit words. `tests/cases/std_gpu_quant.ail` passes on lavapipe.

Amendment 2026-11-29 (decode ops): the eight decode ops of `std.gpu.decode` (ADR 1351) are SPIR-V on Vulkan, reached through
`Device.decode_pipeline(kind)`; `decode.open` picks them when `dev.vulkan()`. They use the device's native binary64 and
64-bit integers (`shaderFloat64`, `shaderInt64`), with `NoContraction` on every add, subtract and multiply so no fused
multiply-add changes a bit. `exp` is a branch-free port of the CPU's fdlibm routine, `floor`, `ceil` and `sqrt` come from GLSL.std.450,
and half-float conversions use integer arithmetic. The 16-bit KV cache is written with atomic AND and OR on 32-bit words.
A device without those two features gets the same ops in software (below).
`tests/cases/std_gpu_ops.ail` matches the CPU bit for bit on lavapipe.

Amendment 2026-11-29 (soft binary64): a device without `shaderFloat64` or `shaderInt64` (most integrated GPUs) runs the decode ops
with binary64 done in 32-bit integer math. A value is a `uvec2`, and `add`, `mul`, `div`, `sqrt`, comparisons, `floor`, the
integer conversions and the half and bfloat16 conversions are SPIR-V functions built once per module, a line-for-line port
of `tools/gpu/msl/sf64.h` (round to nearest even, subnormals, infinities and NaN). The kernel generators are the same code: their
`double` helpers pick the native or the software form, so `exp`, RMSNorm, attention and the fold are unchanged. `Device.force_soft_f64`
selects it on any device. `tests/cases/std_gpu_ops_soft.ail` runs every op through it, and `tests/cases/std_gpu_soft.ail` compares each
operation with the CPU's `float` on about 113,000 pairs of special and random bit patterns. Both match bit for bit on lavapipe,
which has native doubles, so the soft path is verified without a device that lacks them. Slow by design: `div` and `sqrt` loop 63 times.

Not done: the SIMD-group (subgroup) form of the kernels, the `par` offload and `gpu.Vec` on
Vulkan, Windows (Vulkan loader `vulkan-1.dll`), and a device-local staging path for discrete GPUs (buffers are
host-visible coherent memory, which a discrete card reads over the bus). Windows and the device-local path: [ADR 1495](1495-gpu-vulkan-windows-device-memory.md). `rb` and `g` must be multiples of 4.
Measured only on lavapipe; real-GPU speed is not known.
