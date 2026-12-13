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

## Amendment 2026-12-13: `rows_q4_1` and `rows_q5_1`

- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)), for ail-llm's Q4_1 and Q5_1 files.

ail-llm ran Q4_1 and Q5_1 as a Q4_0 or Q5_0 copy of every row plus a table of the blocks' `(d, m)` halves, about twice
the file in memory, the offset term a second `dot` a row. The two formats differ from Q4_0 and Q5_0 only by the offset
`m` a block, and `m` times the block's sum of the token's float inputs is one multiply-add a block and token, so they
read in place.

`ys.rows_q4_1` and `ys.rows_q5_1` (kinds 13 and 14 of `rows_q`) write weight `j` as `h * (2 * q - K) + c` with
`h = 0.5 * d`, `c = (K / 2) * d + m` and `K` 15 or 31: the centred integers `2 * q - K` are exact, the block sum `v` is an
exact integer for every `i8` activation, and the offset meets `cx`, which for these two kinds is each block's sum of the
token's inputs before rounding (ail-llm's `X`), not a correction term. Each row and token adds
`acc = acc + (h * (sx * v) + c * cx)` in block order, unfused. Several tokens (4 to 16 lanes; one token is padded to four)
run on the one-pass lanes kernels of `rows_q8f` (`vec_rq41`, `vec_rq51`): AVX-VNNI, AVX512-VNNI and AVX2 (`vpmaddubsw`
of the unsigned `q`, `v = 2 * sum(q * x) - K * sum(x)` with `sum(x)` from a prepass) on x86-64 and `sdot` of `2 * q - K`
on ARM64. One token of four rows or more runs on the fused one-token kernels (`rt.vec_rows4q8_q41`, `_q51` and their AVX2
forms; ARM64 `sdot`): each row's weights made in place as the signed bytes `2 * q - K` (a table lookup of the nibble;
Q5_1 adds 32 where the fifth bit is set), so the block sum is Q4_0's loop, and the fold above. Elsewhere `rq41_def` runs.

`tests/native/run/bytes_rows_q41.ail` checks 1 to 16 tokens in 1, 4, 8 and 16 lanes, odd row counts, more rows than a
kernel call takes, activations of -128 and `d` and `m` of mixed signs against the loop written from the definition: the
same output with AVX512-VNNI, AVX2 (`AIL_VNNI=0`), the definition (`AIL_CPU_GEMM=0`, `AIL_ROWS4=0`) and ARM64 under qemu.
In ail-llm's 8-bit mode (4 cloud x86-64 threads, a 1.5B) a Q4_1 file's 97-token prompt went from 24 to 39 tok/s and its
decode from 21 to 23; Q5_1 24 to 44 and 17.6 to 18.8.

Rejected: **`m` folded into `cx` by the caller** (`cx = m * X` a row): `cx` is a block and token number shared by every
row, and `m` differs a row. **Rows as Q4_0 or Q5_0 rows plus a second `dot` of the halves** (ail-llm's present form):
two passes over a copy of the weights.
