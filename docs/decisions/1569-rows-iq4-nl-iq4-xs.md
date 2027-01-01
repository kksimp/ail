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

## Amendment 2027-01-01: three rows a load in `rows_iq4_xs_k`'s AVX2 kernel

Without AVX-VNNI each product needs the activations and their `|x|`, so a row pair made three 32-byte loads for two
products a token group and the loads, not the multiplies, held the loop back. `rxsk_runs3`
(compiler/x64/kernels_rxsk3.ail) runs three rows a pass on the same two loads, decodes 24 rows' super-blocks into a
buffer before any product, makes a super-block's eight `ls - 32` at once in one register (they were eight scalar
sequences), and reads the activations from a copy that starts a cache line. It takes 16 tokens as well as runs of 16,
with any number of rows. The operations on each float are the same in the same order, so the results are the same bits.

Timing (cloud x86-64, `AIL_VNNI=0`, one thread, 256 x 1,536, two builds in turn): 16 tokens 44 to 54.5 GMAC/s, 128 tokens
53 to 59. A 1.5B model's 493-token prompt (ail-llm, paired runs): 1.30 times as fast at 4 threads, 1.17 at one.

Rejected: weights times `ls - 32` as words against activations as words (`vpmaddwd` alone): half the loop's speed here.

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

## Amendment 2026-12-12: one Q4_0 token in the same fused kernels

Decided by: AI (delegated, ADR 0076). One token of one plane of `rows_q4_0` (type.bytes.33) now takes `rows_qx_one`
too: `rt.vec_rows4q8_q4` (x86-64 AVX-VNNI, `_q4a` AVX2; ARM64 `sdot`) is IQ4_NL's loop with the table `-8 .. 7`, so a
Q4_0 weight, its nibble less 8, is one table lookup; the half at the block's start, four rows at a time, the one to three
rows left by the two-step path, the fold `acc = acc + d * (sx * v + cx)` as before, so the bits stay. Before, one Q4_0
token ran `sums` and a separate fold (or `rows_u4i8`), about 40% of llama.cpp's speed at one thread.

Measured (cloud x86-64, ail-llm 1.5B Q4_0, `--act 8`, ail-llm calling `rows_q4_0` for one plane as it does for Q8_0):
decode 4.4 to 10.4-10.8 tokens/s at 1 thread (llama.cpp 10.5) and 11.3 to 31-32 at 4 (llama.cpp 35.6). `bytes_rows`,
`bytes_rows_qx`, `bytes_rows_q8`, `kernel_keeps_floats` and `kernel_sums_defined` give the same results with AVX-VNNI,
with AVX2 (`AIL_VNNI=0`) and on ARM64 under qemu; with the table changed on purpose one case differs on each.

Rejected: a `vpsubb` of 8 after the nibbles: one more instruction where the lookup already exists for IQ4_NL.

The x86-64 Q4_0 block-sum kernel (`rt.vec_q40`, `_dp`; the exact mode's three planes still use it) also fetches the
weights 1 KiB ahead (`prefetcht1`; found by the I-quants lane): exact-mode Q4_0 decode 1.9-2.1 to 2.3 tokens/s at 1
thread, 5.7-6.0 to 6.2-6.3 at 4. ARM64 has no such line yet: it is not measurable here (qemu), so the M2 decides.
