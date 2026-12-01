# 1448. A fast float mode for the 4-bit GPU product (std.gpu.52)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer set the target of 10 ms a token
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.52](../spec/std-gpu.md)
- **Relates to:** [ADR 1369](1369-gpu-f32-profile.md), [ADR 1427](1427-one-digit-pack-correction.md), [ADR 1438](1438-std-gpu-token-decoder.md)

## Context

The integer product (`u4i8`) packs the activations to digits, sums integers and folds, in an order every host shares. On the M2 it
is most of a token (23.69 ms chunked at position 255), and it has three passes of work (pack, sums, fold) where the memory
floor is one read of the 0.77 GB of weights (7.7 ms at 100 GB/s). The usual way to run a 4-bit model on a GPU is a
matrix-vector kernel that dequantises in registers and multiply-adds in `f16` or `f32`.

## Decision

`planes` 0: a kernel `gemv_u4f` of our own (`tools/gpu/msl/gemv.h`): a SIMD group makes 4 rows, each thread takes 16-byte
chunks of a row, keeps its 32 activations in registers for all four rows, and `simd_sum` joins the lanes. The weights are read
once, as 128-bit loads; no integer sums or folds are written. Norm, SwiGLU and the attention sum write plain `f32` vectors with
the existing kernels. It is opt-in and not bit-exact (the sums are in the GPU's order); the exact integer modes stay.

## Verification

`tools/gpu/test_gemv.cpp` runs the lane body as C++ for 32 lanes against a double-precision reference built from MLX's packing (byte j of a group holds columns 2j and 2j + 1; relative error under 1e-7 on seven shapes). `tests/cases/std_gpu_token.ail` runs a float decoder and prefill on
Metal. `tools/gpu/layer/floatbench.ail` times the three forms and compares the logits (Mac).

## Measured (M2, 1.5B shape, 28 layers, position 255, made-up weights, 62b3ec58)

| form | ms a token | max logit error / max magnitude against three digits |
|---|---|---|
| three digits (exact) | 46.46 | 0 |
| one digit (std.gpu.44) | 26.33 | 6.25e-5 |
| float (`planes` 0) | 20.49 | 3.07e-6 |

The float form is 22% faster than one digit with an error 20 times smaller, and every stage of a layer matches the exact path to about 1e-6.
It reads the weights at about 42 GB/s overall, so the memory floor (7.7 ms at 100 GB/s) is not yet reached. Top-token agreement on real
prompts is not measured here (the model path is ail-llm's).

## Shapes and half-precision activations (2026-12-01)

The sweep of `tools/gpu/layer/gemvbench.ail` (rows a SIMD group, SIMD groups, loads in flight) gave, in GB/s: head 69 (4 rows, 4 groups), gate+up 58 (4, 1), down 62 (2, 2), qkv 37 (1, 8); two chunks of loads in flight were 20 to 30% slower and 8 rows the slowest. `planes` -1 reads the activations as halves, a whole 64-column group a lane (the product lane's kernel, which reached 81 GB/s on the head). Re-measured with weights centred on zero (4ef0435f, M2, 28 layers, position 255, all forms pick the same token):

| form | ms a token | max logit error / max magnitude against three digits |
|---|---|---|
| three digits | 46.40 | 0 |
| one digit | 26.40 | 5.38e-3 |
| float, f32 activations | 20.31 | 9.52e-5 |
| float, half activations | 17.94 | 2.08e-4 |

An earlier run's made-up weights overflowed half precision (NaN logits, so its comparison meant nothing). Half's stage errors reach 3.3e-4 at the q, k, v product. Half is 25 times closer to exact than one digit and 12% faster than f32 activations; it stays opt-in until a real model's top-token agreement is measured.

## Rejected alternatives

- A `half` accumulate: the sums of 1536 to 8960 products lose digits; `f16` stays an option for the activations later.
- Reading the weights as `uchar` loads: eight times the load instructions for the same bytes.
- Making it the default: its bits differ from the CPU's.

## Correction (2026-12-01)

The first version assumed the integer kernels' layout (low nibbles the first half of a group's columns). That layout belongs to the packed
activations, which the packing writes even columns first; the weight bytes are MLX's own (low nibble the even column). A Metal run showed
the error at the first product. The kernel now reads 32 consecutive activations and pairs the even ones with the low nibbles.
