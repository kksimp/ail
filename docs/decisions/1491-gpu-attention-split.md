# 1491. The decode step's attention split over threadgroups at long positions (std.gpu.50)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer approved the idea (issue 2147, from the ail-llm ideas review)
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.50](../spec/std-gpu.md)
- **Relates to:** [ADR 1460](1460-gpu-token-ahead.md), [ADR 1462](1462-gpu-attention-short-runs.md)
- **Amended by:** [ADR 1938](1938-gguf-on-metal-side-by-side.md)

## Context

The step at position 1023 cost about 1.1 ms more than at 64, and at 2000 about 2.3 ms, far more than its extra cache bytes
(issue 2147). The short-run attention (`attn_two_h`, ADR 1462) is one threadgroup a head: 12 threadgroups for the 1.5B, each
walking every position, so a few GPU cores do the whole attention.

## Decision

- `token.STEP_ATTN3`: `attn_split_h` runs 16 threadgroups of 256 a head, threadgroup `c` taking every sixteenth position from
  `c`, so all of them have work at any position and the grid does not depend on the position (`STEP_AHEAD` encodes it
  ahead; the `posb` form reads `n`). Each writes its largest score, the sum of its exponentials and its unnormalised sums;
  `attn_merge_h` (a threadgroup a head) rescales and adds the 16 parts.
- `Decoder.step` takes it from position `STEP_SPLIT_FROM` (640), where the two shapes cross on the M2. The ahead buffers are
  kept per option set, so the switch encodes once.

## Measured (M2, 1.5B shape, `layer.ail decoder-bench POS 28 -1`, quiet machine)

| Position | `attn_two_h` | Split |
|---|---|---|
| 64 | 10.45 ms | 10.76 ms |
| 255 | 10.64 ms | 10.88 ms |
| 1023 | 11.52 ms | 11.24 ms |
| 2000 | 12.72 ms (78.6 tok/s) | 11.75 ms (85.1 tok/s) |

## Rejected alternatives

- **The split at every position**: 0.2 to 0.3 ms slower below 256, from the second job and the merge.
- **Contiguous chunks of positions a threadgroup**: the grid would depend on the position, or most threadgroups would be idle
  at short positions with a grid sized for the cache.
- **One threadgroup a KV head for its six query heads**: two threadgroups for the 1.5B, fewer cores busy still.

## Follow-ups

Issue 2147's norm folding and greedy loop on the device are separate changes.
