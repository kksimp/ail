# 1590. `ys.rows_q6_k_sb`: Q6_K prompt blocks with one activation scale a super-block, the same bits everywhere

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-13
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's call of 2026-12-13 that ail-llm's prompts reach llama.cpp's speed first
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.80](../spec/04-types.md)
- **Relates to:** [ADR 1463](1463-rows-q6k-fast.md), [ADR 1453](1453-rows-q6k.md), [ADR 1469](1469-rows-q4k-planes.md)

The ADR and spec rule numbers are provisional; the integrator assigns them.

## Context

ail-llm's 8-bit prompt mode (`--act 8`) runs Q6_K rows through `rows_q6_k` in blocks of 16 tokens. That form takes an
activation scale and a rounding correction for every group of 16 numbers, so it folds 16 groups a super-block row and token
in double: about four float operations per 16 multiply-adds. On the cloud x86-64 box (AVX512-VNNI, 4 cores) that caps the
Q6_K kernel near 37 GMAC/s a core, where Q4_K reaches about 60, and Q6_K is 16% of a Q4_K_M prompt pass. llama.cpp quantizes
activations with one scale per 256 and joins the group scales in integers. `rows_q6_k_fast` (ADR 1463) has that shape but
takes one token, and its order and precision are the implementation's.

## Decision

Add `ys.rows_q6_k_sb(w, xt, sx, nb, r0, r1)`: `rows_q6_k_fast`'s numbers for one token or for 4, 8 or 16 `block_i8` lanes
(as `rows_q4_k` takes them), with the fold fixed as `acc = acc + (d * sx) * isum` in double, super-block after super-block
from 0.0. `isum = sum(scale * v)` is exact in integers, so the results are the same bits on every target and for a token
alone or in lanes; ail-llm's block and stepwise passes then agree.

- x86-64 lanes: `rt.vec_rq6s` is `rt.vec_rq6k`'s body with the group fold replaced by `vpmulld` of the group sums by the
  broadcast scale and `vpaddd` into two `isum` registers, then one double fold a super-block (`_dz` EVEX and `_a2` AVX2
  forms as for `vec_rq6k`).
- x86-64 one token: `rt.vec_rows4q6f`, whose double fold is the definition's.
- ARM64: `rt.vec_rq6s` (lanes, `mla` by scale element) and `rt.vec_rows4q6d` (`vec_rows4q6f` with the fold in double).
- The last rows, and targets without the kernels, run the AIL definition.

## Measured

Cloud x86-64 (Xeon, AVX512-VNNI), one thread, 1,536 rows x 35 super-blocks:

| tokens | `rows_q6_k` | `rows_q6_k_sb` |
|---|---|---|
| 16 | 5,008 us | 2,913 us (1.72x) |
| 8 | 2,713 us | 1,779 us |
| 4 | 1,945 us | 1,365 us |
| 1 | 798 us | 527 us |

AVX2 only (`AIL_VNNI=0`), 16 tokens: 5,798 → 3,198 us. Not yet timed on the M2.

## Consequences

- `tests/native/run/bytes_rows_q6ksb.ail` checks 216 cases (one token, 1-16 tokens in lanes, 1, 2 and 7 super-blocks, row
  counts on and off a multiple of four) bit for bit against a reference built from `sums_q6_k`, on VNNI, AVX2, the AIL
  definition (`AIL_ROWS4=0`) and ARM64. `kernel_keeps_floats` covers the kernels' saved registers.
- The output differs from `rows_q6_k` (other activation scales); ail-llm uses it only in its 8-bit mode, which may change
  output.

## Rejected alternatives

- **Lanes in `rows_q6_k_fast`.** Its order and precision are free, so a block and a lone token could differ, and the
  single-precision ARM64 kernel would have to change its bits.
- **A single-precision fold.** One fold a super-block is already under 5% of the kernel; double keeps every target equal.
- **Keeping the per-group scales and doing the fold in integers.** The correction term is not an integer.
