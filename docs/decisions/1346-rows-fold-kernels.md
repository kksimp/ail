# 1346. `ys.rows_u4i8`, `rows_q4_0`, `rows_q8_0` and `rows_q4_k`: the finished float of a row from the block kernels

- **Status:** Accepted (experimental in 0.3); amended by [ADR 1452](1452-rows-q4k-fused.md)
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority (kksimp/ail#1698 item 1, #1687; ail-llm's ranked list, item 2)
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.32](../spec/04-types.md), [type.bytes.33](../spec/04-types.md)
- **Relates to:** [ADR 1343](1343-fold-planes.md), [ADR 1333](1333-bytes-block-nibble-product.md), [ADR 1344](1344-block-q-multi-token.md)

## Context

After `block_u4i8` or `block_q*` a model runner reads the integer sums back, multiplies each group's sum with its scales
and adds the groups of a row in order: about a quarter of a decode token and four fifths of a prompt product. `fold_planes`
(ADR 1343) removed the checked reads of the digit planes but still returns the sums to AIL, which then loads two
half-precision scales a group, converts them and does the float arithmetic with bounds checks.

## Decision

- **Four methods on a `List[float]`, each pushing `(r1 - r0) * k` floats** (`k` tokens, the token the faster index) after
  the elements already there: `ys.rows_u4i8(w, sc, bi, xt, sx, cx, xs, rb, g, r0, r1)` and
  `ys.rows_q4_0 / rows_q8_0 / rows_q4_k(w, xt, sx, cx, nb, r0, r1)`. The block kernel of the matching `block_*` method runs
  a few rows at a time into a scratch list that never leaves the runtime (it stays in the first-level cache), and each row's
  groups are folded in order in `float`, one rounded multiply or add at a time, no fused multiply-add, so the bits are the
  same on x86-64 and ARM64 and the integer sums are the ones of `block_*`.
- **The expressions** are the ones ail-llm computes today. `d`, `s`, `b`, `dmin` are half-precision numbers widened
  exactly. With `cx` empty the token's three digit planes are lanes `3j..3j+2` and `v = s0 + 256 * s1 + 65536 * s2`
  (wrapping, as `fold_planes`); with `cx` the same length as `sx` one lane a token.
  - MLX, 3 planes: `acc += s * sx * v + b * xs`; 1 plane: `acc += s * (sx * v + cx) + b * xs`; `s` and `b` the two bytes
    at `2 * (row * groups + group)` of `sc` and `bi`.
  - Q4_0 and Q8_0, 3 planes: `acc += d * sx * v`; 1 plane: `acc += d * (sx * v + cx)`; `d` at the start of the block.
  - Q4_K: `acc += sx * (d * sumi - dmin * summs)`; `d` and `dmin` the first two half-precision numbers of the super-block;
    `cx` must be empty.
  - `sx`, `cx`, `xs` hold a number for each group and token, at `group * k + token`, `k = sx.len() / groups`.
- **The runtime body is AIL** in the new file `compiler/rt/native/rows.ail`, calling `rt.bblock_u4i8` and `rt.bmq_run`
  unchanged, so any kernel those dispatch to (sdot, VNNI, Metal later) is used with no change here.
