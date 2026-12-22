# 1574. IQ3_XXS, IQ3_S, IQ1_S and IQ1_M rows: `rows_iq3_*` and `rows_iq1_*`, the IQ2 kernels' shape

- **Status:** Accepted (provisional number; the integrator assigns the final one)
- **Date:** 2026-12-12
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 04 — Types
- **Spec rules:** type.bytes.74 (provisional number)
- **Issue:** kksimp/ail#2583 (the IQ2 rows, ADR 1573, asked for the rest of the I-quants next)

## Context

ail-llm widens IQ3 and IQ1 matrices to Q6_K at load (6.56 bits a weight for 1.56 to 3.44) when every super-block's
scale is an exact half, and otherwise keeps a Q8_0 copy (one more byte a weight) for `sums_q8_0` with the scales folded
in AIL. Both cost memory, and the copy runs at a fraction of llama.cpp's decode speed. Every weight of the four formats
is `d * f * (2s + 1) * q` with `q` a small integer: an IQ3 codebook size (at most 62) with its sign, or for IQ1
`8 * g + delta` (`g` in -1, 0, 1, `delta` ±1, ggml's `IQ1S_DELTA` of 1/8). So a super-block's sum against `i8`
activations is an exact integer and the rows are the same kernel as `rows_iq2_*` once a block's 32 `q` are in a vector.

## Decision

- `ys.rows_iq3_xxs`, `rows_iq3_s`, `rows_iq1_s`, `rows_iq1_m(w, xt, sx, cx, nb, r0, r1)` (type.bytes.74) with
  `rows_iq2_*`'s arguments, shapes and traps; the fold is `acc = acc + sx * (d * f * v)` with `f` 1/4, 1, 1/8, 1/8
  (`d * f` exact). IQ1_M's `d` is the half made of the top 4 bits of its scale words.
- A second table of 19,472 bytes (compiler/codegen/iq3_table.ail): the two IQ3 codebooks as bytes, the IQ1 codebook as
  `8 * g` bytes, and the two `delta` entries. The sign, parity-sign and `2s + 1` tables are the IQ2 table's (ADR 1573),
  passed in the call's block, so nothing is repeated. The codebooks are generated from llama.cpp's ggml-common.h (MIT) by
  `tools/native/gen_iq3_grids.py`, which checks every IQ3 size is below 64 and every IQ1 value is -1, 0 or 1.
- Kernels a row at a time, a super-block a pass, the IQ2 kernels' inner loop. x86-64 (AVX2): IQ3 entries joined two a
  word in a general register and put by `vmovq`/`vpinsrq`, signed by `vpsignb`; IQ1 entries by `vmovsd`/`vpinsrq`, plus
  the deltas by `vpaddb`; then `vpmaddubsw(|x|, q * sign(x))` (|q| <= 62, so pairs stay below 2^14) and `vpmaddwd` by
  the scale words. ARM64 (`sdot`, else the definition): the same `q` by `ldr w`/`ldr d`, `mul .16b` by the signs or
  `add .16b` of the deltas, `sdot`, `mla` by the scale. Both fold in scalar doubles in the AIL order. `AIL_ROWS4=0` runs
  the definitions.

## Options considered

### Option A — the IQ2 kernels' shape, a shared sign and scale table (chosen)
- **Pros:** one inner loop for seven formats; no table repeated; the four formats in one runtime file and one kernel
  file a target.
- **Cons:** the IQ3 entries are four bytes, so two loads and a join a group of eight in a general register.

### Option B — a table of eight-byte IQ3 entries (each pair of entries joined ahead)
- **Cons:** IQ3_S has 512 entries: 262,144 pairs, 2 MB. Rejected.

### Option C — leave IQ3 and IQ1 widened to Q6_K
- **Pros:** no new kernels.
- **Cons:** about twice the memory of the file, and the Q8_0 copy (a third more again) where the widening is not exact.
  Rejected; ail-llm measures both and keeps the widening only where it is faster.

## Consequences

8,960 rows of 1,536 columns, one token, one cloud x86-64 core (Xeon 2.3 GHz): IQ3_XXS 1.46 ms, IQ3_S 2.26 ms, IQ1_S
1.06 ms, IQ1_M 1.79 ms; the AIL definitions 123-164 ms. The ARM64 kernels give the same bits under qemu
(`tests/native/run/bytes_rows_iq3.ail`); their speed is measured on the Mac.

## Amendment 2026-12-22: one token of one plane on x86-64 with fewer instructions

Decided by: AI (delegated, ADR 0076). `rt.vec_riq3_{xxs,s,sx,1s,1m}_1` run `riq3s_one` (compiler/x64/kernels_iq3s.ail), the
shape of ADR 1573's `riq2s_one`: signs, scales and high index bits made for a super-block at once, not a block at a time.

- IQ3: the weights' signs go on the activations, which is exact for all bytes but -128. A call that holds a -128 keeps the
  old loop.
- IQ1: 64 is added to every weight, which makes it unsigned, and 64 times the scales times the activations' sums is taken
  away once a super-block. That is exact for every activation, so the old one-plane loop is gone. The sums are made once a
  call, in 32 bytes a super-block of the call's scratch (`blk[80]`).

The sums and the fold are the same, so the bits are. Three planes, several tokens and ARM64 are unchanged. The table grows
by 480 bytes on every target.

Measured on a cloud Intel server core (ail-llm 1.5B, `--act 8`, IQ3_S in place without the gather, decode, tokens a second,
medians of 3 alternating runs):

| format | 1 thread before | after | 4 threads before | after |
|---|---|---|---|---|
| IQ1_S | 8.00 | 8.36 | 27.4 | 27.1 |
| IQ1_M | 7.23 | 7.90 | 24.8 | 25.7 |
| IQ2_XXS | 7.78 | 8.71 | 25.3 | 27.8 |
| IQ2_XS | 7.77 | 8.29 | 21.4 | 26.8 |
| IQ3_XXS | 6.08 | 6.84 | 20.4 | 21.6 |
| IQ3_S | 4.70 | 6.22 | 13.7 | 17.6 |

Rejected: `pdep` for the 7-bit groups and `pext` for the scales (microcoded on Zen 2 and older); a second IQ1 codebook
with the 64 added (16 KiB in every program for one `vpaddb` a block that the deltas need anyway).
