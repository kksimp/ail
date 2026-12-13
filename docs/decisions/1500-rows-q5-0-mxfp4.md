# 1500. `rows_q5_0`, `rows_mxfp4` and their sums: the block formats of mixture-of-experts GGUF files

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); kksimp/ail#2270, filed for ail-llm's mixture-of-experts files
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.61](../spec/04-types.md)
- **Relates to:** [ADR 1336](1336-bytes-gguf-block-sums.md), [ADR 1344](1344-block-q-multi-token.md), [ADR 1346](1346-rows-fold-kernels.md)

## Context

ail-llm runs mixture-of-experts GGUF files. Most of a token's time there goes to the rows of its picked experts, and two
block formats those files use had no integer kernel: MXFP4 (GGUF type 39, the experts of OpenAI's open-weight models) and
Q5_0 (the 3-D expert tensors of Qwen1.5-MoE and DeepSeek-V2-Lite). ail-llm widened each row to floats and called `dot`,
which is exact but slow; widening Q5_0 experts to Q8_0 up front needs a copy of the file and ran out of memory on a 32 GB
PC.

Both formats are 32 weights a block, each a small integer times one scale a block, so the block's sum against `i8`
activations is an exact integer, as for Q4_0: Q5_0 weights are `q - 16` (a nibble and a fifth bit, -16 to 15), MXFP4 weights
are `kvalues[nibble]` (the E2M1 values doubled, -12 to 12) with the scale `2^(e - 128)` from an exponent byte.

## Decision

Add `ys.rows_q5_0` and `ys.rows_mxfp4` with the contract of `rows_q4_0` (type.bytes.33: lanes, `sx` and `cx`, `r0..r1`,
terms added in order, unfused) and `out.sums_q5_0` and `out.sums_mxfp4` with that of `sums_q4_0` (type.bytes.25). MXFP4's
block scale `2^(e - 128)` stands where `d` stands; it is a normal double for every `e`, so the fold is exact to the same
rounding as Q4_0's.

They run as kinds 7 and 8 of the existing paths (`bq_run_at`, `bmq_run`, `rows_q`), with new row kernels:

- x86-64 (AVX2, `rt.vec_q50`, `rt.vec_qmx`): the loop of `rt.vec_q40`. Q5_0 spreads `qh` to bytes with `vpshufb`, tests
  the bits with `vpand` and `vpcmpeqb`, and subtracts `16 * x` where the bit is clear; MXFP4 maps nibbles by `vpshufb`
  to `kvalues + 12` (unsigned for `vpmaddubsw`) and subtracts `12 * x`.
- ARM64 with `sdot` (`rt.vec_q50_dp`, `rt.vec_qmx_dp`): the weights become signed bytes (`tbl`, `cmtst`, `bic`, `sub`
  for Q5_0; one `tbl` for MXFP4) and one `sdot` a half block. Without `sdot` the AIL definitions run.

The one-token Q5_0 fold is `vec_fold_q` (its `d` is a half, as Q4_0's). MXFP4's has its own short loop
(`bq_moe_fold1`), since the fold kernel reads a half. Several tokens use the AIL definition of the block sums
(`bmq_moe`) and the general fold.

Timing (4 cloud x86-64 cores, one thread, one token, 2,880 x 2,880 in 90 blocks a row, best of two rounds of 50):
Q4_0 615 us, Q5_0 646 us, MXFP4 622 us a matrix. The two formats now cost what Q4_0 costs.

## Consequences

- `tests/native/run/bytes_rows_qmoe.ail` checks the sums for every remainder of the four-block loop (1 to 13 blocks) and
  the rows for one and three planes, 1 to 16 tokens and odd and even rows, against loops written from the formats'
  definitions; MXFP4 blocks include `e` 0 and 255. Same output on x86-64 and on ARM64 (qemu, with `sdot`).
  `bytes_qmoe_trap.ail` checks the trap.
- Prefill of several tokens through these formats uses the AIL block sums; `sdot` and `vpdpbusd` multi-token kernels
  (as `rt.vec_mq40`) are left until ail-llm's timing asks for them.

## Rejected alternatives

- **Widening Q5_0 and MXFP4 to Q8_0 at load.** It needs a second copy of the experts in memory, which is what failed on
  the 32 GB PC, and doubles the bytes read a token.
- **One generic "lookup table" kernel taking the table as an argument.** The two formats differ in layout (Q5_0's fifth
  bits), and a fixed table in a register costs nothing; a third format would get its own kind.
- **A new mode in the assembled `vec_fold_q` for the exponent byte.** The AIL loop for one token already brought MXFP4 to
  Q4_0's time, so the change to the shared fold kernels is not worth its risk now. Done later, measured, in [ADR 1569](1569-rows-iq4-nl-iq4-xs.md).
- **Signed `vpsignb` products on x86-64.** `vpsignb` of an activation of -128 overflows; the offset form is exact for
  every `i8`.
