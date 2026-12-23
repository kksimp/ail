# 1701. `ys.rows_q4_k_odd`: Q4_K rows of odd weights, the minimum exactly 7.5 times the scale

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.104](../spec/04-types.md)
- **Relates to:** [ADR 1582](1582-rows-q6k-sb.md), [ADR 1680](1680-rows-runs-of-sixteen.md)

The ADR and spec rule numbers are provisional; the integrator assigns them.

## Context

ail-llm unpacks GGUF IQ3_S matrices at load, because the format's codebook lookups are slow in the one-token kernels. An
IQ3_S weight is `d * s * v`, `v` odd from -15 to 15 and `s = 2k + 1` a scale for each 32 weights. Q6_K holds it exactly, but
takes 210 bytes for 256 weights where the file takes 110: a model of mostly IQ3_S then needs about 1.5 times the memory
llama.cpp does, and one-token decode, bound by memory reads, pays for the bytes too.

`q = (v + 15) / 2` is a nibble, so the weight is `2 d * s * (q - 7.5)`: a Q4_K super-block (144 bytes) with equal scale and
minimum fields and `dmin = 7.5 * (2 d)`. A half has 11 significant bits, so `dmin` is exact in few super-blocks, and the
nearest half moved ail-llm's logits by up to 1 and changed tokens.

## Decision

Add `ys.rows_q4_k_odd(w, xt, sx, nb, r0, r1)` with the arguments, order and traps of `rows_q6_k_sb` on Q4_K super-blocks.
The minimum is 7.5 times `d` by definition, and the bytes of `dmin` are not read. The fold is
`acc = acc + (d * sx) * (sumi - 7.5 * summs)` in double. `sumi - 7.5 * summs` is exact, so a super-block adds the bits that
`rows_q6_k_sb` adds for the same weights.

- x86-64: the kernels of `rows_q4_k` with another fold (`rt.vec_rows4q_1o`, `rt.vec_rq4ko`; AVX2, AVX-VNNI and AVX512-VNNI).
- ARM64: the sums of `rows_q4_k` with `rt.vec_rows4q_1o` for one token and `rt.vec_fold_q4kko` for lanes.
- Elsewhere and in the last rows, the AIL definition.

## Consequences

- `tests/native/run/bytes_rows_q4k_odd.ail` compares 6,608 sums bit for bit with the definition and with `rows_q6_k_sb` on
  the same weights: one token, lanes and runs of 16.
- A matrix of IQ3_S weights takes 144 bytes for 256 weights in place of 210, with the same results.

## Rejected alternatives

- **`rows_q4_k` with the nearest half for `dmin`.** It needs no new method, but the results change.
- **A `dmin` in single precision beside the blocks.** Another argument and another stream to read, for a constant.
- **IQ3_S in place** (`rows_iq3_s`). The smallest, but its lookups made one-token decode about half as fast in the cloud.
- **Eight-bit weights `v` with a scale for each 32.** 264 bytes or more for 256 weights.
