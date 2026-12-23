# 1705. K-quant, IQ4_XS, Q8_0 and Q4_0 prompt rows in 512-bit registers

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); number to be given by the integrator
- **Topic:** 04 — Types
- **Spec rules:** `type.bytes.98`, `type.bytes.80`, `type.bytes.69` ([04-types.md](../spec/04-types.md)); no result changes

## Context

The rows kernels for several tokens use AVX-VNNI or AVX512-VNNI on 256-bit registers (ADR 1346, ADR 1347, ADR 1582). On a
CPU with AVX-512 that is half of the vector unit. ail-llm's 8-bit prompts against llama.cpp built for AVX-512 (cloud
Xeon, 4 threads, 425 tokens, 1.5B model) were at 0.59 for IQ4_XS, 0.74 for Q6_K and 0.79 for Q5_K_M.

## Decision

- Full runs of 16 tokens of `rows_q4_k_s`, `rows_q5_k_s`, `rows_q6_k_sb` and `rows_iq4_xs_k` take rows in eights in
  `rt.vec_rq4kz`, `vec_rq5kz` (compiler/x64/kernels_rq4kz.ail), `vec_rq6sz` and `vec_rqxkz` (kernels_rq6kz.ail). The rows left,
  and shorter runs, stay on the 256-bit kernels. Every float has the same bits.
- They run where `rt.zmm_ok` finds AVX512F, BW, VL and VNNI with their state saved by the system. `AIL_ZMM=0` turns them off, for
  timing and tests, and `AIL_VNNI=0` does too.
- One register holds the run's 16 tokens. Eight rows' super-blocks are unpacked to bytes in a scratch once, then each column
  group is a `vpbroadcastd` against the run's 64 bytes, so a `vpdpbusd` is 64 products.
- Q4_K's scale products need no `vpmulld` (two operations on one port at this width): a sub-block's sum starts at `-7 xs`, `xs` its
  activation sum, so it fits a word for any bytes, and one `vpdpwssd` adds it times the scale. `7 scale xs` is added with the mins.
- One run of 16 tokens of `rows_q8_0_s` and `rows_q4_0_s` goes the same way in `rt.vec_rq80fz` and `rt.vec_rq84fz`
  (kernels_rq8kz.ail), whose sums start at `-128 xs` and `-8 xs`. These fold once a block of 32 columns, so the 16 singles of
  `acc` stay in a register a row over a tile of 16 blocks.
- The EVEX encodings are in compiler/x64/asm_evex.ail, checked against objdump by the `asm` suite.
- The kernels use zmm0 to zmm5 and zmm16 to zmm31, so nothing has to be saved on Windows.

## Measured

Cloud Xeon at 2.1 GHz (AVX-512, AVX-VNNI), ail-llm `--act 8`, 1.5B model, 425-token prompt, 4 threads, medians of 5 alternated
runs, tokens a second. Logits byte-identical.

| format | 256-bit | 512-bit | gain | llama.cpp (AVX-512) |
|---|---|---|---|---|
| Q4_K_M | 173 | 213 | 1.23 | 139 |
| Q6_K | 145 | 172 | 1.18 | 179 |
| Q5_K_M | 154 | 188 | 1.22 | 188 |
| IQ4_XS | 144 | 200 | 1.38 | 213 |
| Q8_0 | 103 | 169 | 1.64 | 61 |
| Q4_0 | 101 | 172 | 1.71 | 113 |

The last two rows are one binary with `AIL_ZMM=0` and `1`, on another day.

Not measured: AMD's Zen 4 and Zen 5, and Intel CPUs that lower their clock for 512-bit work. There is no rule by CPU family.
uops.info gives a 512-bit `vpdpbusds` one a cycle on Zen 4 and two on Zen 5, and a 256-bit one two a cycle on both, so Zen 4 has the
same products a cycle either way and fewer instructions, and Zen 5 twice the products.

## Rejected

- **Two sums of eight columns for Q6_K**, each small enough for a `vpdpwssd` by the scale: level with `vpmulld`, since it trades
  the multiplies for loads.
- **AMX tiles.** Faster still for integer products, but on few CPUs and with system permission to ask for; a later level behind
  the same calls.
