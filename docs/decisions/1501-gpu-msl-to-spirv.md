# 1501. std.gpu's MSL kernels on Vulkan: translate the Metal Shading Language to SPIR-V in AIL

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** the designer asked for ail-llm's GPU path on Windows (kksimp/ail#2166, 2026-12-04); the route AI (delegated, ADR 0076)
- **Topic:** GPU
- **Spec rules:** std.gpu.61 ([std-gpu.md](../spec/std-gpu.md))
- **Extends:** [ADR 1354](1354-gpu-vulkan-spirv-linux.md), [ADR 1495](1495-gpu-vulkan-windows-device-memory.md); kksimp/ail#2166 part 3

## Context

`std.gpu.token`, `layer`, `kquant` and most of `quant` and `decode` are Metal Shading Language text: 26 sources and
about 9,000 lines, plus kernels `token.ail` and `quant.ail` assemble at run time. On Vulkan `Device.library` failed,
so ail-llm's fast plans stopped at Metal and the Windows PC (RTX 3070) had no GPU path. The hand-written SPIR-V of
ADR 1354 covers the integer and binary64 decode ops only.

## Decision

**Translate the subset of MSL that std.gpu writes into SPIR-V 1.5, in AIL (`std.gpu.msl`), inside `Device.library`
and `Device.pipeline`.** One kernel source serves both hosts, and every later Metal kernel in that style runs on Vulkan
with no port. The modules are pure words out, tested without a device.

- **Front end.** A preprocessor (`#define` with parameters, `##`, `#if`/`#ifdef`/`#elif`, `__METAL_VERSION__` 300) and
  a parser for the C subset the modules use: statements, `static inline` functions, structs, `typedef`, one-level
  templates, default parameters, vectors to 4 lanes (`half`, `packed_*`), `as_type`, casts, `threadgroup` arrays.
- **Every call is inlined**, so references and pointers to locals resolve at compile time: a thread or threadgroup
  pointer is a variable plus an index. Early returns become a flag and structured breaks.
- **Device pointers are 64-bit addresses** (`bufferDeviceAddress`, `PhysicalStorageBuffer64`), so casts between buffer
  views (`(device const uint *)(w + off)`, `void *`) stay exact. Each access carries the `Aligned` operand.
- **One push constant.** A job's thread count, buffer addresses (plus `Job.offs`) and `constant int &` values go in a
  small argument block in one host-visible buffer per submit; its address is the 8-byte push constant. No descriptors.
- **Workgroup size** is specialization constant 0, so one module serves every `tg`; pipelines are cached per width.
  Groups past 32,768 go in a second dispatch dimension.
