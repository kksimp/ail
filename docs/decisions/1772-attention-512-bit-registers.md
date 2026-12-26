# 1772. The attention kernels run in 512-bit registers

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); number to be given by the integrator
- **Topic:** 04 — Types
- **Spec rules:** `type.bytes.65`, `type.bytes.99` ([04-types.md](../spec/04-types.md)); no result changes

## Context

`attend_f16`, `attend_q8_0`, `attend_f32`, `attend_f16_t` and the `_ml` forms share one assembled kernel, `rt.vec_att32`
([ADR 1564](1564-attend-f16-single-precision.md), [ADR 1652](1652-attend-f16-keys-by-feature.md)), in 256-bit registers. After
[ADR 1708](1708-rows-512-bit-lanes.md) and [ADR 1710](1710-wide-rows-q3k-moe-half.md) a long prompt on a CPU with AVX-512 spends a growing
part of its time there.

## Decision

- **`rt.vec_att32z`** (compiler/x64/kernels_att32z.ail) is the same kernel, with the same block of arguments, whose passes over a block's rows
  use 512-bit registers. A block is 16 positions, so a row's scores and its weights are one register each.
- **Scores**: up to 12 rows at a time, one register a row. A row's sum is a chain of fused multiply-adds, so one row alone waits on the
  add's latency and rows side by side fill it.
- **Outputs**: four or two rows that take the same positions of the block share the loads of its values, then the rest a row at a time.
- Positions that a row does not reach become minus infinity through a mask register, only in a row that has some in the block.
- `attend_f32` reads the values where they are; the other forms widen them first, as before.
- It runs where the kernels of ADR 1708 do, and `AIL_ZMM=0` keeps the 256-bit kernel. Every float has the same bits: each chain adds the same
  products in the same order.

## Measured

Cloud Xeon at 2.1 GHz, medians of alternated runs, six pairs for the calls (one thread) and five for the programs (4 threads).

| call | before | after | |
|---|---|---|---|
| `attend_f16_t`, 96 rows of 128 over 4,000 positions | 3.70 ms | 2.37 ms | 1.56x |
| `attend_f16`, the same | 3.72 ms | 2.47 ms | 1.51x |
| `attend_f16_t`, 6 rows of 128 over 4,000 positions | 322 us | 251 us | 1.28x |
| `attend_f32`, 64 rows of 64 over 1,722 positions | 570 us | 473 us | 1.20x |
| `attend_f16_t`, 1 row of 128 over 1,000 positions | 36 us | 34 us | level |

| program | before | after |
|---|---|---|
| ail-llm, 1.5B Q4_K_M, `--act 8`: prompt of 4,452 tokens | 25.0 s | 21.1 s |
| the same, 48 tokens after it | 2.09 s | 2.07 s |
| ail-llm, voice conversion: 3 diffusion steps | 13.7 s | 12.2 s |

The text, the logits and the WAV files are byte-identical.

## Rejected

- **The cache's transposes in 512-bit registers.** They are bound by the one shuffle port, which a wider register does not add to.
- **Fusing in positions past a row's count with weight 0.0**, to keep more rows together: it can turn -0.0 into 0.0.
- **Splitting a row's sum in partial sums**, for one row alone: other bits than every other target's.
