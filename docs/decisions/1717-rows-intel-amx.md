# 1717. Prompt rows on Intel AMX

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); number to be given by the integrator
- **Topic:** 04 — Types
- **Spec rules:** `type.bytes.98`, `type.bytes.80`, `type.bytes.69` ([04-types.md](../spec/04-types.md)); no result changes

## Context

Intel's server CPUs since 2023 have AMX: tiles of up to 16 rows of 64 bytes and one instruction that multiplies two of them.
llama.cpp uses it for its common formats, and was ahead of the 512-bit kernels of [ADR 1708](1708-rows-512-bit-lanes.md) in Q8_0 and Q4_0
and about level in the K-quants.

## Decision

- Full runs of 16 tokens of `rows_q8_0_s` and `rows_q4_0_s` take rows in sixteens in `rt.vec_rq80ft` and `rt.vec_rq84ft`
  (compiler/x64/kernels_rq8kt.ail), then in eights in the 512-bit kernels, then in the 256-bit ones. Every float has the same bits.
- One `tdpbssd` is a block of 32 columns for 16 rows and 16 tokens. The activations already lie as it wants them (`block_i8`) and
  Q8_0's weights are loaded from the file's bytes with a row's bytes as the stride, so only Q4_0 unpacks anything.
- Sixteen rows take eight blocks in passes, every sum and then every fold. A block at a time, the fold waits for the tile store
  to retire (first version: Q8_0 1.2 times the 512-bit kernel, Q4_0 no faster).
- The tile's activations are copied to a multiple of 64: a tile load of rows that cross cache lines took 9.1 ns against 1.8.
- Q4_K, Q5_K, Q6_K and IQ4_XS take rows in sixteens too: `rt.vec_rq4kt`, `rt.vec_rq5kt`, `rt.vec_rq6st` and `rt.vec_rqxkt`
  (compiler/x64/kernels_rq4kt.ail). Their scales cover 16 or 32 columns, so the scale goes into the weights before the products:
  `scale w` is at most 4096 in magnitude and is written as `64 hi + lo`, two signed bytes. A super-block is then four full products of
  64 columns for each digit and two tile stores, whatever the format, and `isum` is the same integer. The rows' decode does
  one word multiply for each weight, in place of a doubleword multiply for each scale and run.
- They run on Linux where the CPU has AMX-TILE and AMX-INT8, the system saves the tiles' state, and it lets the process use them:
  Linux wants `arch_prctl(ARCH_REQ_XCOMP_PERM, 18)` first, asked once, for every thread. `AIL_AMX=0` turns them off, and so does
  what turns off the 512-bit kernels. A kernel sets its tiles up and releases them, so nothing is kept between calls.
- `rows_q8f` rounds `sx` and `cx` to singles in `rt.vec_f32n`, four at a time on x86-64 and ARM64. The scalar loop had been 19% of
  the time of a call of 32 rows with the AMX kernel.

## Measured

Cloud Xeon at 2.1 GHz (AMX, 4 cores), ail-llm `--act 8`, 1.5B model, 425-token prompt, tokens a second, medians of alternated runs
(7 at 4 threads, 3 at 1). Logits byte-identical.

| format | threads | 512-bit | AMX | gain | llama.cpp (AMX) |
|---|---|---|---|---|---|
| Q8_0 | 4 | 164 | 219 | 1.34 | 205 |
| Q8_0 | 1 | 46 | 75 | 1.63 | 62 |
| Q4_0 | 4 | 179 | 216 | 1.20 | 205 |
| Q4_0 | 1 | 57 | 73 | 1.27 | 60 |

The K-quants the same way (5 runs at 4 threads, 3 at 1), beside the faster of llama.cpp's AMX and AVX-512 builds.

| format | threads | 512-bit | AMX | gain | llama.cpp |
|---|---|---|---|---|---|
| Q4_K_M | 4 | 193 | 232 | 1.20 | 172 |
| Q4_K_M | 1 | 62 | 78 | 1.26 | 55 |
| Q5_K_M | 4 | 169 | 195 | 1.15 | 190 |
| Q5_K_M | 1 | 60 | 75 | 1.23 | 63 |
| Q6_K | 4 | 158 | 201 | 1.27 | 161 (AVX-512) |
| Q6_K | 1 | 51 | 56 | 1.10 | 42 (AVX-512) |
| IQ4_XS | 4 | 194 | 216 | 1.11 | 216 |
| IQ4_XS | 1 | 66 | 71 | 1.07 | 69 |

## Not done

- **Windows.** It has the tiles too, behind `EnableProcessOptionalXStateFeatures` of kernel32 (Windows 11 and Server 2022). `amx_on` is
  false there until it can be run on such a machine.

## Rejected

- **A tile product for each scale's columns** (the first K-quant version, eight rows at a time). Each tile is a quarter or half full and each
  group stores its sums: a store costs more than the products (280 ns for eight rows of a super-block of 16 groups, 90 without the
  stores), and the doubleword multiplies stay. Level with the 512-bit kernels, and Q6_K slower.
- **`vcvtph2psx` with a broadcast half** (AVX512-FP16) for the rows' scales: 18.9 ns a fold of 16 rows against 13.4 with
  `vpinsrw`, and one more thing to need.
