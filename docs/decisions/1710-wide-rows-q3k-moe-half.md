# 1710. Q3_K, MXFP4, IQ4_NL and half-precision prompts in 512-bit registers and on AMX

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 04 — Types
- **Spec rules:** `type.bytes.98`, `type.bytes.81`, `type.bytes.77`; amendment: `type.bytes.67`, `type.bytes.104` ([04-types.md](../spec/04-types.md)); no result changes

## Context

[ADR 1708](1708-rows-512-bit-lanes.md) and [ADR 1717](1717-rows-intel-amx.md) left the Q3_K, MXFP4 and IQ4_NL rows and the products of
F16, BF16 and F32 weights in 256-bit registers. On a CPU with AVX-512 and AMX, llama.cpp was ahead in Q3_K, F16 and BF16 prompts.

## Decision

- **Q3_K** (`rt.vec_rq3sz`, `rt.vec_rq3st`; compiler/x64/kernels_rq3kz.ail). A weight times its group's scale is -124 to 128, one byte once
  it is moved (`vpdpbusd` takes `p + 124`, its sums start at `-124 sum(x)`) or turned (`tdpbssd` takes `-p`). The scale goes into the weights,
  and a super-block's `isum` is one sum of 256 products with nothing to do at the end of a group. A group's eight products are a
  `vpshufb` table.
- **MXFP4 and IQ4_NL** are more formats of the Q8_0 and Q4_0 kernels (compiler/x64/kernels_rq8kz.ail, kernels_rq8kt.ail): the nibbles go
  through a table of 16 bytes. MXFP4's `2^(e - 128)` is made in integers for eight rows, its two subnormal exponents too.
- **F16, BF16 and F32** (`rt.vec_s32x4hz`, `_bz`, `_z`; compiler/x64/kernels_s32z.ail). `rt.vec_s32x4`'s sum has 16 partials, so they are the
  16 lanes of one register: one pass over the numbers does what two did.
- They run where the kernels of ADR 1708 and ADR 1717 do, and `AIL_ZMM=0` and `AIL_AMX=0` turn them off. Every float has the same bits.

## Measured

Cloud Xeon at 2.1 GHz (AMX, 4 cores), ail-llm `--act 8`, 425-token prompt, tokens a second, medians of alternated runs, 1.5B model but
for MXFP4. llama.cpp is the faster of its AVX-512 and AMX builds. Logits byte-identical with and without each of them.

| format | threads | before | after | llama.cpp |
|---|---|---|---|---|
| Q3_K_M | 4 | 137 | 233 | 175 |
| Q3_K_M | 1 | 51 | 81 | 60 |
| Q3_K_S | 4 | 125 | 247 | 166 |
| IQ4_NL | 4 | 126 | 233 | 141 |
| F16 | 4 | 63 | 82 to 88 | 79 |
| F16 | 1 | 21 | 27 | 23 |
| BF16 | 4 | 69 | 80 to 88 | 87 to 89 |
| MXFP4 (gpt-oss 20B) | 4 | 42 to 53 | 78 to 87 | 25 (its own random tokens) |

Without AMX the 512-bit kernels alone: Q3_K_M 171, IQ4_NL 191, MXFP4 66.

## Rejected

- **`vdpbf16ps` and AMX's BF16 tiles** for F16 and BF16: they round and flush subnormals in their own way, so the floats would differ from
  every other CPU's.
- **Q5_0 in the same generator.** Its 256-bit rows were already at twice llama.cpp's speed (113 against 52).
- **Heads copied to a multiple of 64, and keys converted once for all heads**: no gain in F16 and BF16.

## Amendment, 2027-01-02: Q2_K and Q4_K with odd weights

`rows_q2_k` and `rows_q4_k_odd` (how ail-llm holds IQ3_S) still ran in 256-bit registers, and llama.cpp was ahead in Q2_K and IQ3_M prompts.

- **Q2_K** (`rt.vec_rq2kz`, `rt.vec_rq2kt`; compiler/x64/kernels_rq2kz.ail) has Q3_K's shape. A weight times its group's scale is 0 to 45, a
  byte with no offset, so a super-block's `sumi` is one sum of 256 products. `summs` is eight `vpdpwssd` a row.
- **Q4_K with odd weights** (`rt.vec_rq4oz`, `rt.vec_rq4ot`) is one more form of Q4_K's kernels (kernels_rq4kz.ail, kernels_rq4kt.ail): twice
  `sumi - 7.5 summs` is one integer, `sum((2 scale n - 15 min) x)`. In 512-bit registers the minimums go with the activation sums; on AMX
  they go into the weights. The fold is Q6_K's, with half of `d`.
- The switches are the same, and so are the bits of every float (`bytes_rows_zmm`, `bytes_rows_q4k_odd`).

The same kind of machine, a 493-token prompt, medians of 4 (Q2_K) and 6 (IQ3_M) alternated runs (single runs spread by up to 1.3 times), the same text before and
after:

| format | threads | before | after | llama.cpp |
|---|---|---|---|---|
| Q2_K | 4 | 169 | 306 | 200 |
| Q2_K | 1 | 52 | 92 | 51 |
| IQ3_M | 4 | 204 | 280 | 270 |
| IQ3_M | 1 | 60 | 87 | 78 |

Without AMX the 512-bit kernels alone on 4 threads: Q2_K 162 to 238, IQ3_M 202 to 260 (another hour, a faster machine).
