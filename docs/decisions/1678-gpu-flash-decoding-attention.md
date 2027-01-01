# 1678. Flash-decoding attention for the GPU decode step (`STEP_DEC`)

- **Status:** Accepted
- **Date:** 2026-12-12 (landed; recorded after the fact on 2026-12-22)
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** GPU
- **Spec rules:** std.gpu.50 ([std-gpu.md](../spec/std-gpu.md))
- **Landed in:** #2507
- **Relates to:** [ADR 1552](1552-gpu-prefill-attention-split.md)
- **Amended by:** [ADR 1938](1938-gguf-on-metal-side-by-side.md)

## Context

Past position 2048 `Decoder.step` fell back to an attention of four jobs (scores, softmax, blocks, sum) in which every
query head read the whole key and value cache, and a token was no longer one buffer encoded ahead. From position 640 the
split attention also read the cache once for each query head, although several query heads share one key and value head.

## Decision

1. On Metal, in the float modes, `step` takes `STEP_DEC` from position `STEP_DEC_FROM`: a threadgroup for each key and value
   head and part of the positions, an online softmax in registers, and one job that merges the parts. The idea is from
   MLX's `sdpa_vector_2pass`.
2. Each SIMD group of a threadgroup is one query head, and all walk the same rows in step, so a row is read from memory once
   for the group. The first version kept every query head's sums in one thread, in arrays indexed by head; on the Mac it
   read about 15 GB/s of cache, 3.1 ms a token slower at 800 positions and no faster at 4,000. The commit names arrays left
   in memory as the likely cause.
3. The parts in use grow with the positions: at least 16 rows a row group, at most 32 parts.
4. The kernel reads the number of positions from the position buffer, so with half activations a token stays one buffer
   encoded ahead at any position.
5. It starts at position 1024. The first version started at 640; the commit moved it until a sweep on the Mac showed
   lower to be a win. No such sweep is recorded.

`AIL_GPU_DEC_ATTN=N` moves the start, 0 turns it off, and `AIL_GPU_DEC_SHAPE` sets the shape.

## Measured

`tools/gpu/test_attndec.sh` runs the kernels as C++ against a double-precision reference at 1 to 8,000 positions. For the
first version it found 4e-7 with `f32` output and 2.5e-4 with half. The step's time with the final shape is not in the
commits or the pull request, whose tables are prompt speeds.

## Rejected alternatives

- **One thread holding every query head's sums:** the first version, slower as above.

No other alternative is recorded.
