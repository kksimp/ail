# 1573. IQ2_XXS, IQ2_XS and IQ2_S rows: `rows_iq2_*` with a codebook table in the code

- **Status:** Accepted (provisional number; the integrator assigns the final one)
- **Date:** 2026-12-12
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 04 — Types
- **Spec rules:** type.bytes.73 (provisional number)
- **Issue:** kksimp/ail#2583

## Context

The three IQ2 GGUF formats (2.06 to 2.56 bits a weight) are how models that do not otherwise fit are run (IQ2_M,
IQ2_XXS files). No AIL kernel took them, so ail-llm dequantized each row in AIL (0.66 tok/s on a 1.5B model on a 4-core
cloud x86 box, llama.cpp 17) and then kept a Q8_0 copy of every IQ2 matrix (one more byte a weight) for `sums_q8_0`
(7.4-8.4 tok/s). Every IQ2 weight is `d / 8 * (2s + 1) * size * sign` with `size` in {8, 25, 43} from a codebook of
256, 512 or 1024 entries of eight sizes, so a super-block's sum against `i8` activations is an exact integer below 2^26
and the row is the same kind of kernel as `rows_q4_k`: integer sums and one fold a super-block.

## Decision

- `ys.rows_iq2_xxs`, `rows_iq2_xs`, `rows_iq2_s(w, xt, sx, cx, nb, r0, r1)` (type.bytes.73) with `rows_q4_k`'s
  arguments: one token's one plane or three raw planes, or 2 to 16 tokens of one plane in lanes; one `sx` a super-block;
  `cx` empty (a trap otherwise, as Q4_K's). The fold is `acc = acc + sx * (d * 0.125 * v)` (`d * 0.125` exact), unfused.
- One table of 25,600 bytes, the same on every target (compiler/codegen/iq2_table.ail): the three codebooks as bytes,
  ±1 sign bytes for each sign byte and for each 7-bit sign group with its parity, and `2s + 1` as words for each scale
  byte. The codebooks are generated from llama.cpp's ggml-common.h (MIT) as 2-bit codes
  (`tools/native/gen_iq2_grids.py`, which checks every size is 8, 25 or 43 and `ksigns_iq2xs` is the parity rule). The
  table is assembled after the `ret` of `rt.vec_iq2_tab`, which returns its address; the kernels and the AIL definition
  (`riq2_def`) read the same codebooks.
- Kernels a row at a time, a super-block a pass. x86-64 (AVX2, the baseline): four entries by `vmovsd`/`vpinsrq`/
  `vinserti128`, signed by `vpsignb`, then `vpmaddubsw(|x|, w * sign(x))` (exact for `x = -128`: |w| <= 43) and
  `vpmaddwd` by the scale words. ARM64 (`sdot`, else the definition): `ldr d` entries, `mul .16b` by the sign bytes,
  `sdot`, `mla` by the scale. Both fold in scalar doubles in the AIL order. `AIL_ROWS4=0` runs the definitions.

## Options considered

### Option A — table in the code, one row a pass (chosen)
- **Pros:** no runtime state, no global slot, nothing built per call; the same bytes on both targets; small kernels.
- **Cons:** 25.6 KB in every program that uses the methods.

### Option B — tables built at run time from a compact string
- **Cons:** needs a cache in a global slot or a rebuild each call (a call is a few dozen rows from a `par` task).
  Rejected.

### Option C — four rows a pass, as the Q4_K kernel
- **Pros:** the activations' `|x|` and signs shared by four rows.
- **Cons:** the work is the weights' decoding (two table reads a group of 8), which is per row; more registers and
  code for little. Left for later, measured first.

### Option D — `pdep` of 2-bit codes in place of the 8-byte codebooks
- **Cons:** `pdep` is microcoded on older AMD CPUs, and the ARM64 kernel would need another path. Rejected.

## Consequences

8,960 rows of 1,536 columns, one token, one cloud x86-64 core (Xeon 2.3 GHz): IQ2_XXS 938 us, IQ2_XS 917 us, IQ2_S
1,099 us; the AIL definition 69-75 ms. `sums_iq2_*` (block sums alone, type.bytes.25) are not added: nothing needs them
yet.

## Amendment 2026-12-22: one IQ2_S token on x86-64 without a -128

Decided by: AI (delegated, ADR 0076). `rt.vec_riq2_s_1` looks at a call's activations once: when none is -128 (ail-llm's
8-bit mode makes none in practice) it runs a second loop, `riq2s_one` (compiler/x64/kernels_iq2s.ail), else the old one.
The new loop puts the weights' signs on the activations (`vpsignb` once a block, where the old one takes two and a
`vpabsb`), which is exact for all bytes but -128. It also makes a super-block's scales once instead of loading them a
block at a time, reads the codebook with `vmovhpd` for `vpinsrq` and takes the sum to a double from 32 bits. The sums and
the fold are the same, so the bits are.

`llvm-mca` for Zen 3 gives 54 cycles a super-block before and 47 after. Measured on a cloud Intel server core
(ail-llm, 1.5B, all layers IQ2_S, medians of 5 alternating runs): decode 7.76 to 8.27 tokens a second at 1 thread, 26.0
to 27.4 at 4. The table (`iq2_table`) grows by 320 bytes on every target.

Rejected: dropping the old loop and clamping -128 to -127, which changes the sums the method is defined by.

## Amendment 2026-12-22: the same loop for IQ2_XXS and IQ2_XS

Decided by: AI (delegated, ADR 0076). `rt.vec_riq2_xxs_1` and `rt.vec_riq2_xs_1` take `riq2s_one` too. Their 32 sign
groups of 7 bits are taken apart for a whole super-block in vector registers, the eighth sign being the parity of the
seven (two 16-entry lookups), in place of 32 reads of the 1 KiB sign table; IQ2_XS's 32 codebook indices as well.
`llvm-mca` for Zen 3: 85 to 54 cycles a super-block for IQ2_XXS, 84 to 41 for IQ2_XS, and a third fewer micro-operations.
Timings are in ADR 1574's amendment of the same day. The table grows by another 192 bytes.
