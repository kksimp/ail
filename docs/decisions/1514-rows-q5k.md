# 1514. `ys.rows_q5_k`: fused Q5_K rows for Q5_K_M files

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's call of 2026-11-28 that ail-llm gets fast pure-AIL primitives with the exact path kept
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.62](../spec/04-types.md)
- **Relates to:** [ADR 1350](1350-k-quant-block-sums.md), [ADR 1452](1452-rows-q4k-fused.md), [ADR 1453](1453-rows-q6k.md), [ADR 1469](1469-rows-q4k-planes.md)

## Context

Issue 2093 asked for several-token forms of `rows_q4_k` and `rows_q6_k` (landed in PRs 2088 and 2136) and, at lower
priority, a fused one-token form for Q5_K, which most rows of a `Q5_K_M` file use. Without it ail-llm calls `sums_q5_k` a row
and folds in AIL: 8,960 x 1,536 one token took 1,384 us on a cloud x86-64 core, against 387 us for `rows_q4_k`'s fused
kernel on the same shape.

## Decision

Add `ys.rows_q5_k(w, xt, sx, cx, nb, r0, r1)`, `rows_q4_k` for Q5_K's 176-byte super-blocks, with the shapes `rows_q4_k`
takes (one token of one or three planes, or tokens in `block_i8` lanes) and the same fold, so a caller switches by name.

- One token: four rows at a time in `rt.vec_rows4q5_1` / `rt.vec_rows4q5_3`, the fused Q4_K kernels with the fifth bit of
  each weight taken from `qh` before the products (x86-64 with AVX-VNNI, ARM64 with `sdot`); the rest of the rows and other
  CPUs run `rows4q5_def` over the `sums_q5_k` kernels. Control words and scratch live in `rows_scratch`, so nothing is
  allocated after `rows_room` (ADR 1469).
- Tokens in lanes: the block kernels of `block_q5_k` and the Q4_K fold of `rows_q`.

Measured on a cloud x86-64 core, 8,960 x 1,536, one plane: 1,384 us (`sums_q5_k` and the fold in AIL) to 719 us. On ARM64
the kernel was checked under qemu only; the M2 timing is the integrator's gate job.

## Consequences

- `tests/native/run/bytes_rows_q5k.ail`: 240 cases (one plane, three planes, 2 to 16 tokens; noise and extreme bytes; 1 to
  5 super-blocks; 1 to 33 rows) against `sums_q5_k` with the fold written out. Same results on x86-64 with VNNI, under
  `qemu-x86_64 -cpu Haswell` (no kernel), and on ARM64 under qemu with and without `AIL_ROWS4=0`.
- A fused kernel for several tokens of Q5_K is left for later if ail-llm's prompts on `Q5_K_M` files show it matters (done:
  amendment of 2026-12-12 below).

## Amendment 2026-12-12: several tokens in one pass

Decided by: AI (delegated, ADR 0076). ail-llm's prompt blocks on `Q5_K_M` ran each token through the one-token kernel,
because the lanes path (the `block_q5_k` kernels, then the fold) was slower than that: 16 tokens of 8,960 x 1,536 took
11.1 ms against 3.3 ms for Q4_K's one-pass `vec_rq4k` (cloud x86-64, one core). `rows_q5_k` with 2 to 16 tokens of one
plane in 4 to 16 lanes now goes to `rows_q5kf` (compiler/rt/native/rows_q5kf.ail): `vec_rq5k` makes a chunk's sums and folds
them super-block by super-block into the row's `tw` doubles, as `vec_rq4k` does, so the 64-bit sums are never stored.

- x86-64 (compiler/x64/kernels_rq5k.ail): `vec_rq4k`'s frame, activation sums, scales and fold; the super-block is unpacked
  to bytes with the fifth bit from `qh` (`vpsrlw`, `vpand`, `vpsllw`, `vpor`). VNNI and AVX512-VNNI (`_dz`) take
  `rq4k_pair` as it is. The AVX2 form (`_a2`) adds four column groups' `vpmaddubsw` pairs in words, not eight: a weight is
  at most 31, so a pair is at most 7,936 and eight would leave a word.
- ARM64 with `sdot` (compiler/a64/kernels_rq5k.ail): `vec_mq4k_dp`'s sums (`sdot` by element, `mla` by the scale, `sdot`
  against the min in every byte) with the fifth bit shifted into bit 4 of each weight byte, then the fold in doubles
  (`sxtl`, `scvtf`) per two tokens.
- `AIL_CPU_GEMM=0` and `AIL_ROWS4=0` keep the old path; the bits are the same either way.

Measured (cloud x86-64, one core, 8,960 x 1,536, 16 tokens): 11.1 ms to 3.6 ms with AVX-VNNI, 3.9 ms with AVX2
(`AIL_VNNI=0`). `bytes_rows_q5k` (240 cases) gives the same results on x86-64 with VNNI and with `AIL_VNNI=0`, and on ARM64
under qemu; a mask changed on purpose in the ARM64 kernel made 128 cases differ, so the kernel runs there. The M2 timing is
the integrator's gate job.

Rejected: converting the Q5_K weights to Q8_0 and using the Q8_0 lanes kernels (the conversion costs as much as the dot,
measured for Q5_0 and IQ4_NL before `rows_qx_one`); a kind argument on `vec_rq4k` (a new kernel name keeps each kernel's definition one AIL
body and leaves `vec_rq4k`'s code as it is).

## Rejected alternatives

- **A `kind` argument on `rows_q4_k`.** The format would be a number in every call; a name says it.
- **`rows4q5_def` alone, with no new kernel.** It was measured: 1,349 us against 1,327 us for the AIL loop. The `sums_q5_k`
  kernel is the cost, not the fold.
