# 1456. Single-token GPU overhead: encoder, command buffers, the std.mem table (std.gpu.50)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer set the target of beating llama.cpp's GPU decode (13.4 ms a token on the M2)
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.50](../spec/std-gpu.md)
- **Relates to:** [ADR 1438](1438-std-gpu-token-decoder.md), [ADR 1448](1448-gpu-fast-float-product.md), [ADR 0435](0435-pointer-operations-and-typed-alloc.md)

## Context

A float-mode token with half-precision activations (std.gpu.52) took 18.5 ms on the M2 at position 255, while its weights need
10.5 ms at the measured read ceiling. Measured on the Mac (`tools/gpu/layer/overheadbench.ail`, `AIL_GPU_TOKEN_TIMING=1`,
`AIL_GPU_CHUNK_TIMING=1`): 3.9 ms of CPU work before the device started, about 16 us of CPU a dispatch to encode, 0.2 ms from the
device finishing to the CPU waking, 0.03 ms between command buffers, and the waits between the 339 dependent dispatches.

## Decision

1. **The `std.mem` block table is searched, not scanned** (`compiler/rt/native/memtab.ail`, its own PR). Every checked pointer
   access and every `mem.alloc` scanned every block the program ever had; `Buffer.write_f32` writes bytes through it and the
   encoder made an address cell a call. The entries are kept sorted (they never overlap), and a binary search finds the one an
   address can be in. Same traps. 6,144 checked writes with 1,000 blocks in the table: 6.6 ms before, 84 us after (Linux).
2. **The encoder takes its argument-cell addresses once a command buffer**, not three times a dispatch.
3. **`Decoder.step`'s default**: a command buffer for the first layer, then one for every nine layers, and a spin on the status
   of the last buffer (the earlier ones are waited as before, so a core spins only while the last runs). `step_with` keeps the
   other plans as options for measuring.

## Measured (M2, 1.5B shape, 28 layers, position 255, half activations, made-up weights centred on zero)

| | ms a token |
|---|---|
| Before (float-mode branch, floatbench) | 18.58 |
| std.mem table searched | 14.64 |
| Encoder cells once a buffer, two-layer buffers, waited (`step_with` 0) | 14.40 median of 25 |
| Default: nine-layer buffers + spin on the last | 13.85 median, 13.71 min |
| + attention sum with 128-bit loads (`STEP_ASUM4`, same bits) | 13.52 median, 13.31 min |
| + argmax with the best value in a register, 1024 threads (`STEP_ARGMAX`, same token for finite logits) | 13.30 median, 13.17 min |
| Concurrent encoder, no barriers (invalid numbers; the bound of removing every wait) | 12.5 |

Every valid option gives the reference token and logits bit for bit (`overheadbench token`, NaN counted as a difference).

## Rejected alternatives (measured)

- **Concurrent encoder with a buffer barrier before each dispatch**: 16.09 ms against 16.06 serial. A barrier costs what a serial
  dispatch boundary costs; a token is one dependency chain, so there is nothing to overlap.
- **Fusing the q, k, v product with bias, RoPE and the cache write, and the gate and up product with SwiGLU** (one dispatch each
  instead of two, the same bits): no gain alone, 0.3 ms worse together. The fused kernels do more work a SIMD group (two row
  streams, a second pass for the value rows) than the barrier they remove.
- **Argmax in 64 threadgroups and a join** instead of one threadgroup: no measurable change.
- **Attention in two dispatches** (blocks of 32 positions a threadgroup, then a join) instead of four: 14.51 ms against 14.40, slower.
- **The first job alone in its own command buffer** (the device starts 0.1 ms sooner): 13.98 against 13.85 without it; kept as an
  option, not the default.
- **Unretained command buffers**: no measurable change.
- **Folding the RMSNorm or the attention sum into the next product** (the same bits, against the default's 13.77 ms median at
  position 255): RMSNorm into the q, k, v product 14.36 ms; into the gate and up product 17.22 to 17.80 ms; the attention sum into
  the o product 16.37 ms; combinations of these slower still.
- **Fusing the value blocks with the attention sum**: 14.64 ms against 13.45. **Fusing RoPE with the scores**: 13.67 against 13.56
  (both the same bits).
