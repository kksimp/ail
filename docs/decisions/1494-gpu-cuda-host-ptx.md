# 1494. `std.gpu` on NVIDIA: a CUDA driver host and a SPIR-V to PTX translator

- **Status:** Accepted (slice 1: the `ffi.load.1` alternatives; slice 2: the CUDA host and the translator; slice 5: the `--accel` offload)
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, ADR 0076); the designer asked for full CUDA support written in AIL (2026-12-04)
- **Topic:** GPU; FFI
- **Spec rules:** std.gpu.58 ([std-gpu.md](../spec/std-gpu.md), with slice 2); `ffi.load.1` amended ([14-ffi.md](../spec/14-ffi.md))
- **Extends:** [ADR 1354](1354-gpu-vulkan-spirv-linux.md), [ADR 1319](1319-gpu-metal-host.md), [ADR 1322](1322-accel-capability-offload.md), [ADR 0431](0431-extern-c-fn-and-dynamic-loading.md)

## Context

The designer wants AIL programs to use NVIDIA GPUs through CUDA, with the whole path in AIL. `std.gpu` has a Metal host
(MSL text) and a Vulkan host (SPIR-V words built in `std/gpu/gpu.ail`, ADR 1354). Vulkan already runs on NVIDIA, but
CUDA is the vendor's own path: it reaches device memory, streams and warp operations without a Vulkan layer, and it is
what NVIDIA users expect. The targets are Linux and Windows on x86-64 (ADR 0004: macOS has no NVIDIA driver).

