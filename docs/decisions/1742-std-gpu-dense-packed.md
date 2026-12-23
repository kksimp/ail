# 1742. `std.gpu.dense`: a product over weights packed once, on Metal

- **Status:** Accepted (experimental)
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 17 — Standard library; GPU
- **Spec rules:** `std.gpu.71` ([std-gpu.md](../spec/std-gpu.md))

## Context

On an M2, `dense_gemm` ([ADR 1682](1682-std-gpu-dense.md)) spends much of its time moving a step's weights and activations
through threadgroup memory, between two barriers. ail-llm swept 15 kernels over a voice converter's diffusion network (17
layers of width 768, 3,444 tokens, f16 weights; kksimp/ail#3001) with the same output from each. Whole pass:

| Kernel | ms |
|---|---|
| `dense_gemm`, 32 x 64 | 704 |
| 64 x 64, unrolled | 602 |
| 64 x 128, 8 SIMD groups, unrolled | 585 |
| packed weights, one SIMD group of 32 x 32, everything from the device | 508 |
| the same, 48 x 48 | 508 |
| packed, next step's loads first | 585 |
| packed weights, activations through threadgroup memory, 64 x 64 | 655 |

Attention is 135 ms of each pass, so the products go from about 526 ms to 333 ms.

## Decision

1. `dense.open_packed(dev, kind)` compiles two kernels, `dense_pack` and `dense_packed`; `Packed.pack` and `Packed.job` are
   their jobs. The product keeps `Product.job`'s `Shape`, bias, GELU, `add` and output placing, so a program changes two calls.
2. The packed form is strips of 32 rows; in a strip, 8 columns after another; in those, four transposed 8 x 8 fragments, each as
   32 pairs of numbers in the order of the lanes that hold them. A lane reads a fragment with one load. Rows and columns are
   filled up with zeros, so `rows` and `cols` may be any; the last columns of a token's row are read under a test, in a step of
   their own outside the loop.
3. The patterns are copied as they are, f16 or bf16, and widened in the product, as `dense_gemm` does. `half` and `split` change
   nothing: the sums are f32's.
4. Metal only. `dense.packs(dev)` is the question to ask, and `AIL_GPU_PACKED=0` answers no, so a program that asks falls
   back to the tiles without a rebuild. Off Metal `open_packed` is a `GpuError`.

5. `dense.open_packed_q8` (added 2026-12-23, kksimp/ail#2901): the same product over GGUF Q8_0 weights without widening
   them. For every 32 rows and 32 columns the packed form holds the 32 rows' scales (halves) and then the i8 in lane order,
   1,088 bytes, which is exactly what the blocks took. A lane loads its eight scales once for 32 columns and multiplies each
   pair of i8 by them as it loads it; `d` times an i8 is exact in f32. Activations are f32, where `gemm_mx`'s Q8_0 form
   (std.gpu.55) rounds them to half. Its gain over that kernel (18.5 ms a layer of the song model on the M2, 2.4 TFLOP/s) is
   not measured: the f16 packed product reached about 2.7 TFLOP/s, so a tenth is the most to expect, and
   `tools/gpu/layer/ditbench.ail` prints both. If it does not win there, `gemm_mx` stays the product to use and this one
   remains for callers that want f32 activations.

## Consequences

- A second copy of the weights: right for programs that upload or convert them, wrong for a model file mapped in place.
- Nothing here has run on a Mac from this repository. The kernel is ail-llm's (kksimp/Ail-LLM#592) with any `cols`, bf16 and the
  GELU added; those three are checked as C++ only (`tools/gpu/test_dense.sh`).

## Rejected alternatives

- **Packing on the CPU**: the job is one thread a number and keeps the weights on the device; a CPU pass would copy them twice.
- **A packed form for CUDA and Vulkan**: their fast forms are plain tiles and cooperative matrices
  ([ADR 1682](1682-std-gpu-dense.md)), which do not read fragments lane by lane. Nobody measured one.
- **Making `dense.open` pack by itself**: it reads weights where the file has them (`Shape.wat`), which is why it exists.
- **Strips of 48 rows**: the same time, and one more size to test.
- **`cols` a multiple of 8 only**, as the first version had: a trap for the caller, for one tested step.
