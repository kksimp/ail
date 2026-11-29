# 1336. `w.dot_q4_0(x)`, `dot_q8_0` and `dot_q4_k` on `bytes`: the exact block sums of a row of GGUF blocks

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-28
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority and asked for fixed kernels first for kksimp/ail#1647 (and #1653), the general `std.lane` work (ADR 1332) continuing behind it
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.25](../spec/04-types.md)
- **Relates to:** [ADR 1324](1324-bytes-integer-dot.md), [ADR 1326](1326-bytes-packed-nibble-dot.md), [ADR 1332](1332-std-lane-byte-lanes.md)

## Context

Issue #1647: ail-llm runs GGUF Q4_0, Q8_0 and Q4_K weights. Every format reduces to an exact integer sum per block that a float
epilogue scales. `dot_u4i8` and `dot_i8` already give a block's sum, but a call is about 5 ns and a block is 32 weights, so a row
is bound by calls (about 6 billion weights a second a core), and Q4_0 needs the activation sum, Q4_K the two nibble halves of a
chunk apart, in AIL around each call. The byte-lane values of ADR 1332 are the general answer and are not done; the three
formats are most of what is run, so they get fixed kernels now.

## Decision

- **Three methods on `bytes`**, each taking a whole row of blocks and the activations of the row, returning a `List[int]` (one
  call a row, not a block): `w.dot_q4_0(x)` (blocks of 18 bytes, 32 activations each, `sum((nib - 8) * x)`), `w.dot_q8_0(x)`
  (34 bytes, 32 activations, `sum(w * x)`) and `w.dot_q4_k(x)` (144 bytes, 256 activations; two numbers a block,
  `sumi = sum_j sc[j] * sum(nib * x)` then `summs = sum_j m[j] * sum(x)`, with the packed 6-bit scales and mins unpacked as
  `ggml` does). Scales (`d`, `dmin`) are not read: the caller multiplies them in float, which is where a format's rounding
  belongs. The output equals the `*_ref` loops of `tests/lanes/qk/` (PR #1664) and the loops of `tests/native/run/bytes_qdot.ail`.
- **Exact on every target.** The AIL bodies of `rt.vec_q40`, `rt.vec_q80` and `rt.vec_q4k` (`compiler/rt/native/bdot_q.ail`) are
  the definitions. x86-64 AVX2 and ARM64 NEON kernels loop over the blocks and store a 64-bit sum a block at the list's data.
  Q8_0 is signed times signed, so it widens to words (`vpmovsxbw`) as ADR 1324 does; `vpmaddubsw` saturates there
 . Nibble forms use `vpmaddubsw` (a pair is at most 3840, a Q4_K scale widens it at most to 241,920
  in a doubleword).
- **Whole blocks or a trap.** `w` must be a whole number of blocks and `x` 32 (256 for Q4_K) bytes a block (`type.bytes.25`). Slices
  of variables and fields are read in place (as `dot_i8`), so a row of a mapped weight file is `w[r * stride..(r + 1) * stride]`.
- **Into a reused list.** `out.sums_q4_0(w, x)`, `sums_q8_0` and `sums_q4_k` on a `List[int]` (the receiver is the output, as
  `block_u4i8` of ADR 1333) store the same sums, keep the list's room and make no list. A list a row costs about half a row's time at
  1536 weights: x86-64, one core, `tools/perfbench/micro/sums_q.ail`, Q4_0 15 and Q8_0 16 to 18 billion weights a second returning a
  list, 28 to 29 and 30 into a reused one (the target is 15).
- Experimental in 0.3. No new syntax or type. The multi-token form of #1653 (tokens in the lanes) is a separate step.

## Rejected alternatives

- **One call a block returning `int`.** The measured 5 ns call is most of a Q8_0 block's time; a row call amortises it.
- **A `mut List[int]` output argument on the `bytes` methods.** The receiver-as-output form of ADR 1333 is the one the
  block kernel already has; the returning form stays for one-off rows and tests.
- **Folding the scales into the result as floats.** The sums are integers by design (decode and prefill must give the same
  integers); float epilogue order is the caller's.
- **Waiting for `std.lane` (ADR 1332) to lower to vectors.** It is the general answer and continues; these kernels are the near-term
  win and stay as the fast path for the three formats after it lands.
