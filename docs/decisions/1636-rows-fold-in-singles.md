# 1636. Q8_0-block rows with the fold in singles (`rows_q8_0_s` and its kin)

- **Status:** Accepted
- **Date:** 2026-12-18
- **Decided by:** AI (delegated, ADR 0076), requested by the Ail-LLM lane lead; the number is provisional until the
  integrator assigns one
- **Topic:** 23 — Compiler architecture
- **Spec rules:** type.bytes.98 (provisional)

## Context

`rows_q8_0`, `rows_q4_0` (type.bytes.33), `rows_q5_0`, `rows_mxfp4` (type.bytes.61) and `rows_iq4_nl` (type.bytes.69)
fold each block as `acc = acc + d * (sx * v + cx)` in doubles, every multiply and add rounded on its own. For several
tokens in the lanes kernels (`vec_rq80` and its kin) that fold is about 55% of the kernel's time on x86-64 (`perf
annotate`, a nemotron-H MoE prompt): four doubles a ymm, four dependent operations a block. llama.cpp folds in singles.
An 8-bit activation mode (Ail-LLM `--act 8`) already rounds its inputs to `i8`, so a double fold buys no accuracy it
keeps: mean `|logit - exact|` moved 0.0496 to 0.0471 and 0.0246 to 0.0231 on two models with the fold in singles.

## Decision

New methods `rows_q8_0_s`, `rows_q4_0_s`, `rows_q5_0_s`, `rows_mxfp4_s` and `rows_iq4_nl_s` (one plane only) take the
same arguments and fold `acc = fma(d, fma(sx, v, cx), acc)`, each `fma` rounded once to a single, `sx`, `cx` rounded to
singles and `d` the block's scale as a single (exact for these formats). The result is the single, exact as a float.
The definition rounds once (`fma32`, the same exact emulation as att32's), so the kernels are fused multiply-adds:

- x86-64: one token, four rows at a time, `rt.vec_rows4q8_1s`, `_q4s`, `_q5s`, `_nls`, `_mxs` (`a` forms with AVX2
  only), `vfmadd213ps` and `vfmadd231ps` on xmm; 2 to 16 tokens `rt.vec_rq80f`, `_rq84f`, `_rq85f`, `_rq8nf`
  (`a` and `_dz` forms), eight tokens a ymm, `acc` carried between k-tile chunks as exact doubles. MXFP4 has a new
  one-token kernel (its first: before, one token went through the two-step path); several tokens rewrote it as Q8_0
  blocks with scales, as `rows_qx_lanes` does, until 2026-12-23 (below).
- ARM64: the same kernels with `fmla v.4s` over the `sdot` sums.

Each is checked against the definition on both targets (x86-64 AVX-VNNI and AVX2, ARM64 under qemu), and a token
gives the same float alone or in lanes, so a program's one-token and multi-token passes agree.

Separate methods rather than a mode bit: the fold is part of what the call means, and a reader sees it at the call.
Ail-LLM measured (cloud x86-64, prompt, against the double fold): Qwen2.5 0.5B Q8_0 1 thread 110 to 134 tok/s, 4
threads 317 to 345; the Q5_0 file 101 to 121 and 320 to 366; nemotron-H MoE Q8_0 537 to 594 and 1373 to 1509.

## MXFP4, several tokens (2026-12-23)

`rt.vec_rqmxf` (`fa`, `_dz`; ARM64 too) reads the MXFP4 blocks in place, as `_rq84f` reads Q4_0's: the nibbles looked up in
a table, `d` made from the exponent byte. With AVX2 only, the values plus 12 (0 to 24) are unsigned, so eight
`vpmaddubsw` a block need two `vpmaddwd`, not one each. Same results (`bytes_rows_q8sg`). 16 tokens, 90 blocks a row, one
thread, cloud x86-64: 24 to 45 billion multiply-adds a second with AVX2, 40 to 54 with AVX-VNNI.

## IQ4_NL with AVX2: four rows a load (2027-01-01)

`rows_iq4_nl_s` for 9 to 16 tokens on a CPU with AVX2 alone takes four rows against each load of the activations
(`rq8n4_run`, compiler/x64/kernels_rq8n4.ail), up to 32 rows by eight blocks decoded once into the scratch. Before, one
row at a time loaded the activations and two broadcasts for every two products. The weights take the activations' signs
(no weight of the table is -128) and the activations their sizes, so an activation of -128 needs no form of its own and
no scan. The sums and the fold are the same, so are the bits.

Measured (cloud x86-64 with `AIL_VNNI=0`, Ail-LLM, 1.5B IQ4_NL, 493-token prompt, 4 threads, 4 alternating rounds): 97.3
to 122.4 tokens/s, 1.265 times (not timed on a CPU without AVX-VNNI yet). Q8_0 keeps the one-row form: its weights can
be -128, which the turned signs would wrap.

## K-quants (2026-12-18)

`rows_q4_k_s`, `rows_q5_k_s` and `rows_q6_k_s` extend the rule to the K-quants (requested by the same lane lead: the
per-super-block double fold is about 15% of the Q4_K prompt kernel, and Q4_K is 30-57% of a dense prompt). Q4_K and Q5_K
fold `acc = fma(sx, fma(d, f32(sumi), -f32(dmin * summs)), acc)`: `sumi` can pass 2^24 so it is rounded to a single once
(`vcvtdq2ps`, `scvtf`), as llama.cpp does; `summs` is below 2^24 and `dmin * summs` is one rounded product. Q6_K folds as
the Q8_0 blocks do, a group of 16 at a time with `s = d * scale` exact. Kernels: x86-64 `rt.vec_rows4q_1s`,
`rt.vec_rows4q6_1s`, `rt.vec_rows4q5_1s` (one token; `a` forms AVX2) and `rt.vec_rq4ks`, `rt.vec_rq6ks`, `rt.vec_rq5ks`
(4 to 16 tokens; `_dz`, `_a2`); ARM64 the same one-token kernels, `rt.vec_rq6ks` and `rt.vec_rq5ks` (`fmla .4s`) and, for
Q4_K with several tokens, the existing sums with `rt.vec_fold_q4kks` (`fmla .2s`).

## Rejected alternatives

- **An environment bit that changes `rows_q8_0`'s fold.** The prototype did this: one program's numbers would then
  depend on its environment, and the spec could not say which fold a call has.
- **A fold rounded twice (`acc + d * t` in singles without `fma`).** Cheaper to define, but x86-64 and ARM64 kernels
  want fused multiply-adds, and a definition rounding twice would make them differ from it.
- **Doubles with a shorter dependency chain (two accumulators).** Changes the order of the adds, so new bits anyway,
  and keeps four lanes a register.
- **IQ4_XS in this change.** Its scale `d * (ls - 32)` is exact as a single too; left for a later change.
