# 1567. `ys.rows_q3_k` and `ys.rows_q2_k`: fused Q3_K and Q2_K rows

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-12
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's call of 2026-11-28 that ail-llm gets fast pure-AIL primitives with the exact path kept
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.67](../spec/04-types.md)
- **Relates to:** [ADR 1350](1350-k-quant-block-sums.md), [ADR 1452](1452-rows-q4k-fused.md), [ADR 1453](1453-rows-q6k.md), [ADR 1514](1514-rows-q5k.md)

(The ADR and rule numbers are provisional; the integrator assigns the final ones.)

## Context

Q3_K and Q2_K are most rows of the small `Q3_K_M` and `Q2_K` files. ail-llm runs them by `sums_q3_k` / `sums_q2_k` a row and
a fold in AIL. On a cloud x86-64 core (AVX-VNNI), one token of an 8,960 x 1,536 matrix took 5,232 us for Q3_K and 1,326 us
for Q2_K, against 387 us for the fused Q4_K kernel; a 1.5B `Q3_K_M` model decoded at a third of llama.cpp's CPU speed.

## Decision

Add `ys.rows_q3_k` and `ys.rows_q2_k(w, xt, sx, cx, nb, r0, r1)` for one token of one or three digit planes. Q3_K takes
`rows_q6_k`'s arguments and fold (one `sx` a group of 16, `cx` with one plane), Q2_K those of `rows_q5_k` (one `sx` a
super-block, `d * sumi - dmin * summs`), so a caller switches by name.

- Four rows at a time in `rt.vec_rows4q3_1/_3` and `rt.vec_rows4q2_1/_3`: x86-64 with AVX-VNNI, with `_1a/_3a` AVX2 forms
  where it is missing; ARM64 with `sdot`. Q3_K's third bit is put in from `hmask` before the products and four times the
  group's input sum taken off after; Q2_K's mins are a second product of the scales' high nibbles with the group sums.
- The rest of the rows and other CPUs run `rows4q3_def` / `rows4q2_def` over the `sums_*` kernels. Control words and
  scratch live in `rows_scratch`, so nothing is allocated after `rows_room` (ADR 1469).

Measured on the cloud x86-64 core, 8,960 x 1,536, one plane: Q3_K 5,232 to 953 us, Q2_K 1,326 to about 800 us. In ail-llm
a 1.5B `Q3_K_M` model went from 7.8 to 25-28 tokens a second with `--act 8` (llama.cpp CPU 24.0 on the same box). ARM64 was
checked under qemu only; the M2 timing is the integrator's gate job.

## Consequences

- `tests/native/run/bytes_rows_q3k.ail`: 288 cases (both formats, one and three planes, 2 to 16 tokens in lanes, noise and extreme bytes, 1 to 5
  super-blocks, 1 to 33 rows) against `sums_q3_k` / `sums_q2_k` with the folds written out. Same results on x86-64 with
  VNNI, with `AIL_VNNI=0`, with `AIL_ROWS4=0`, and on ARM64 under qemu.
