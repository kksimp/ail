# 1542. One-token K-quant rows on x86-64 without AVX-VNNI: AVX2 forms of the fused kernels

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-05
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's call of 2026-11-28 that ail-llm gets fast pure-AIL primitives
- **Topic:** 04 — Types
- **Spec rules:** none new; the kernels of [type.bytes.33](../spec/04-types.md), type.bytes.54 and type.bytes.62 (results unchanged)
- **Relates to:** [ADR 0005](0005-x86-64-baseline-v3.md), [ADR 0008](0008-isa-priority-policy.md), [ADR 1452](1452-rows-q4k-fused.md), [ADR 1453](1453-rows-q6k.md), [ADR 1514](1514-rows-q5k.md)

## Context

The fused one-token kernels of `rows_q4_k`, `rows_q5_k` and `rows_q6_k` (`rt.vec_rows4q_*`, `rt.vec_rows4q5_*`,
`rt.vec_rows4q6_*`) ran on x86-64 only with AVX-VNNI (`vpdpwssd`, `vpdpbusd`). No x86-64 machine the project measures on has
it: the designer's Ryzen 9 5900X (Zen 3), the i5-7500T VMs, and Zen 4 (AVX512-VNNI only, which `rows4_ok` excludes). There the
rows ran `rows4q_def` and `rows4q6_def` (one block-sum call a row and the fold in AIL), 2.5 to 3 times slower, and ail-llm's
GGUF decode on the 5900X was 14.4 / 16.1 tok/s (exact / `--act 8`) against llama.cpp's 37.2.

## Decision

Assemble a second form of each kernel, `rt.vec_rows4q_1a`, `_3a`, `rt.vec_rows4q5_1a`, `_3a`, `rt.vec_rows4q6_1a`, `_3a`, with
the AVX2 instructions of the x86-64-v3 baseline (ADR 0005) in place of the VNNI ones:

- `vpdpwssd acc, p, s` becomes `vpmaddwd p, p, s` then `vpaddd acc, acc, p` (Q4_K, Q5_K): the same 32-bit sums, wrapping alike.
- `vpdpbusd acc, q, x` becomes `vpmaddubsw t, q, x`, `vpmaddwd t, t, ones`, `vpaddd acc, acc, t` (Q6_K). A 6-bit weight times an
  `i8`, two to a word, stays below 2^14, so no word saturates and the sums are the same.

`rows4_a2()` (rt/native/rows_q4k.ail) picks them at run time: x86-64 where the VNNI kernels do not run, unless `AIL_ROWS4=0`.
The results are the same bits as the VNNI kernels and the AIL definitions. ARM64 is unchanged (its `sdot` kernels already run on
every supported core, ADR 0008). `AIL_VNNI=0` makes an x86-64 CPU with VNNI take the paths of one without, for timing the two.

`bytes.rows_fused()` (type.bytes.52) is unchanged: it answers for `rows_u4i8`, whose kernels still need AVX-VNNI. A program
that calls `rows_q4_k`, `rows_q5_k` or `rows_q6_k` for one token gets the fused kernel on every x86-64 and ARM64 target.

Measured on a cloud x86-64 host with `AIL_VNNI=0` (4 cores): 8,960 x 1,536 Q4_K, one token, `par` of 256 rows, 795 to 329 us
from memory (the VNNI kernel: 322). ail-llm on Qwen2.5-Coder-1.5B Q4_K_M (its K-quant rows forced onto these calls): decode
5.4 to 8.9 tok/s exact and 6.8 to 15.5 with `--act 8`, prompt 20.9 to 35.9 tok/s, the same logits bit for bit.

## Rejected alternatives

- **Turning on `bytes.rows_fused()` for AVX2 hosts.** It also gates the `rows_u4i8` kernels and `block_i8_lanes`, which use
  `vpdpbusd` on full bytes and every vector register; their AVX2 forms are a separate, larger change.
- **Replacing the VNNI kernels by the AVX2 ones everywhere.** One more instruction a product on hosts that have VNNI.

## Amendment, 2027-01-01: the stack and the activations of the multi-token kernels start a cache line

The 256-bit kernels of 2 to 16 tokens read their activations and their spilled vectors 32 bytes at a time, and neither
started a cache line: an `xt` holds its bytes 16 past one, and the kernels' frames began 8 past a multiple of 16. Every
other load crossed a line. The two hottest kernels, run alone on a cloud Xeon with their code, stack and data at chosen
places (AVX2 forms, 16 tokens a call): activations on a line take 3.5% (Q4_K) and 8% (Q6_K) less time, the frame on a line
2 to 4% less, and the place of the code in lines and pages changes nothing (under 0.3%).

- `kernel_save_xmm` (compiler/x64/kernels_save.ail) starts the body of each kernel it wraps with the stack on a line.
- A call of 64 rows or more reads its activations from a copy on a line in the thread's scratch, up to 256 KiB
  (compiler/rt/native/rows_xline.ail); the copy costs about what it saves on ten to twenty rows. The AVX-512 forms of
  Q4_K, Q5_K, Q6_K and Q3_K read theirs in place as before. ARM64 is unchanged.

Same bits. Prompt of 571 tokens, 1.5B Q4_K_M with `--act 8`, `AIL_VNNI=0`, medians in turn: 2,769 to 2,656 ms at 4
threads, 9,933 to 9,643 at 1.

Rejected: starting every large string on a line in the heap, which would save the copy, since a block's first word and its
data offset are fixed for every kind of object and the collector finds a large object from its page; and aligning the
kernels' loops, since each is one straight run of over a thousand instructions.
