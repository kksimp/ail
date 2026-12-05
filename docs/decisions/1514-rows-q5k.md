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
- A fused kernel for several tokens of Q5_K is left for later if ail-llm's prompts on `Q5_K_M` files show it matters.

## Rejected alternatives

- **A `kind` argument on `rows_q4_k`.** The format would be a number in every call; a name says it.
- **`rows4q5_def` alone, with no new kernel.** It was measured: 1,349 us against 1,327 us for the AIL loop. The `sums_q5_k`
  kernel is the cost, not the fold.
