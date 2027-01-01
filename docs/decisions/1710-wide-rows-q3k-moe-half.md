# 1710. Q3_K, MXFP4, IQ4_NL and half-precision prompts in 512-bit registers and on AMX

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 04 — Types
- **Spec rules:** `type.bytes.98`, `type.bytes.81`, `type.bytes.77` ([04-types.md](../spec/04-types.md)); no result changes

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

## Amendment, 2027-01-01: `scores32` takes eight heads at a time in 512-bit registers

Half-precision keys are widened as they are loaded, and sixteen of them take both of the ports that make the products.
Four heads share a key's conversion in the first form; `rt.vec_s32x8hz` and its kin share it between eight, with 24 sums
in registers. The same call fetches a part of the keys' next slice or chunk early: rows that came from memory were about a
fifth slower than rows in the cache, now they are level. The same bits. On a cloud machine (4 cores, noisy), a 493-token
prompt of a 1.5B F16 model is 15% faster on 1 and on 4 threads.

The 256-bit kernels for half precision and bfloat16 (`rt.vec_s32x4h`, `_b`) fetch the next slice or chunk early too: with
`AIL_VNNI=0` the same prompt is 9% faster on 4 threads and 7% on 1.

Tried and left out: copying the heads so that no load crosses a cache line (the copy cost what it gave), widening the
keys to a buffer once for 64 heads (5 to 8% slower than widening as they are loaded), and slices of 512 or 768 numbers.

## Rejected

- **`vdpbf16ps` and AMX's BF16 tiles** for F16 and BF16: they round and flush subnormals in their own way, so the floats would differ from
  every other CPU's.
- **Q5_0 in the same generator.** Its 256-bit rows were already at twice llama.cpp's speed (113 against 52).
- **Heads copied to a multiple of 64, and keys converted once for all heads**: no gain in F16 and BF16.
