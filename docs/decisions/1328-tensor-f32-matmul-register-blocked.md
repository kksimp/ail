# 1328. `Tensor[f32].matmul`: a register-blocked x86-64 kernel

- **Status:** Accepted
- **Date:** 2026-11-28
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority (kksimp/ail#1598); this is ask 1 and 2 of kksimp/ail#1630
- **Topic:** 17 — Standard library
- **Spec rules:** [std.tensor.7](../spec/17-std.md) (unchanged: same order, same bits)
- **Relates to:** [ADR 0329](0329-std-tensor-kernels-and-dispatch.md), [ADR 0815](0815-native-tensors.md), [ADR 0875](0875-packed-f32-tensors.md), [ADR 0005](0005-x86-64-baseline-v3.md)

## Context

An `f32` matrix product ran as one `vec_mm32` per row of the result: for every `p`, one broadcast of `a(i, p)`, a
load and multiply of a row of `b`, and a load, add and store of the row of `c`. The result row went through memory
on every pass, so the loop was bound by loads and stores, not by the vector unit. ail-llm's prefill multiplies a
1536 x 1536 weight matrix by a block of 128 tokens, and ran 4x under what std.tensor.7's order allows. That order
(every element adds its products for `p` from 0 up, one multiply and one add each, no fused multiply-add) is a chain
per element, but the vector unit runs many elements' chains side by side, so the order costs nothing in a kernel
that keeps the sums in registers.

## Decision

- **`rt.vec_mm32b(c, a, b, n, k, m)`** (`compiler/x64/kernels.ail`) computes `m` rows of the product. Four rows by
  sixteen columns of `c` stay in `ymm0..ymm7` across the whole `p` loop, which stores nothing; each pass loads the
  two halves of `b(p, j..j + 16)` once for the four rows and broadcasts `a(i, p)` once per row. Every element
  still starts at 0.0 and gets one rounded multiply and one rounded add per `p`, in order, so the bits are the
  plain loop's (`tests/native/run/tensor_matmul_f32_blocked.ail` compares 443 shapes, with signed zeros,
  infinities and NaNs, against the loop written out).
- **Tails.** The `n mod 16` last columns go through `vmaskmovps` (lanes past `n` neither load nor store, so nothing
  is read or written outside the tensors); the `m mod 4` last rows run one at a time with the same code.
- **Callers.** `tensor_matmul` and the task chunk of `tensor_par` call it for a range of rows; the thread split is
  unchanged. The AIL body of `vec_mm32b` calls `vec_mm32` per row, so ARM64 (which assembles `vec_mm32` with sixteen
  columns of one row in registers) and any target without the kernel are unchanged.
- No syntax, no new std function, no spec change.

## Measurements

Cloud Xeon at 2.1 GHz (4 cores, AVX2), `tools/perfbench/micro/matmul32.ail`, best of five, GMAC/s; "base" is main
cdb9660a. The C reference is the same blocking written with intrinsics (`-O2 -mavx2`, multiply then add): 16.6 on one
core, so the kernel is at what this machine's two vector ports allow (8 multiplies and 8 adds of eight lanes per
pass over 64 multiply-adds; at 2.1 GHz that is about 17 GMAC/s). The 25 GMAC/s of #1630 needs the clock of the
machine it was measured on (about 3.7 GHz there).

| Shape | base 1 core | new 1 core | base 4 cores | new 4 cores |
|---|---|---|---|---|
| 1536x1536 * 1536x128 | 5.0 | 16.2 | 19.2 | 44.2 |
| 1536x1536 * 1536x127 | 4.3 | 15.7 | 16.5 | 51.2 |
| 1536x1536 * 1536x8 | 1.8 | 9.6 | 7.7 | 21.7 |
| 255x1000 * 1000x33 | | 12.2 | 11.0 | 25.4 |
| 7x300 * 300x100 | | 12.3 | 4.3 | 11.2 |
| 256x1536 * 1536x1 | | 1.35 | 0.63 | 2.5 |
| 1024x1024 * 1024x1024 | | 5.7 | 15.3 | 18.3 |

The checksum of every result matches the base build's. ARM64 is checked for bits under qemu only; it is not faster.

## Limits and follow-ups

- **One column** (`n` = 1) has one chain per row; the speed is the add latency. Use `dot` for a single vector
  (ask 2 of #1630: documentation, the order is std.tensor.7's).
- **Large `n` with a power-of-two row length** (1024 columns) reads `b` at a stride of 4,096 bytes, which maps every
  row of the strip to the same cache sets; packing `b` panels (and blocking over `p`) would fix it, and costs
  scratch memory. ail-llm's `n` is at most 128 (stride 512 bytes), so it is left.
- **ARM64** keeps the one-row kernel. A 4 x 8 block in eight `q` registers is the same design; it needs a Mac or an
  ARM64 host to measure.
- **Asks 3 and 4 of #1630** (a `Tensor[f32]` from `bytes`, quantized rows) are separate changes.

## Rejected alternatives

- **Fused multiply-add.** It would change the rounding (std.tensor.7 defines one rounded product and one rounded
  sum) and, per ADR 1316, is slower on a running sum.
- **A different summation order** (several partial sums per element, as `dot` uses): breaks the plain-loop bits for
  no gain, since the chains of different elements already fill the pipeline.
- **A cache block over `p` now.** At ail-llm's shapes the strip of `b` (1536 x 64 bytes) stays in L2 and the kernel
  already meets the C reference; it is added only with packing.

## Amendment 2026-12-19: packed panels for wide products

- **`rt.vec_mm32t(blk)`** (`compiler/x64/kernels_mm32t.ail`) runs a 6 x 16 tile of `c` in `ymm0..ymm11` over packed
  operands: `mm32_blocked` (`compiler/rt/native/tensor.ail`) copies `b` into 16-column panels (zero padded) for
  each block of 256 `p` and `a` into tiles of six rows, in blocks of 96 rows, then calls the kernel once per panel.
  Each later `p` block loads the partial sums from `c` and adds on, so every element still gets one rounded multiply
  and one rounded add per `p`, in order: the bits are std.tensor.7's (`tests/native/run/tensor_matmul_f32_packed.ail`).
  Packing fixes the 4,096-byte stride above. The AIL body of `vec_mm32t` is the same loop on the packed layouts.
- **Gate.** Packing costs a copy of both operands, which only pays with 256+ columns, 24+ rows per task chunk and
  depth 64+; anything smaller (ail-llm's 128-token blocks among them) keeps `vec_mm32b`. ARM64 is unchanged.
- **Measured** (cloud Xeon 2.1 GHz, 4 cores, AVX2, GMAC/s, two runs each, main 80078fc9 vs this change): the
  `matmul32.ail` shapes under the gate are unchanged within noise (1536x1536 * 1536x128: 65-69 vs 72-75);
  1024x1024 * 1024x1024: 25-30 vs 45-47; 1024x768 * 768x2304: 32 vs 63; 3444x768 * 768x768: 47 vs 76;
  512x2048 * 2048x768: 39 vs 61. Same checksums. Fused multiply-add in the kernel measured no faster on this box
  and changes bits, so it stays out.