Constraints: no external compiler in the product (ADR 0010), so no `nvcc`, NVRTC or CUDA toolkit at build or run time;
no copying from llama.cpp or other projects. The CUDA *driver* (`libcuda.so.1`, `nvcuda.dll`), installed with every
NVIDIA display driver, is the system's GPU interface, as `Metal.framework` and `libvulkan.so.1` are; its JIT turns PTX
(NVIDIA's documented virtual assembly) into machine code, as Metal compiles MSL at run time.

## Options considered

### Option A: translate the SPIR-V std.gpu already builds into PTX (chosen)
A translator in AIL reads the words of a SPIR-V module of the shape `spv_begin`/`spv_finish` make (one `main`, storage
buffers at bindings 0.., one push-constant block of 32-bit words, workgroup memory, structured control flow) and writes
PTX text: SSA ids become virtual registers, `OpPhi` becomes moves at the end of each predecessor, branches become `bra`,
buffers become `.param .u64` pointers, push constants `.param .u32`, workgroup arrays `.shared`, `OpControlBarrier`
`bar.sync 0`, atomics `atom.global`.
- **Pros:** every kernel is written once and serves Vulkan and CUDA; the kernels' exactness is already tested against
  the CPU (lavapipe), so a CUDA mismatch is a translator bug, found by the same tests; the work of porting the Metal-only
  kernels to SPIR-V (issue #2166) pays twice.
- **Cons:** one more layer between a kernel and the machine; PTX features with no SPIR-V form in the builder (warp
  shuffles) need a builder op first.

### Option B: a third kernel set written directly as PTX
- **Pros:** every PTX feature at hand.
- **Cons:** each kernel three times (MSL, SPIR-V, PTX), each checked on its own; the opposite of no double work (ADR 0865).

### Option C: run CUDA through Vulkan only
- **Cons:** not what was asked; no CUDA driver features.

## Decision

1. **`ffi.load.1` alternatives (slice 1).** A library string may list alternatives separated by `|`; each is tried in
   order by the existing rules and the first that loads wins. `extern c "libcuda.so.1|nvcuda.dll" fn cuInit(...)` is then
   one declaration for Linux and Windows. It is in its own runtime function (`ffi_open_alts`), and it lets the Vulkan host
   name `"libvulkan.so.1|vulkan-1.dll"` (issue #2166). No grammar change: the string was already any string.
2. **CUDA host (slice 2, std.gpu.58).** `gpu.open_cuda()` opens device 0 through the driver API (`cuInit`, `cuDeviceGet`,
   `cuDevicePrimaryCtxRetain`, `cuModuleLoadData`, `cuModuleGetFunction`, `cuLaunchKernel`, `cuCtxSynchronize`) and gives
   the same `Device`, `Buffer`, `Pipeline`, `Job` and `run_all` as Metal and Vulkan; a `Device` of this host has a
   non-zero `cu`. Buffers start as page-locked host memory mapped into the device (the shape of Vulkan's host-visible
   buffers), so every existing read and write of a buffer works unchanged. Jobs run in order on one stream, which gives
   the "a dispatch sees what the ones before it wrote" of std.gpu.7. The thread number is the SPIR-V kernels'
   `(ctaid.x + ctaid.y * 32768) * local + tid.x`.
3. **Translator (slice 2).** A module of its own, `std.gpu.ptx`, with no import of `std.gpu`, so it is tested on any host
   by comparing its text with goldens; the run on a GPU is the proof. `quant_pipeline` and `decode_pipeline` serve CUDA by
   translating their SPIR-V.
4. **Later slices, each its own PR:** device-local memory for weights (`upload`, `map_range`) with a staging copy;
   `gpu.open()` preferring CUDA where an NVIDIA device is present, once the kernels match the CPU on the RTX 3070; the
   Metal-only kernels (`std.gpu.token`, `layer`, `kquant`) as SPIR-V ports shared with Vulkan; warp-level reductions;
   the `--accel` `par` offload, `gpu.Vec` and `Vec.put` through a CUDA arm of the runtime's offload host.

## Rejected alternatives

- **NVRTC or `nvcc`:** an external compiler (ADR 0010), and the toolkit is not on users' machines.
- **A host chosen by `cfg`-style conditional declarations:** new syntax.
- **Calling through `cuGetProcAddress` pointers:** AIL cannot call a C function pointer, and adding that is a language change.
- **A separate CUDA std module holding `Device` arms:** `std.gpu` would import it and it would import `std.gpu` back
  (ADR 1354's reason); only the translator, which needs no `std.gpu` type, is its own module.

## Consequences

The CPU stays the reference: a CUDA kernel must give the CPU's integers bit for bit, and the decode ops the CPU's binary64
bits, as on Vulkan. The tests open CUDA where it exists and stop early elsewhere, so the Mac and Linux gates (no NVIDIA
device) check the translator's text only; the RTX 3070 on Evas-PC runs them for real before each CUDA PR is called ready.

## Amendment 2026-12-04 (slice 2 measured)

On an RTX 3070 (driver 610.88), under WSL2 Ubuntu 24.04 and native Windows 11, `AIL_GPU=cuda` opened the card and
`std_gpu_cuda`, `std_gpu_u4i8`, `std_gpu_quant` and `std_gpu_ops` matched their goldens (WSL2 also `std_gpu_rw`,
`std_gpu_batch`, `std_gpu_chain`), so the translated integer kernels and binary64 decode ops give the CPU's results there.
All 13 translated kernels assemble with the toolkit's `ptxas -arch=sm_86` (used only to check, never by the product). Speed
is not measured yet: buffers are still host memory mapped over PCIe.

## Amendment 2026-12-04 (slice 3: device memory)

CUDA buffers are device memory (`cuMemAlloc`), written and read with `cuMemcpyHtoD` / `cuMemcpyDtoH`; `AIL_CUDA_MAPPED=1`
keeps page-locked host memory for comparison. `tools/gpu/cuda/bench.ail` on the RTX 3070 (peak about 448 GB/s), one token,
16 chained jobs, sums equal to the CPU's in every row:

| kernel | Windows, device memory | WSL2, device memory | WSL2, mapped host memory | CPU (Windows) |
|---|---|---|---|---|
| Q4_0 head 151,936 x 1536 | 448 us (293 GB/s) | 461 us | 8,960 us | 12,952 us |
| Q8_0 head | 684 us (362 GB/s) | 699 us | 18,306 us | 19,114 us |
| Q4_K head | 400 us (328 GB/s) | 410 us | 129,137 us | 10,482 us |
| Q4_0 MLP 8,960 x 1536 | 31 us | 95 us | 636 us | 486 us |
| Q4_K MLP | 52 us | 126 us | 3,389 us | 746 us |

Mapped memory is 10 to 300 times slower, so device memory is the only default. Small matrices pay a fixed cost per launch,
three times larger under WSL2 than on Windows.

## Amendment 2026-12-04 (slice 5: the `--accel` offload and `gpu.Vec`)

The offloaded comprehension (ADR 1496's SPIR-V module) runs on CUDA too. The translator takes those modules: 64-bit
integers, `GlobalInvocationId`, signed division and remainder, the float comparisons, `LogicalEqual`, `SAbs`, `FMin`,
`SMin`, `FMax`, `SMax` and unreachable blocks. The PTX is made at build time and travels in the kernel's source string
as a block comment (`/* ptx:` .. `*/`) before the SPIR-V line, so `rt.gpu_begin` keeps its signature and Metal and Vulkan
ignore it. The compiler imports no std module, so `compiler/ptx/ptx.ail` is a copy of `std/gpu/ptx.ail` written by
`tools/gpu/gen-ptx.py`, which the docs gate runs with `--check`; the translator is still written once. The runtime's
device steps get a CUDA arm (`compiler/rt/native/gpu_cu.ail`) that `gpu_init` tries before Vulkan. Its buffers are
device memory with a page-locked host copy: `gpu_contents` copies back what a launch wrote and marks the host copy, and a
launch sends a marked copy first, so kept lists and `bytes` cross PCIe once. `tools/gpu/cuda/run.sh` and `run.ps1` run
the eight offload and `gpu.Vec` cases on the device. Rejected: translating at run time in the runtime (the translator in
every offloading program, and the runtime cannot import a std module); mapped host memory (slice 3's measurements).

## Amendment 2026-12-04 (slice 6: std.gpu's MSL kernels on CUDA)

ADR 1501 translates std.gpu's MSL kernels to SPIR-V for Vulkan. On a CUDA device that SPIR-V goes on through the
translator, so `quant`, `kquant`, `decode`, `layer` and `token` run on NVIDIA with no third kernel set. The translator
adds what those modules use: `PhysicalStorageBuffer` pointers from `OpConvertUToPtr`, 8- and 16-bit integers and half
floats in `.b16` registers (8-bit values only through conversions and bitcasts), function-scope structs and arrays, and
any variable indexed at run time, in `.local` memory, the workgroup size from specialization constant 0 (`%ntid.x`, no
`.reqntid`), clustered subgroup reductions and shuffles as `shfl.sync`, bitcasts between a scalar and a vector of
narrower components, `OpDot`, `UMulExtended` and `SMulExtended`, and the GLSL.std.450 rounding, minimum, maximum,
clamp, exponential, logarithm, power, sine, cosine, reciprocal square root, mix and bit-find instructions. All 197
kernels of the modules translate. The transcendental functions use the hardware's approximate instructions (`ex2`,
`lg2`, `sin`, `cos`, `rsqrt`); Metal's fast math is the same class, so results stay within the modules' test tolerances.
A job passes one parameter, the device address of its argument block (ADR 1501's layout); the host packs all of a
command's blocks into one upload, in device memory kept between commands.

ptxas, unlike a Vulkan driver, does not unroll a small loop over a thread's array and keep the array in registers: the
K-quant products ran from `.local` memory, the vocabulary head ten times slower than on Vulkan on the same card.
`std.gpu.msl` therefore does what Metal's compiler does: a `for` loop with constant bounds, at most 16 trips and a body
that never assigns its index or leaves early is unrolled with the index a constant; an integer declaration with a
constant initializer that nothing after it assigns, and a constant by-value argument, are that constant; a pointer
parameter the body never steps stays a value. The operations and their order do not change, so results keep their bits.
The translator folds integer arithmetic on constants and keeps a function variable in registers unless an access chain
indexes it at run time. ail-llm's decode on the RTX 3070 went from 17.6 to 56 tokens a second (Vulkan: 36). Rejected:
unrolling in the translator (it would clone SPIR-V blocks; the source level is simpler and Vulkan sees the same shape).

Rejected: a CUDA-specific MSL front end (two translators of one language); exact
`exp` and `log` sequences (slower, and no kernel needs more than Metal's precision).

## Amendment 2026-12-05 (vector loads)

The translator wrote every vector access one component at a time, so a `uint4` weight load of the stream product
(`gemv_s`) was four 32-bit loads and a `half4` activation load four 16-bit ones; ptxas does not merge them, since it cannot
prove the alignment. An `OpLoad` or `OpStore` of a 2- or 4-lane vector of 8- to 64-bit numbers, at most 16 bytes, whose
`Aligned` operand is at least its size (Metal's vector types are aligned to their size, and `std.gpu.msl` writes that
alignment) is now one `ld.v2`/`ld.v4` or `st.v2`/`st.v4`; a `packed_*` access (aligned to its component) stays one a lane.
On `ptxas -arch=sm_86` (checking only) `gemv_s` becomes `LDG.E.128` weight loads and `LDG.E.64` activation loads, and all
197 kernels of the modules still assemble (40 of them use vector accesses). The values and their order do not change.
Rejected: merging adjacent scalar loads in the translator (needs alignment proofs SPIR-V does not carry).

## Amendment 2026-12-05 (launch timing)

`AIL_GPU_CU_TIMING=1` makes `run_all` on CUDA print the CPU time to launch its jobs, the device time between CUDA events
recorded before the first and after the last, and the wall time; `2` adds each job's device time. A decode token is
about 340 launches through `cuLaunchKernel` on Windows, so this tells launch-bound tokens from kernel-bound ones before
work goes into either (kksimp/ail#2166). Diagnostic only; nothing changes without the variable.

## Amendment 2026-12-06 (graph replay)

Measured on the RTX 3070 (Windows, seed 12.05a, `AIL_GPU_CU_TIMING=2`, GGUF 1.5B, `--gpu-token stdh`): a decode token
is 311 jobs, launched in 10.6 to 23.7 ms of CPU while the device ran 10.8 to 21.8 ms, so the device waited on
`cuLaunchKernel` (tens of microseconds a call on Windows, more with the CPU busy), and `Decoder.profile` read launch
cost as kernel cost. A `run_all` whose jobs are all translated kernels and whose shape (the arena's address, each job's
kernel, threads, threadgroup width and argument size) equals the last run's is now captured once on a non-blocking
stream into a CUDA graph and each later run of that shape is one `cuGraphLaunch` after its argument blocks are copied.
`std.gpu.token`'s plan reads the position from `posb` (ADR 1460), so every token has one shape below position 640 and
another above it. A new shape drops the graph and runs launch by launch; a refused capture turns graphs off for the
device; `AIL_CUDA_GRAPH=0` turns them off. Rejected: updating kernel-node parameters per run (`cuGraphExecKernelNodeSetParams`;
the parameters do not change), and graphs for the SPIR-V kernels with by-value constants (their constants change).
