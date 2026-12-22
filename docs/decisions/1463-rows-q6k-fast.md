# 1463. `ys.rows_q6_k_fast`: opt-in fast Q6_K rows, one activation scale a super-block

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-02
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer's call of 2026-11-28 that decode gets a fast float path on CPU and GPU with the exact path kept as an option
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.55](../spec/04-types.md)
- **Relates to:** [ADR 1453](1453-rows-q6k.md), [ADR 1350](1350-k-quant-block-sums.md), [ADR 1459](1459-gpu-stream-products.md)

## Context

On the M2 CPU a Q4_K_M 1.5B decode token takes about 25.7 ms, against llama.cpp's 21.2 ms. Q6_K products take about 12 ms of that: the head (151,936 x 1,536) 5.9 ms and `ffn_down` in 14 layers about 6.4 ms. The exact form `rows_q6_k` ([ADR 1453](1453-rows-q6k.md)) runs at about 175 vector operations a super-block row and is compute-bound, 2.4x slower per core than Q4_K. The exact definition gives each group of 16 activations its own scale and correction, so its fold is per group, in double: four rounded operations a group, two rows a register (about 32 operations), plus the conversions (about 8) and the doubles of `s = d * scale` per group (about 27).

## Decision

Add an opt-in form with llama.cpp's numerics shape (the AIL code is our own):

- **Activations at one `i8` scale a super-block** (`sx` holds `nb` numbers) and no correction term.
- **The group scales joined in integers.** `isum = sum(scale * v)` per super-block is exact: below 2^28 in magnitude.
- **One float step a super-block:** `acc = acc + (d * sx) * isum`. The order and the precision (single at least) are the implementation's.

The ARM64 kernel `rt.vec_rows4q6f` handles four rows a call. It starts each group's `sdot` from -32 times the activation quad sums (precomputed once a call), so there is no zeroing or subtraction. `addp`, `addp`, `uzp1` and `uzp2` put a group's four rows in lanes, and `mla` adds `scale * v`. One `scvtf`, `fmul` and `fadd` in single precision run per super-block. That is about 100 vector operations a super-block row. Elsewhere, and for the last 0 to 3 rows, the AIL definition runs in double.

The exact `rows_q6_k` is unchanged and stays the default; ail-llm chooses the mode.

## Measured

M2, one token, `rows_q6_k` (one plane) against `rows_q6_k_fast` at main + this change. "par" means jobs of 256 rows.

| Q6_K product | one thread | par | largest difference, of the largest output |
|---|---|---|---|
| down, 1,536 x 8,960 | 702 → 430 us | 265 → 176 us | 1.9e-7 |
| head, 151,936 x 1,536 | 12.6 → 7.7 ms | 3,150 → 2,940 us | 1.2e-7 |

The head in `par` reads 191 MB at about 65 GB/s, so it is bound by memory bandwidth; down gains 1.5x.

## Consequences

- Results may differ between targets and from `rows_q6_k`. `tests/native/run/bytes_rows_q6k_fast.ail` holds every row within 1e-5 of the sum of the magnitudes of its exact terms: 48 cases, extreme bytes, subnormal and large `d`, row counts on and off a multiple of four.
- ail-llm packs activations with one scale per 256 for this mode and checks that the greedy token matches the exact mode, as the GPU float mode does ([ADR 1459](1459-gpu-stream-products.md)).
- On x86-64 with AVX-VNNI or AVX512-VNNI the same call runs `rt.vec_rows4q6f` in double: `vpdpbusd` from the same scratch, `vphaddd` to the group sums, `vpmulld` by the scales, and one `vmulpd` and `vaddpd` a super-block for four rows, in the definition's order, so its rows have the definition's bits. Without VNNI the AIL definition runs.

## Rejected alternatives

- **An f32 fold that keeps a scale per group.** It halves the fold, but the fold is about 20% of the kernel, so the gain is about 10%.
- **Unpacking the 6-bit weights once at load time.** It doubles the bytes of the Q6_K tensors read every token.
- **Changing `rows_q6_k` itself.** Its bits are the reference that the exact mode and its tests rely on.

## Amendment (2026-12-22, kksimp/ail#2370)

The x86-64 kernel (`rt.vec_rows4q6f`, `_dz`, `_a2`) multiplies the group scales in as words, one `vpdpwssd` a 32 weights
(`vpmaddwd` and `vpaddd` without VNNI) after `vpmaddubsw`, into one register a row. The six `vphaddd`, two `vpmulld` and two
`vpermd` a row that gathered and scaled the group sums are gone, and the offset of 32 comes off once a row from sums of 8
activations. The integer sum of a row and the fold in double are unchanged, so the bits are too. Rejected: keeping
`vpdpbusd` for the VNNI form (it needs the gathers; about 1.13x slower on a server Xeon).
