# 1569. `rows_iq4_nl`, `rows_iq4_xs` and their sums: the non-linear 4-bit GGUF blocks

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-12
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); kksimp/ail#2270, for ail-llm's IQ4_NL and IQ4_XS files
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.69](../spec/04-types.md)
- **Relates to:** [ADR 1500](1500-rows-q5-0-mxfp4.md) (amends its MXFP4 fold), [ADR 1336](1336-bytes-gguf-block-sums.md), [ADR 1344](1344-block-q-multi-token.md)

## Context

IQ4_XS is one of the most used 4-bit GGUF formats (and IQ4_NL its plain form), for dense models and for the experts of
mixture-of-experts files. ail-llm had no integer kernel for them: it widened each row to floats and called `dot`. On 4
cloud x86-64 cores an IQ4_XS OLMoE-1B-7B decoded 0.31 tokens a second, 70 times slower than llama.cpp's 20.8.

Both formats are 32 weights a block, each `kvalues[nibble]` (a fixed table of 16 signed bytes from -127 to 113) times one
scale a block, so a block's sum against `i8` activations is an exact integer, as for MXFP4. IQ4_NL's scale is a half;
IQ4_XS packs eight blocks in a 136-byte super-block with one half and a 6-bit scale a block, `d * (ls - 32)`.

## Decision

Add `ys.rows_iq4_nl`, `ys.rows_iq4_xs`, `out.sums_iq4_nl` and `out.sums_iq4_xs` with the contracts of `rows_q4_0`
(type.bytes.33) and `sums_q4_0` (type.bytes.25), as kinds 9 and 10 of the paths of ADR 1500 (`bq_run_at`, `bmq_run`,
`rows_q`; compiler/rt/native/bq_iq4.ail). An IQ4_XS row is `17 * nb` bytes and `nb` must be a multiple of 8 (a new trap
text says so). New row kernels:

- x86-64 (AVX2, `rt.vec_qnl`, `rt.vec_qxs`): the loop of `rt.vec_qmx`. `vpshufb` of the table by the nibbles gives the
  signed weights; `vpmaddubsw` of `|x|` (`vpabsb`, 0 to 128 unsigned) by the weights with `x`'s sign (`vpsignb`) is
  exact, since a weight is at least -127 and so never overflows when negated, and a pair is at most 2 * 128 * 127.
  IQ4_XS runs a super-block a pass as two runs of four blocks.
- ARM64 with `sdot` (`rt.vec_qnl_dp`, `rt.vec_qxs_dp`): one `tbl` a half block and one `sdot`. Without `sdot` the AIL
  definitions run.

MXFP4's one-token fold moves into the assembled `vec_fold_q` too (modes 3 and 4: modes 0 and 1 with the scale built from
the exponent byte as the bits of a double, `(e + 895) << 52`), which ADR 1500 left for later: its AIL loop was 13% of an
MXFP4 mixture's decode in ail-llm (OLMoE, x86-64), and a matrix now takes 728 us against 821. `bq_moe_fold1` is gone.

The one-token IQ4_NL fold is `vec_fold_q` (its `d` is a half at the block's start, as Q4_0's). IQ4_XS's has its own loop
(`bq_iq4_fold1`) reading the super-block's half and scale bytes once for its eight blocks. Several tokens use the AIL
definition of the block sums (`bmq_iq4`) and the general fold, as Q5_0 and MXFP4 do.

Timing (4 cloud x86-64 cores, one token, 3,072 x 3,072 in 96 blocks a row, best of two rounds of 50): Q4_0 832 us,
MXFP4 821 us, IQ4_NL 765 us, IQ4_XS 1,029 us a matrix.

## Amendment 2026-12-12: `rows_iq4_xs_k`

ail-llm's 8-bit mode packs a K-quant's activations with one scale a super-block of 256 (as llama.cpp's CPU products pack
them, Q8_K), so a super-block's eight sums stay integers and the fold runs once a super-block. IQ4_XS took one scale a
block of 32 and a fold a block, and its prompts ran at a third of llama.cpp's on x86-64 AVX2 (40 against 120 tokens a
second, 1.5B, 4 threads). `rows_iq4_xs_k` is IQ4_XS under `rows_q4_k`'s contract: each block's sum times `ls - 32` added
exactly into `sumi`, then `acc = acc + sx * (d * sumi)` once a super-block. It runs on the one-pass kernels of the
Q8_0 lanes family (`vec_rq8xk`: AVX-VNNI, AVX512-VNNI, AVX2 and ARM64 `sdot`, the block sums made as `vec_rq8x` makes
them), one token in four lanes; `rxsk_def` (rt/native/rows_xsk.ail) is the definition. A new method rather than a mode of
`rows_iq4_xs`: its `sx` and its numbers differ, and the caller chooses them.

## Consequences

- `tests/native/run/bytes_rows_iq4.ail` checks the sums for every remainder of the four-block loop (IQ4_NL 1 to 13
  blocks, IQ4_XS 8 to 40) and the rows for one and three planes, 1 to 16 tokens and odd and even rows, against loops
  written from the formats' definitions, with activations of -128 and every IQ4_XS scale. Same output on x86-64 and on
  ARM64 (qemu, with `sdot`). `bytes_iq4_trap.ail` and `bytes_iq4_rows_trap.ail` check the traps.
- `tests/native/run/bytes_rows_iq4k.ail` checks `rows_iq4_xs_k` against a loop written from its definition: one token,
  4 to 16 lanes with fewer tokens than lanes, one chunk of rows and several, a row of 40 super-blocks, extreme bytes.
- IQ4_XS one token still costs about 1.2 times Q4_0: its fold is an AIL loop. Multi-token kernels (as `rt.vec_mq40`) are
  left until ail-llm's prompt timing asks for them.

## Rejected alternatives

- **Widening the weights and activations to 16 bits (`vpmovsxbw`, `vpmaddwd`).** Exact too, but twice the instructions a
  block; the sign trick is exact for these tables.
- **`vpsignb` of the activations by the weights (llama.cpp's form).** An activation of -128 (a digit plane of the exact
  mode) wraps when negated; signing the weights instead never wraps.
- **The offset form of MXFP4 (`kvalues + 127`, unsigned).** Pairs of 240 * 128 saturate `vpmaddubsw`.
- **Reading IQ4_XS as eight IQ4_NL blocks with converted scales at load.** It needs a second copy of the weights, which
  is what the mixture-of-experts files cannot afford.
