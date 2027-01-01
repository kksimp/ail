# 1495. `std.gpu` on Windows and discrete GPUs: Vulkan through `vulkan-1.dll`, weights in device memory

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** the designer asked for AMD GPUs on Windows (2026-12-04); the route and the rest AI (delegated, ADR 0076)
- **Topic:** GPU
- **Spec rules:** std.gpu.59 ([std-gpu.md](../spec/std-gpu.md))
- **Extends:** [ADR 1354](1354-gpu-vulkan-spirv-linux.md); uses [ADR 1494](1494-gpu-cuda-host-ptx.md) (`|` in an `extern c` library); kksimp/ail#2166 parts 1 and 2

## Context

The designer wants AIL's GPU work on AMD GPUs on Windows, and there is no AMD hardware to test on. ADR 1354 put a
Vulkan host and an in-house SPIR-V emitter in `std.gpu` for Linux and listed Windows and device memory for discrete
GPUs as not done. ail-llm needs both on Windows (kksimp/ail#2166): a discrete card reading weights from host memory
over PCIe (about 25 GB/s) is slower than the CPU, against about 450 GB/s from its own memory.

## Decision

**Route: Vulkan compute with AIL's own SPIR-V.** Every AMD, NVIDIA and Intel driver for Windows installs the Vulkan
loader `vulkan-1.dll`, so a program needs no SDK to build or run. The externs name `"libvulkan.so.1|vulkan-1.dll"`
(ADR 1494's alternatives); `gpu.open()` takes the Vulkan host on Windows (`OS` is `Windows_NT`), and the loader
check looks for `%SystemRoot%\System32\vulkan-1.dll` so a host without one gets a `GpuError`, not a trap. Vulkan's
structures have the same layout on Windows x64 as on Linux x64 (fixed-width fields, 64-bit handles), so the host is
the same code.

**Weights in device memory.** On a discrete GPU (`VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU`) `upload`, `upload_range`
and `map_range` make a buffer in device memory the host does not map, zero it with `vkCmdFillBuffer`, and fill it
from a mapped staging buffer with `vkCmdCopyBuffer`, 64 MiB at a time, with a barrier from the transfer to compute
reads; reads back copy the other way, after a barrier from compute writes. Such a `Buffer` has `base` 0 and carries
the device's state block (`vk`), which routes `put_range`, `take` and the typed reads and writes to the staging
copy, so callers do not change. `Device.buffer` stays host-visible: it is what programs write per token and read
back, where a submit per access would cost more than the bus. `Device.force_local()` selects the device-memory path
on any Vulkan device, so lavapipe tests it.

**Memory types for AMD cards without Resizable BAR.** These expose a 256 MiB heap that is both device-local and
host-visible. ADR 1354 took the first type that was both, so a few large buffers would exhaust that heap. A mapped
buffer now prefers device-local host-visible memory only where its heap is at least 1 GiB (Resizable BAR, an
integrated GPU, lavapipe), then host memory, then the small window; a type whose allocation fails for lack of room is
passed over for the next.

**Testing without AMD hardware.** Kernels assume no subgroup width (AMD runs 64 on GCN and 32 or 64 on RDNA) and use
workgroups of 64. Every test runs under the Khronos validation layer (core, synchronization, and best practices with
the AMD checks) on lavapipe in the cloud and on the RTX 3070's Vulkan driver, and compares every result with the CPU's
bit for bit. Those catch the API misuse a stricter driver rejects; an AMD driver itself is first met in a user's run.

## Rejected alternatives

- **HIP / ROCm:** on Windows the HIP SDK is a separate install, supports a short list of Radeon cards, and HIP kernels
  are compiled by AMD's clang (ADR 0010: no external backend). AMD only.
- **Direct3D 12 compute with DXIL:** a DXIL shader must be validated and signed by `dxil.dll`, a closed tool; Windows only.
- **OpenCL:** AMD's Windows OpenCL takes SPIR-V only as an extension, unevenly, and has no advantage over Vulkan.
- **Every buffer in device memory on a discrete GPU:** the per-token inputs and results would each cost a submit and
  a wait; the host writes those through the mapped memory directly.
- **A Windows rule in `ffi.load.3` that also tries `NAME-1.dll`:** ADR 1494's `|` alternatives already say it in the
  declaration, where a reader sees it.
- **Sub-allocating buffers from large blocks:** the validation layer's best-practices check suggests it, and drivers
  limit allocations (4096 on many Windows drivers), but ail-llm makes a few hundred buffers; later if a model needs it.

## Consequences

`tests/cases/std_gpu_vk_local.ail` runs the integer product from device memory (forced), a stacked matrix filled by
`put_range`, and an upload larger than one staging buffer, against the CPU. Not done here: kernel-only scratch
buffers (a KV cache) in device memory, which needs an API ail-llm asks for; `std.gpu.token`'s whole-token plans and
subgroup kernels on Vulkan (kksimp/ail#2166 part 3); the `par` offload on Vulkan (ADR 1496). Real-GPU speed is first
measured on the RTX 3070 through Vulkan.

## Amendment 2026-12-05 (issue 2319: reads and submits on a discrete GPU)

On the RTX 3070 under Windows a mapped `dev.buffer` lands in Resizable BAR device memory, which the CPU maps
write-combined and uncached: reading 304k words of head logits back took 38 ms against 0.45 ms on CUDA, and each submit
made and freed a buffer for its argument blocks (std.gpu.61). Now:

- A mapped buffer whose memory type is `DEVICE_LOCAL` without `HOST_CACHED` is read through a device copy into a staging
  buffer of `HOST_VISIBLE | HOST_COHERENT | HOST_CACHED` host memory (the best such type), kept in the device's state
  block and grown to a power of two. Device-memory buffers (`upload`) read through the same staging buffer instead of a
  new one per read. Writes stay direct: write-combined stores are fast.
- The argument blocks of a submit's translated kernels go in one mapped buffer kept in the state block and grown to a
  power of two, as the CUDA host already keeps its arena; a submit waits for its kernels, so the next one reuses it.
- `force_local` also reads mapped buffers through the staging copy, so `std_gpu_vk_local` covers the path on lavapipe,
  whose one memory type is cached.

The GPU still reads those buffers at device speed; only the CPU's reads move. Rejected: `HOST_CACHED` host memory for
every mapped buffer (kernels would read activations and caches over PCIe); streaming loads (`MOVNTDQA`) from the
write-combined window (no such intrinsic in AIL, and still several times slower than a device copy).

## Amendment 2026-12-07 (issue 2319: per-run host cost and a Vulkan profile)

A decode token of `std.gpu.token` is one `run_all` of about 300 translated kernels, each recorded as a pipeline bind,
a push constant, a dispatch and a barrier, plus a command buffer and descriptor pool made and freed every run. CUDA
replays the same run as a graph (ADR 1494). Now on Vulkan:

- A run whose jobs are all translated kernels (std.gpu.61) and whose shape matches the previous such run (the argument
  buffer and its device address, and per job the kernel, threads, threadgroup width and argument block size) writes its
  argument blocks into the kept arena and submits the command buffer recorded for that shape again. The commands only
  name pipelines and arena offsets, so a new shape is the only thing that needs recording. `AIL_VK_REPLAY=0` turns it
  off for comparison.
- `AIL_GPU_VK_TIMING=1|2` prints the record, submit, device (timestamp queries) and wall time of a run, and with `2`
  each job's device time, as `AIL_GPU_CU_TIMING` does on CUDA, so the RTX 3070 shows whether Vulkan's gap to CUDA is
  host time or kernels.

Rejected: secondary command buffers per job (still a bind and dispatch recorded per job); keeping several shapes (a
decode token has one, and the shape changes with the attention length only).
`tests/cases/std_gpu_vk_replay.ail` checks replayed runs with new constants and buffers, and a new shape, against the CPU.

## Amendment 2027-01-01 (small reads, device memory for caches)

A language model reads one token number a step. Through the cached copy that was a second submission and wait a step.

- Reads of at most 1,024 bytes of a mapped device-memory buffer are made in place (about 35 us at the 30 MB/s measured for
  issue 2319; a submission alone costs about 60 us on the same card).
- `Device.weight_buffer` is public: the API for kernel-only buffers this ADR left open. On a card whose mapped window is
  small, `dev.buffer` takes host memory, and a model that repacks its weights with a kernel would read them over PCIe.

`std_gpu_vk_local.ail` checks both on any Vulkan device with `force_local`. Rejected: a second buffer kind in cached host
memory for results, as kernels would write it over PCIe and programs would choose between three kinds.
