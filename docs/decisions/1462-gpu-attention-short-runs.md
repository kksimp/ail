# 1462. A head's GPU attention in short runs of loads (std.gpu.50)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-02
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer set the target of 10 ms a token on the M2
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.50](../spec/std-gpu.md)
- **Relates to:** [ADR 1456](1456-gpu-token-overhead.md), [ADR 1459](1459-gpu-stream-products.md), [ADR 1460](1460-gpu-token-ahead.md)

## Context

`attn_one_h` (ADR 1456) runs a head's attention in one threadgroup of 512, but in the shapes ADR 1459 found slow: for the scores a
thread makes a whole dot product (32 loads of 8 bytes in a row; at position 255 half the threads have no position), and for the
values a thread walks one dimension with 2-byte loads 512 bytes apart. A token grew 2.0 ms from position 255 to 1023.

## Decision

`attn_two_h` (and `attn_two_hp`, its length from a buffer for `STEP_AHEAD`): the scores a SIMD group a position, a lane one
`half4` of the key against its `float4` of the query in a register, then `simd_sum`; the values a thread four consecutive
dimensions (`half4` loads, consecutive threads consecutive dimensions) over `512 / (hd / 4)` partitions of the positions.
`token.STEP_ATTN2`, in `STEP_DEFAULT` (with `STEP_ATTN1`, `hd / 4` at most 32 and dividing 512). The sums are in another order
than `attn_one_h`'s, within the float mode's error.

## Measured (M2, 1.5B shape, `overheadbench token`, interleaved medians)

| | position 255 | position 1023 |
|---|---|---|
| Stream products (#2100) | 11.62 ms | 13.58 ms |
| + `STEP_AHEAD` | 11.23 | 13.39 |
| + `STEP_ATTN2` | 11.29 | 12.13 |
| + both (`step`'s default) | 10.90 (min 10.71) | 11.92 |

The same token; the logits within 1.3e-4 (255) and 2.8e-4 (1023) of the largest of the exact plan's, as the stream products
alone. `tests/cases/std_gpu_token.ail` checks the default against the plan without the short-run attention at 59 lengths.

## Rejected alternatives

- **Sharing each key and value across the query heads of a KV head in one threadgroup** (6 times fewer attention reads): with
  2 KV heads that is 2 threadgroups for the whole GPU, or a second dispatch to join split positions, which ADR 1456 measured
  slower. Not built yet; worth measuring past position 2048, where the scores outgrow threadgroup memory.
- **Keeping `attn_one_h`**: 1.45 ms slower a token at position 1023.
