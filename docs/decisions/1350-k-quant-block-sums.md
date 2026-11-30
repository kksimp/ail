# 1350. `sums_q6_k`, `sums_q5_k`, `sums_q3_k`, `sums_q2_k` and the matching `block_*`: the block sums of the remaining GGUF K formats

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed and "run any model" a priority (kksimp/ail#1698 items 5 and 7)
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.34](../spec/04-types.md), [type.bytes.35](../spec/04-types.md)
- **Relates to:** [ADR 1336](1336-bytes-gguf-block-sums.md), [ADR 1344](1344-block-q-multi-token.md)

## Context

ail-llm unpacks a Q6_K tensor at load to 8.5 bits a weight (613 MiB on a Q4_K_M file against 56 MiB for the MLX directory) and
runs two kernel passes, because only Q4_0, Q8_0 and Q4_K have block-sum kernels. Q5_K, Q3_K and Q2_K files do not load at all.

## Decision

- The pair of ADRs 1336 and 1344 for four more formats, on a `List[int]`: `out.sums_FMT(w, x)` for a row and
  `out.block_FMT(w, xt, nb, r0, r1)` for a block of tokens, FMT one of `q6_k`, `q5_k`, `q3_k`, `q2_k`. Weights are read in place
  from the file's bytes as `ggml` lays them out; nothing is unpacked or copied. Scales are not applied (the caller's float
  epilogue, as before).
- **Q6_K (210 bytes) and Q3_K (110 bytes): 16 integers a super-block**, `sum(weight * x)` for each group of 16 weights, the weight
  being `q - 32` (Q6_K) or the 2-bit value minus 4 where the `hmask` bit is clear (Q3_K), the scale being a per-group `i8`/6-bit
  number the caller multiplies in, as the issue asked.
- **Q5_K (176 bytes) and Q2_K (84 bytes): two integers a super-block**, `sumi` and `summs` as Q4_K, because their scales and
  mins are small integers that fold into the integer sums exactly: `d * sumi - dmin * summs`. Q5_K is Q4_K plus the fifth bit
  from `qh` (sub-blocks of 32, scales as Q4_K); Q2_K groups are 16 weights with a 4-bit scale and 4-bit min a group.
- The multi-token sums equal the single-token sums lane by lane, as ADR 1344. Traps are those of ADRs 1336 and 1344 under the new
  rule IDs. One definition (`bk_block` in `compiler/rt/native/bdot_q.ail`) serves the row and the block forms.
- Checked against the loops of `ggml`'s `dequantize_row_*` written out in `tests/native/run/bytes_kquants.ail` (weights decoded one at a
  time, sums by their definition) and against an independent Python port for fixed blocks. Experimental in 0.3; no new syntax.
- Kernels: the AIL definitions run everywhere. `rt.vec_q6k` and `rt.vec_mq6k` (the 4, 8 and 16 token Q6_K block) have AVX2 kernels
  (`compiler/x64/kernels_q6k.ail`), and `rt.vec_q6k_dp` and `rt.vec_mq6k_dp` `sdot` kernels for ARM64 with the dot product
  instructions (`compiler/a64/kernels_q6k.ail`, chosen by `dotprod_ok` as ADR 1344 does), the AVX2 ones checked bit for bit against the definition here, the ARM64 ones on the Mac gate.
  Q3_K has AVX2 row and block kernels (`compiler/x64/kernels_kq.ail`); Q5_K and Q2_K have AVX2 kernels that weight the group sums by the scales and mins and give `sumi` and `summs`
  directly (an AIL fold was 5 to 8 GMAC/s; the kernels reach about 50 GMAC/s at 16 tokens). The same three have `sdot` kernels for ARM64
  (`compiler/a64/kernels_kq.ail`). ARM64 without `sdot` runs the AIL definitions (correct, slower); no speed target here.
  `tools/perfbench/micro/block_kq_floor.ail` exits 1 when a block kernel takes over 6 times `block_q4_k`'s time, which the scalar AIL definitions do (200 times or more).

## Rejected alternatives

- **Sums with the scales applied in the kernel for Q6_K and Q3_K.** Their scales are signed per-group numbers and the issue
  asks for the group sums; item 2 of #1698 (a float fold) is a separate step that needs these sums as they are.
- **One shape (16 sums) for all four.** Q5_K and Q2_K carry mins; two integers hold everything exactly and match Q4_K's
  consumer code.
- **Unpacking at load.** It is the 613 MiB footprint this replaces.
