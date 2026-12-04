# 1496. `--accel` on Linux and Windows: the offloaded comprehension as SPIR-V on Vulkan

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** the designer asked for AMD GPUs on Windows (2026-12-04); the rest AI (delegated, ADR 0076)
- **Topic:** GPU
- **Spec rules:** std.gpu.60 ([std-gpu.md](../spec/std-gpu.md))
- **Extends:** [ADR 1322](1322-accel-capability-offload.md), [ADR 1354](1354-gpu-vulkan-spirv-linux.md), ADR 1495

## Context

ADR 1322 offloads a parallel comprehension to Metal under `--accel`; ADR 1354 kept it Metal-only. An AMD GPU on Windows
(and any GPU on Linux) is reached through Vulkan, whose kernels are SPIR-V. The kernel subset of `compiler/msl` is
the contract: a loop runs on the GPU only when its function fits it, and the CPU loop stays as the fallback.

## Decision

**A second emitter for the same kernel.** `compiler/spirv` walks the same function as `compiler/msl` and emits a
SPIR-V 1.3 compute module for it. It takes the MSL kernel's argument list as given, so both hosts bind the same
arguments in the same order: each list, `bytes` and result is a storage buffer at binding k; the scalars, lengths and
thread count follow as 64-bit words of one more storage buffer. `int` is a 64-bit integer (the device needs
`shaderInt64`, which AMD, NVIDIA and lavapipe have), `float` is `f32`, and float arithmetic is `NoContraction` (the
MSL's `fp contract(off)`). `and` and `or` short-circuit, as in the MSL, so a guard keeps its read inside the list.
`bytes` are read as 32-bit words and a byte at a time, which is correct at any offset.

**One string carries both.** The lowering passes the MSL source with the module appended as a comment line
(`// spirv:` and 8 hex digits a word), or the reason there is none (`// spirv-none: ...`). Metal ignores the comment;
the Vulkan host decodes it. The build does not need to know the target, and `rt.gpu_begin` keeps its signature.

**The runtime's device calls get a Vulkan arm.** `compiler/rt/native/gpu_vk.ail` opens the loader with
`ffi_open_lib` and calls through `ffi_cs`, so nothing is linked into a program that never offloads. `gpu.ail` keeps the
argument handling, the kept-buffer tables, the scratch pool and `gpu.Vec` queueing for both hosts; its device steps
(make, map and release a buffer, make a pipeline, a command buffer, record, commit and wait) go through functions that
pick Metal on macOS and Vulkan elsewhere. A command buffer's dispatches share one argument buffer of 256-byte slots
and a descriptor pool, with a compute barrier after each dispatch and a host barrier before the wait. A call whose
source has no module declines at `gpu_begin`, so it never marks the device unusable.

## Rejected alternatives

- **Translating the MSL text to SPIR-V at run time:** a C-like parser in the runtime of every program.
- **Choosing the module by target at build time:** the lowering does not know the target, and a cross build would need it.
- **A new `rt.gpu_begin` argument for the module:** changes the lowering of every offload call and the Metal host for no gain.
- **Push constants for the scalars:** Vulkan promises only 128 bytes, fewer than the 24 arguments a call may have.
- **Device-local buffers for the kept lists and `bytes`:** the right step for a discrete card, but it changes the
  kept-buffer table's writes; first the same memory model as Metal's shared buffers (ADR 1495 does it for `std.gpu`).

## Consequences

`tools/gpu/vulkan/run.sh` (and `run.ps1` on Windows) builds the offload and `gpu.Vec` test cases with `--accel`, runs
them on the host's Vulkan device under the Khronos validation layer (core, synchronization, AMD best practices) and
checks each module with `spirv-val`; on lavapipe all eight print their goldens with every kernel on the device and no
message. The gate does not run `--accel`, on any host. Not done: `Vec.put` and the work-based cost model (kksimp/ail#1649
parts 2 and 4, which land on Metal first), 32-bit integer math and sized conversions (#1623), subgroup kernels, and
device-local kept buffers. The CUDA lane's SPIR-V to PTX translator (ADR 1494) can take these modules too.