- **Assembled fold, one token, MLX** (`rt.vec_fold_mlx`, new files `compiler/x64/kernels_fold.ail` and `compiler/a64/kernels_fold.ail`, AIL definition in `rows.ail`): for `k == 1` the fold of two rows at a time is assembled on x86-64 (scalar AVX, two rows interleaved) and ARM64 (scalar `fmul`/`fadd`), with the scales widened in bulk by `vec_f16w` first. Same expressions and order as the AIL fold, so the same bits (checked on both targets, odd row counts included). On x86-64 the fold costs about 35% less than the AIL fold (1 plane, 2048 rows by 48 groups: kernel 217 us, whole call 410 us against 524 us with the caller's fold); it is still about as large as the kernel. A vector fold across rows needs strided gathers of the sums and scales and measured no cheaper on paper; the remaining cost is the widening and the serial adds.
- **Assembled fold, several tokens, one plane** (`rt.vec_fold_mlxk`, same files, AIL definition in `rows.ail`; 2026-11-29): for `k >= 4` tokens
  of one plane (`cx` set) the fold of the first `4 * (k / 4)` tokens is one kernel call for the whole chunk of rows, across the token
  lanes (x86-64: `vpaddq` and `vsubpd` of 1.5 * 2^52 turn the 64-bit sums into exact doubles, four lanes in a `ymm`; ARM64: `scvtf v.2d`,
  two lanes); every multiply and add is its own `vmulpd`/`vaddpd` (`fmul`/`fadd`), so each lane has the bits of the AIL fold. The
  remaining `k % 4` tokens use the AIL fold. Measured on x86-64 (`tools/perfbench/micro/rows_fold16.ail`, 2048 rows by 24 groups, 16
  tokens, VNNI kernel): kernel 478 us, kernel plus the caller's AIL fold (sums copied to floats, terms added) 1935 us, `rows_u4i8`
  938 us, so the read-back costs 460 us against 1457 us. In ail-llm's act-8 prefill (synthetic 1.5B model, one thread, 128 tokens) it
  takes 11.9 s to 7.9 s with logits identical (the caller then asks `rows_u4i8` for each run of 16 tokens instead of `lane_sums` and
  `fold_at`).
- Slices of a variable or a field as `w`, `sc`, `bi` are read in place. Traps are listed in `type.bytes.32` and `.33`.

## Rejected alternatives

- **The scales as a table the runner passes (`List[float]`, as ail-llm's `bf` today).** Two loads from a 512 KiB table a
  group against two byte loads and an exact widening; the table is the caller's cache pressure.
- **A fold inside the assembled kernels now.** It needs the scale conversion in assembly for two targets and would clash
  with the sdot and VNNI kernel work going on in the same files; the fold reads sums that are hot in cache. Left for a
  follow-up if profiles ask.
- **Returning the sums as before and a separate fold** (`fold_planes` generalised): the caller keeps the sums in AIL lists.

## Amendment 2026-12-12: Q8_0 tokens in lanes in one pass

Decided by: AI (delegated, ADR 0076). `rows_q8_0` with 2 to 16 tokens of one plane in 4 to 16 lanes, and the formats
`rows_qx_lanes` rewrites as Q8_0 blocks (Q5_0, MXFP4, IQ4_NL, IQ4_XS) with one plane, now run `vec_rq80`
(compiler/rt/native/rows_q8f.ail): the block sums and the fold in one pass, row by row, with each token's `acc` kept in a
register over the row's blocks and `acc = acc + d * (sx * v + cx)` in the definition's order, so the bits are those of
`vec_fold_q8kk` and `vec_fold_qx`. `d` is the block's half, or for the rewritten formats the double `vec_qx8` gives.
Q5_0, IQ4_NL and IQ4_XS are not rewritten: `vec_rq85`, `vec_rq8n` and `vec_rq8x` read their blocks in place and decode
the weights in registers as the one-token kernels do (nibbles, the fifth bit less 16, or the IQ4_NL table), `d` their
half or, for IQ4_XS, the super-block's half times `ls - 32` (exact, eight blocks a step); their sums and scales are those
of the rewritten blocks, so the bits stay. MXFP4 is still rewritten.

- x86-64 with AVX-VNNI or AVX512-VNNI (compiler/x64/kernels_rq80.ail): the weights plus 128 by `vpdpbusd` into lanes started
  at `-128 * sum(x)`, which is made once a call for every block (the two-pass `rt.vec_mq80_dp` made it again for every
  pair of rows). x86-64 with AVX2 only takes the AVX2 forms (`vec_rq80a` and the rest, 2026-12-12): `vpmaddubsw` of a
  biased weight saturates, so activations and weights are made signed words and summed by `vpmaddwd` (see below).
- ARM64 with `sdot` (compiler/a64/kernels_rq80.ail): signed weights straight into `sdot` by element.
- `AIL_CPU_GEMM=0` and `AIL_ROWS4=0` keep the two-pass paths.

Measured (cloud x86-64, 4 threads, ail-llm 1.5B, `--act 8`, 33-token prompt): `Q8_0` 53 to 65-68 tok/s; Q5_0 34-35 to
40-42 and IQ4_NL 33-39 to 38-43 with the blocks read in place; IQ4_XS 35-38 to 37-39 (its rewriting was cheaper): the
fold's doubles (five operations per four tokens a block) bound them now. Logits byte-identical in both modes. `bytes_rows_q8` and
`bytes_rows_qx` give the same results on x86-64 and on ARM64 under qemu; with the bias or the weights' address changed on
purpose, 109 and 108 cases differed, so both kernels run; with the Q5_0 and IQ4_NL decode changed, 5 (x86-64) and 10
(ARM64) lines of `bytes_rows_qx` differed, and with IQ4_XS's `ls - 32` changed, 5 on each.

Rejected: rewriting Q5_0, IQ4_NL and IQ4_XS as Q8_0 blocks first (`vec_qx8`, 16% of the time, more bytes read).

Rejected: keeping the 64-bit sums in the scratch and folding after (the two-pass path): every sum is stored and read back
as 64 bits and the activation sums are made for every pair of rows.

Q4_0 (2026-12-12): `rows_q4_0` with 2 to 16 tokens of one plane takes `rows_qx_lanes` too: `vec_rq84` reads its blocks
in place (the nibbles less 8 by the table -8..7, as IQ4_NL's lookup), and where `vec_rq80` is not assembled (x86-64 with
AVX2 only, `AIL_CPU_GEMM=0`, `AIL_ROWS4=0`) `vec_qx8q4` rewrites them as Q8_0 blocks for the two-pass path, as Q5_0's
are. The bits are those of the generic Q4_0 path (`bytes_rows_qx` compares each token with the token alone). Measured
(cloud x86-64, 4 threads, ail-llm 1.5B Q4_0, `--act 8`, 128-token prompt, with ail-llm sending a run's tokens to
`rows_q4_0`): 15 tok/s on the old route to 69-77 with AVX-VNNI and 38 with AVX2 only (`AIL_VNNI=0`); the generic path
alone was 10. With the table changed on purpose, 5 lines of `bytes_rows_qx` differed on x86-64 (VNNI: `vec_rq84`; AVX2:
`vec_qx8q4`) and 5 on ARM64.

AVX2 forms (2026-12-12): on x86-64 with neither AVX-VNNI nor AVX512-VNNI the one-pass kernels run as `vec_rq80a`,
`vec_rq84a`, `vec_rq85a`, `vec_rq8na` and `vec_rq8xa`: a call first writes every block's activations as signed words to
the scratch (the even and odd bytes apart, 64 bytes a lane a block instead of the 4 of `-128 * sum(x)`), each block's
weights are made words in the frame, and `vpmaddwd` of even against even and odd against odd, added by `vpaddd`, gives the
same exact `v` for every byte, so the bits are those of the VNNI forms. Measured with `AIL_VNNI=0` (cloud x86-64, 4
threads, ail-llm 1.5B, `--act 8`, 128-token prompt): Q4_0 45 to 51 tok/s, Q8_0 49 to 55, Q5_0 32 to 35-36, IQ4_NL 32 to 35,
IQ4_XS 34 to 40; logits byte-identical. With the weights' word shift changed on purpose, 109 lines of `bytes_rows_q8` and 25
of `bytes_rows_qx` differed under `AIL_VNNI=0` and none with VNNI, so the AVX2 forms run where they should.
