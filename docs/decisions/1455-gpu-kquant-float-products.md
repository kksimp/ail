# 1455. `std.gpu.kquant`: float products of GGUF Q4_K and Q6_K matrices (std.gpu.53)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer set the goal (beat llama.cpp on Metal at the same quantisation, 2026-12-01)
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.53](../spec/std-gpu.md)
- **Relates to:** [ADR 1352](1352-gpu-quant-kernels.md), [ADR 1438](1438-std-gpu-token-decoder.md)

## Context

The comparison that counts is llama.cpp and mlx-lm on the same file: a Q4_K_M model is Q4_K matrices with some in Q6_K (about a
quarter of the bytes, the head among them). `std.gpu.quant` has the K-quant blocks only as exact integer sums against `i8`
activations, which are bound by the integer math (measured: 20 to 45 GB/s), and the fast float path of the decoder reads MLX's
4-bit format only. ail-llm decides how a model runs; it needs the product as a building block.

## Decision

- A module `std.gpu.kquant` with two jobs, `q4_k` and `q6_k`, over the weights exactly as the file stores them (no repacking),
  `f32` or half activations, an optional residual added in.
- Float math: a lane dequantises its part of a block in registers and adds with FMA; `simd_sum` per row. No bit promise; the
  check is against the format's dequantised weights to `f32` rounding.
- Q4_K: a lane takes 16 bytes of a 32-byte chunk (16 weights of two sub-blocks), the scales and mins by shifts of the header
  words, and the nibbles masked in place in 16-bit words against activations scaled by powers of two once for all the rows.
  Taking the scales from a byte array indexed by the chunk was 22 to 28 % slower on the M2 (head 2.34 against 1.69 ms).
- Q6_K the same way: the 4-bit and 2-bit parts masked in place against scaled activations. Head 2.68 to 2.37 ms; for rows of
  8960 columns (down) the shifting form stays (0.160 against 0.171 ms).
- Shapes measured on the M2 (tools/gpu/kbench), with half activations: Q4_K 8 rows a SIMD group for rows up to 2048 columns,
  4 above; Q6_K 4 rows (masked) up to 2048, 2 (shifting) above; with `f32` activations Q4_K 4 and Q6_K 2. Head 151936 x 1536:
  Q4_K 1.69 ms (78 GB/s), Q6_K 2.37 ms (81 GB/s), against a read ceiling of about 83 GB/s.

## Rejected alternatives

- **Repacking K-quants into MLX's format at load**: the scales and mins of Q4_K are 6-bit products with a block's `d` and
  `dmin`; converting rounds them (no longer the file's numbers) and doubles the scale bytes.
- **Integer sums with `i8` activations (the `std.gpu.quant` form)**: exact, but ALU-bound at half the read rate.
- **More than 8 rows a SIMD group, or 8 for Q6_K**: slower (Q6_K at 8 rows: head 3.23 ms).
- **A Q6_K lane of 16 values**: 10 to 13 times slower on the M2 (down 0.87 against 0.155 ms); the scaled activations no
  longer fit in registers.

## Amendment (2026-12-01): K-quant matrices in `std.gpu.token`

`token.upload_kmat` holds a matrix as K-quant parts, each in its own format, because a Q4_K_M file stacks a Q4_K q and k with a
v that is Q6_K in some layers. Each part is its own job, writing its rows at an offset (`q4_k_at`, `q6_k_at`), rather than one
kernel that switches format inside a dispatch: the parts' best shapes differ, and the extra dispatch is a v of 256 rows in the
layers that have one. The float modes only: the integer profile's packing has no K-quant kernel.

## Amendment (2026-12-01): a whole Q4_K chunk a lane; one dispatch for q, k and v

- A Q4_K lane now takes a whole 32-byte chunk (64 weights of two sub-blocks, one header read for both) instead of 16 bytes:
  on the M2, alone, head 1.73 to 1.51 ms (87 GB/s), gate+up 0.241 to 0.209 ms, down 0.113 to 0.107. 8-byte parts were
  between the two. Shapes: 4 rows a SIMD group, 8 for rows of more than 65536 (the head).
- `q4_k_q6_k_at` runs a Q4_K part over a Q6_K part in one dispatch (each SIMD group's rows in one part), so a Q4_K_M layer's
  q, k and v are one job whatever v's format; `upload_kmat` joins adjacent parts of one format.

## Amendment (2026-12-22): the other GGUF formats

Decided by: AI (delegated, ADR 0076). `KQuant.with_formats` and `block_at` multiply Q2_K, Q3_K, Q5_K, Q8_0, Q4_0, Q4_1, Q5_0,
Q5_1, F16, BF16 and F32 matrices (`tools/gpu/msl/gemmb.h`), and `upload_kmat` takes them.

- Why: a "Q4_K_M" file is rarely only Q4_K and Q6_K. llama-quantize falls back to Q5_0 and Q8_0 where a width is not a multiple
  of 256 (960, 1152) and writes a fused q, k and v in Q5_K, so many small models could not run in `std.gpu.token` at all.
- One kernel shape for all of them, a thread a row that dequantises 32 weights at a time for up to 8 vectors, and one function
  a format. No SIMD-group operations, so it runs wherever compute does.
- Rejected: a tuned shape per format as Q4_K has, before a device shows which formats need it. The speed is not measured.
- Rejected: requantising to Q8_0 at load. It changes the weights and makes a copy.
