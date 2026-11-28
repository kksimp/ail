# 1335. `hash.sha256` on SHA-NI and the ARM64 SHA2 extension

- **Status:** Accepted
- **Date:** 2026-11-28
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Std; Runtime; Performance
- **Spec rules:** std.hash.2 ([std](../spec/))
- **Extends:** ADR 0005, ADR 0836

## Context

Issue #1652: `hash.sha256` ran at 119 MB/s (7.3 s for 0.87 GB), the one-time cost of naming a model file by digest in ail-llm. The crypto stays in-house (ADR 0009); the scalar code is 64-bit integer arithmetic with no rotate.

## Decision

`hash_sha256_raw` (and so `hmac_sha256`, HKDF, PBKDF2, the TLS and signature users) calls `rt.sha_hw_blocks` when `rt.sha_hw_ok` says the CPU has the instructions. x86-64 assembles both as kernels (`compiler/x64/kernels_sha.ail`): the check is CPUID leaf 7 (SHA) plus SSSE3 and SSE4.1; the compression is the public SHA-NI schedule, with the round constants in the code. ARM64 assembles `sha_hw_blocks` (`compiler/a64/kernels_sha.ail`, `sha256h`, `sha256h2`, `sha256su0`, `sha256su1`); `sha_hw_ok` is AIL: always true on macOS, AT_HWCAP bit 6 on Linux. The same pattern as the AES kernels (ADR 0836), so this is runtime dispatch (ADR 0005) and a CPU without the instructions runs the scalar code.

The scalar block is faster too: rotations are one shift of the word doubled into the high half, values are masked only where a later step needs them clean (garbage above bit 31 never reaches the low half), message words plus constants are summed once per block, and the rounds are unrolled eight at a time so no variable shuffling remains. No new syntax or std function.

## Measured (cloud Xeon, 2.1 GHz, 256 MB, best of runs)

| path | time | rate |
|---|---|---|
| before | 2,203 ms | 122 MB/s |
| scalar, now | 1,592 ms | 169 MB/s |
| SHA-NI | 201 ms | 1.3 GB/s |

`hash.hash64` runs at about 2.1 GB/s over a large string (already memory-bound class); no change.

## Rejected alternatives

- **A rotate method (`rotr32`):** the scalar path would approach 300 MB/s, but it adds a method to the card; left to a separate ADR.
- **Vectorised multi-block scalar (AVX2 message schedule):** large, and SHA-NI machines are the common case now; revisit if the scalar path matters.