- **SIMD groups have 32 lanes, as on Apple GPUs.** `simd_sum`, `simd_max`, `simd_min` are clustered reductions of size
  32 and shuffles compute subgroup ids, so a 64-lane subgroup (AMD GCN) holds two SIMD groups. The host requires a
  subgroup size of 32 (or 64) with full subgroups through `subgroupSizeControl`; NVIDIA is always 32 and AMD RDNA can be
  set to 32. A device that can't (lavapipe runs 8 or 16) gets `std.gpu.61` for those kernels only.
  lavapipe reports `LP_NATIVE_VECTOR_WIDTH / 32` lanes, so 32 or 64 when that is set high, but its compute shaders never run
  more than 16 (Mesa's `lp_state_cs.c`); it is recognised by its driver id and its lanes counted as at most 16 (kksimp/ail#2570).
- **Features** enabled where present: Vulkan 1.1 16-bit storage, 1.2 8-bit storage, `shaderFloat16`, `shaderInt8`,
  `bufferDeviceAddress`, subgroup extended types, 1.3 subgroup size control. The instance asks for Vulkan 1.3.
- `Device.msl()` and `Device.msl_simd()` say where translated kernels, and those with SIMD-group operations, run.
  The GPU tests now skip on those instead of on `spirv()`.
- **SIMD-group matrices** (`gemm_u4f` of prefill, the `mma` kernel) are 8 x 8 values held two elements a lane, row-major
  (lane `l` holds row `l / 4`, columns `2 (l % 4)` and `+1`); a product reads the other lanes' elements with 3 shuffles a
  step of k and adds with fused multiply-adds. Correct and portable, slower than matrix units; the later route is
  `VK_KHR_cooperative_matrix`. `token` still keeps the `mma` integer path to Metal.
- **A `threadgroup` array seen through a pointer of another element type** (`gemm_u4f`'s half tiles in a float array)
  counts bytes: loads and stores go to the array's 32-bit words, and a 16- or 8-bit store rewrites its word, so threads
  must not share a word (std.gpu's kernels give each thread whole words).

## Consequences

- On lavapipe the 20 std.gpu test files pass, with the non-SIMD kernels against their CPU references (quant, the
  K-format, fused, ops, ops32, prefill and decode kernels); `std_gpu_msl` covers the subset itself.
- SIMD kernels (kquant, layer, token) are checked on a device with 32-lane subgroups (the RTX 3070).
- **Split SIMD groups, for checks on lavapipe only** (added 2026-12-22, AI, delegated, ADR 0076; kksimp/ail#2570). With
  `AIL_GPU_VK_SPLIT=1` lavapipe runs the SIMD kernels too: a sum, maximum, minimum or shuffle stores each thread's value in a
  threadgroup array, waits at a workgroup barrier and reads the others'. SIMD groups of one threadgroup then reach different
  numbers of barriers, which Vulkan leaves undefined, but lavapipe runs a threadgroup's subgroups one after the other from
  barrier to barrier, in order. `threadgroup_barrier` and the kernel's end therefore wait round after round until the first
  thread has counted every thread in. It is off by default: it is slow, and a program should not take a CPU for a GPU.
- Precision: Vulkan allows 2.5 ULP for division, a `sqrt` that is not correctly rounded and an `fma` that is not fused
  (lavapipe's is not). Where the source has `#pragma METAL fp contract(off)` (the bit-exact f32 profile), every float
  result gets `NoContraction`, and f32 `/` and `sqrt` are made correctly rounded: the device result, one Newton step, then
  the nearer neighbour by exact remainders from Dekker's product, which needs only correctly rounded multiplies and adds.
  The quotient is of the significands, and the exponents are subtracted as integers: Dekker's split multiplies by 4097, so a
  divisor from 2^116 overflowed and the quotient was NaN (a SwiGLU gate of -81 divides by 1.5e35).
  The RTX 3070 needed it: `swiglu` and the f32 packing differed from the CPU in the last bit without it.
  `precise::divide` and `precise::sqrt` get the same forms in every source, since Metal promises them correctly rounded;
  Metal's plain `/` is not (Apple GPUs differ in the last bit), so tests of exact division use `precise::divide`.
- CUDA gets the same modules once `std.gpu.ptx` handles physical pointers, 8- and 16-bit types, `Float16` and subgroup
  operations (the CUDA lane, ADR 1494).

## Rejected alternatives

- **Port each kernel by hand to the SPIR-V builder** (as the decode ops were): 9,000 lines twice, and the copies drift
  with every Metal tuning change.
- **Write the kernels once in AIL and generate MSL and SPIR-V** (the `--accel` route): the kernels need pointer casts,
  SIMD-group operations, threadgroup memory and half precision, none of which the offload subset has; that is a
  language project first.
- **Descriptor sets per buffer** in place of addresses: pointer casts between views of one buffer and byte offsets
  would need one binding per view and type, and the casts in the K-quant kernels would not translate.
- **Exact division and `sqrt` with `fma`** remainders: shorter, but Vulkan does not promise a fused `fma`, and lavapipe's
  is not. **Through binary64**: needs `shaderFloat64`, which Intel Arc lacks, and is 1/64 rate on consumer NVIDIA.
- **Emulating 32-lane SIMD groups on narrower subgroups** with threadgroup memory: barriers in the kernels' divergent
  paths make it unsafe, and every production GPU offers 32 or 64. (Kept out of every device but lavapipe, where the
  order of execution is known; see Consequences.)