- Several tokens of one plane (drafts, prompt blocks in ail-llm's 8-bit mode) are taken in the lanes of `block_i8`. Q3_K
  takes each token's plane out of the lanes and runs its rows on the one-token kernel, the rows of a call staying in cache;
  Q2_K runs `block_q2_k`'s kernel once for all the tokens and folds in token lanes (`rt.vec_fold_q2kk`, `vec_fold_q4kk`
  with Q2_K's layout), which took a 56-token prompt from 33 to 42-45 tokens a second.
  `block_q3_k` / `block_q2_k` and a fold in AIL cost 2.8 times a one-token pass for two tokens before the fold; with this
  a 1.5B `Q2_K` model decodes at 27.4-27.8 tokens a second with drafts against 18.0-18.5 before (28.8 without drafts),
  and its 56-token prompt at 33 against 22. A kernel that unpacks the weights once for all the tokens is left for later
  (Q3_K: amendment of 2026-12-12 below).
- Three planes in lanes (the exact mode's prompt blocks) still go through the block kernels.

## Amendment 2026-12-12: Q3_K tokens in lanes in one pass

Decided by: AI (delegated, ADR 0076). Q3_K with 2 to 16 tokens of one plane in 4 to 16 lanes now runs `vec_rq3k`
(compiler/rt/native/rows_q3kf.ail): `vec_rq6k`'s one-pass form (ADR 1453's kernel files) on the 110-byte super-block. Each
row's weights are unpacked once for all the tokens, a group's sums start at the negated `4 * sum(x)` so they are
`sum((q - 4) * x)`, and the fold `acc = acc + s * (sx * v + cx)` runs group by group in the definition's order, so each token
has the bits it gives alone.

- x86-64 (compiler/x64/kernels_rq3k.ail): `rq6k_group` as it is (VNNI, `_dz`, and the AVX2 `_a2` form: a weight is at most
  7, so every word sum is exact), `rq3k_row` (the unpacking of `q3r_weights`) and `rq3k_scales` (that of `q3r_unpack`).
- ARM64 with `sdot` (compiler/a64/kernels_rq3k.ail): the weights as signed bytes `q - 4`, `sdot` by element, each group's
  scale unpacked in scalar code, the fold of `rq6k_group`.
- `AIL_CPU_GEMM=0` and `AIL_ROWS4=0` keep one token at a time.

Measured (cloud x86-64, one core, 8,960 x 1,536, 16 tokens): 16.9 ms a token at a time, 6.4 ms with AVX-VNNI, 7.1 ms with
AVX2 (`AIL_VNNI=0`). `bytes_rows_q3k` (288 cases) gives the same results on x86-64 with VNNI and `AIL_VNNI=0` and on ARM64
under qemu; with the mask of 3 changed on purpose in the ARM64 kernel, 48 cases (the ones in 4 to 16 lanes) differed, so
the kernel runs there. The M2 timing is the integrator's gate job.

Rejected at the time: Q2_K in the same pass (it already folded in token lanes from one `block_q2_k` pass; done in the
Q2_K amendment below).

## Rejected alternatives

- **A `kind` argument on one method.** The format would be a number in every call; a name says it (as in ADR 1514).
- **Q2_K by `vpmulld` a pair of groups.** Measured no faster than the `sums_q2_k` path; `vpmaddubsw` against the scales
  and `vpdpwssd` into a row's accumulators is what made it pay.

## Amendment 2026-12-12: Q2_K tokens in lanes in one pass

Decided by: AI (delegated, ADR 0076). Q2_K with 2 to 16 tokens of one plane in 4 to 16 lanes now runs `vec_rq2k`
(compiler/rt/native/rows_q2kf.ail), the one-pass form of `vec_rq4k` and `vec_rq5k` on the 84-byte super-block of 16 groups
of 16: each row's weights are unpacked once for all the tokens, `sumi` and `summs` are made as `block_q2_k` makes them, and
`acc = acc + sx * (d * sumi - dmin * summs)` runs super-block by super-block as `vec_fold_q2kk` does, so the bits are those
of the two-pass path.

- x86-64 (compiler/x64/kernels_rq2k.ail): `qs` unpacked to bytes in column order, a group's four column groups by
  `vpdpbusd` (VNNI, `_dz`) or `vpmaddubsw` pairs added in words (AVX2 `_a2`: a word is at most 3,072), weighed by the scale;
  `summs` a `vpmaddwd` a pair of groups against activation sums made once a super-block; the fold of `rq4k_fold`.
- ARM64 with `sdot` (compiler/a64/kernels_rq2k.ail): a group's weights multiplied by its scale as bytes (`mul`, at most 45),
  `sdot` by element straight into `sumi`, `sdot` against the min in every byte into `summs`, the fold of `vec_rq5k`.
- `AIL_CPU_GEMM=0` and `AIL_ROWS4=0` keep the two-pass path.

Measured (cloud x86-64, one core, 8,960 x 1,536, best of 40): 16 tokens 4.2 ms on the two-pass path, 3.1 ms with
AVX-VNNI or AVX2; ail-llm's `Q2_K` file (half its time in Q3_K rows) `--act 8` 33-token prompt 56-60 to 59-66 tok/s, logits
byte-identical. `bytes_rows_q3k` gives the same results on x86-64 with VNNI and `AIL_VNNI=0` and on ARM64 under qemu; with the
0x03 mask changed on purpose (x86-64) or a wrong `mul` encoding (ARM64), 40 cases differed, so both kernels run.

Rejected: on x86-64 multiplying each weight by its scale as it is unpacked (`vpmullw` of byte pairs, exact since 45 < 256)
so all 64 column groups `vpdpbusd` straight into `sumi`, as ARM64 does: 5 to 8% slower here, the unpacking a row costing more
than the per-group `vpmulld` it saves.

