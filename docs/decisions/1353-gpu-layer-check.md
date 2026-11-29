# 1353. A whole layer on the GPU checked against the CPU: device packing, binary64 attention, replayed plans

- **Status:** Accepted (slice 1)
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** GPU
- **Spec rules:** std.gpu.17, std.gpu.18 ([std-gpu.md](../spec/std-gpu.md)); std.gpu.19 to std.gpu.21 are reserved for this ADR's speed work
- **Extends:** [ADR 1349](1349-gpu-integer-kernels.md), [ADR 1351](1351-gpu-exact-decode.md)

## Context

ADR 1349 gives the integer product and ADR 1351 the exact ops, each tested alone. Nothing ran them as one layer, and
wiring one showed two gaps: a product's inputs were still packed on the CPU (a read back after every RMSNorm,
attention and SwiGLU), and attention only read a half-precision cache while ail-llm's default cache is binary64. A
Metal run is one job at a time on one Mac, so a layout or constant mistake found there costs a round trip.

## Decision

- `std.gpu.layer` (`gpulayer`) adds `pack` (std.gpu.17): the scale and sum of each group and the three signed base-256
  digit planes in `block_i8` layout, written by the device from a buffer of doubles in the CPU's order of operations
  (`x.round()` is exact: truncate, compare the exact remainder with a half). It also adds `kv_append64` and `attn64`
  (std.gpu.18) for a binary64 cache, position-major as ADR 1351's half-precision one. The kernels are
  `tools/gpu/msl/layer.h`; `tools/gpu/gen_layer_msl.py` writes them, with `sf64.h` and `ops.h`, into `std/gpu/layer.ail`.
- `tools/gpu/layer/layer.ail` builds one pre-norm layer as a **plan**: a list of buffers and dispatches (kernel name,
  buffers, constants, threads, threadgroup size), 30 dispatches with no read back. It computes the same layer in AIL
  `float` and records 15 vectors (every op's output and both cache rows) as the plan's expectations. `check` runs the
  plan on Metal with the pipelines of `std.gpu`, `std.gpu.ops` and `std.gpu.layer`; `dump` writes it to a file.
- `tools/gpu/layer/replay.cpp` runs a dumped plan with the same kernel sources compiled as C++, one OS thread a thread of a
  threadgroup, and compares the expectations. So the plan Metal runs (layouts, constants, thread counts, order) is
  checked in the cloud before it reaches the Mac; only Metal's own compile and execution remain for the Mac run.
  `tools/gpu/layer/run.sh` does both. `bench` times a model-sized layer (1536 wide, 12 heads, 8960 MLP) an op and whole.
- The CPU layer is written from the formulas (the comments of `ops.h` and `layer.h`), not copied from ail-llm, which is
  AGPL-3.0.

## Rejected alternatives

- **Pack on the CPU and upload:** one wait and two copies for each of the four packings of a layer, which is the cost
  ADR 1351 set out to remove.
- **A layer test only in `tests/cases`:** it prints `ok` where there is no Metal, so the cloud gate would check nothing.
  `tests/cases/std_gpu_layer.ail` still covers the new kernels alone on a Mac.
- **Reading the `.h` files at run time in the tool:** the tool would not test the strings that ship in std.
- **A Metal emulator for the cloud:** the kernels already compile as C++; a 150-line replay of named kernels is enough.

## Consequences

Checked in the cloud: five small shapes (head sizes 16, 20 and 32, 0 to 70 cached positions, both caches) and the
model-sized layer with both caches, every vector equal. Not checked: that the MSL compiles and gives the same bits on
Metal, and all timings; the Mac run decides the speed work (parallel softmax sum, SIMD-group reductions, RMSNorm) for
std.gpu.19 on. Not done: the 8-bit activation packing, bfloat16 cosines of a real model file, a GGUF layer. The replay
writes `block_u4i8`'s sum out in C++ since that kernel is an AIL string (ADR 1349).
