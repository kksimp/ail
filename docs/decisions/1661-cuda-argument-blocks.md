# 1661. CUDA: arguments in a block for every kernel, graphs for every run, staged copies

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** GPU
- **Spec rules:** std.gpu.58 ([std-gpu.md](../spec/std-gpu.md))
- **Amends:** [ADR 1494](1494-gpu-cuda-host-ptx.md)

## Context

kksimp/ail#2881: a mixture-of-experts step on an RTX 3070 under WSL2 is about 680 products of a few megabytes in 32
`run_all` calls, and each job costs about 0.25 ms. The launches take as long as the device time around them, so the
device waits for the CPU. A run that repeats a shape is one `cuGraphLaunch` instead, but only for kernels translated from
MSL (std.gpu.61): the SPIR-V kernels of `quant_pipeline` and `decode_pipeline` took their buffers and constants as launch
parameters, which a captured graph freezes, so any run with one of them was launched job by job. One graph was kept, so
runs whose shapes take turns (a layer runs as many jobs as experts were picked) never replayed either. And a
`cuMemcpyHtoD` of pageable memory waits for the device before it copies.

## Decision

1. `ptx.from_spirv_block(words, cc)` translates a kernel whose one parameter is the address of its argument block, in the
   layout the MSL kernels' blocks have: the thread count (the last push constant) in the first 8 bytes, the buffers'
   addresses, then the other constants. The constants are loaded once, before the body. The CUDA host makes all its
   SPIR-V kernels this way, so every run can be captured and replayed. `from_spirv_for` keeps by-value parameters, which
   the `--accel` offload uses.
2. A CUDA device keeps 32 graphs by default (`AIL_GPU_REPLAY_SLOTS`, now up to 64). The illegal address that had kept
   the default at 1 was the missing wait between the copy of the blocks and the graph, added for kksimp/ail#2508. Vulkan
   keeps its default of 1.
3. A graph's shape names each kernel by a number of its pipeline, not by its address, which the driver may give to a new
   kernel after a release.
4. Copies to a device buffer are staged in 16 MiB of page-locked memory and moved by `cuMemcpyHtoDAsync` on the legacy
   stream, which the jobs already follow; reads come back through the same memory. When it is full, the copy waits for
   the device. One task at a time copies on a device. A copy of at most 64 KiB with nothing in flight stays a plain
   `cuMemcpyHtoD`: it has nothing to wait for, and starts sooner.
5. The host's own part of a run makes no `mem.alloc` a job (kksimp/ail#2872). `ptr_at` read each pointer back from a word
   it allocated and freed, and a freed block's addresses stay reserved (unsafe.ptr.6), so writing the argument blocks
   made system calls for every word: 8 us a job of an MSL kernel and 25 us a SPIR-V one on Linux with a driver that does
   nothing, against 0.3 us now. It is `mem.null().offset(a)`; every host of `std.gpu` uses it.

`AIL_CUDA_BLOCK=0`, `AIL_CUDA_STAGE=0` and `AIL_GPU_REPLAY_SLOTS=1` switch the parts off for measuring;
`tools/gpu/cuda/moebench.ail` has the issue's shape. `AIL_GPU_CU_TIMING=3` times replayed runs (the CPU's preparation, the launch, the device), and
`tools/gpu/cuda/dispatch.ail` the cost of one more dispatch (kksimp/ail#2872).

## Rejected alternatives

- **Reusing the argument blocks of a run with the same jobs (asked in kksimp/ail#2872):** it needs a comparison of every
  buffer and constant, which costs about what writing them does.
- **`cuGraphExecKernelNodeSetParams` on each node of a graph with by-value parameters:** one driver call a job before
  each launch, the cost the graph is there to remove.
- **`cuMemHostRegister` on the program's own memory:** registering costs more than the copy for a few megabytes, and the
  collector may free the memory while the copy runs.
- **A public staging buffer the program fills itself:** every program would have to manage it to get a fast copy.
