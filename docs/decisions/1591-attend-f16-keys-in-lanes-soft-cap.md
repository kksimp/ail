# 1591. attend_f16: scores with keys across lanes, a soft cap and a sliding window

- **Status:** Accepted (number provisional)
- **Date:** 2026-12-13
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library (bytes), model runners
- **Spec rules:** type.bytes.65
- **Amends:** [ADR 1564](1564-attend-f16-single-precision.md) (the order of a score's dot product; a 13th and a 14th argument)

## Context

`out.attend_f16` (ADR 1564) summed a score in 16 partials and halved them, so each row's scores were a horizontal
reduction per position. llama.cpp's CPU tiled
attention computes scores as a small matrix product with the keys transposed, keys in the lanes, no reductions.
Models with an attention soft cap (Gemma 2: `cap * tanh(s / cap)`) could not use `attend_f16` at all and fell back to
the exact `float` path (11.5% of a Gemma 2 2B prompt on cloud x86). Sliding-window layers (Gemma 2 and 3, Mistral-style
models) could not use it either: Gemma 3 1B's 4,730-token prompt spent 24 of 49.5 s in the exact path's windowed
attention.

## Decision

- A score's dot product fuses the `hd` products in order from 0.0. The kernels transpose each block's keys once to
  feature by position, then compute 8 (x86-64) or 4 (ARM64) positions of up to 6 rows at a time with one broadcast
  query number a fused multiply-add: the same bits as the in-order definition, and no horizontal sums.
- A 13th argument `cap`: 0.0 is no cap; otherwise a score is `cap * tanh32(dot * (scale / cap))`, `tanh32` built from
  `exp32` (std.gpu.26), so it has the same bits on every target and the definition.
- A 14th argument `win`: 0 is no window; otherwise row `r` reaches positions `max(0, c - win)..c` of its count `c`.
  Both bounds do not decrease from row to row, so the rows that reach a block are one run: the kernels find it once a
  block, skip a block no row reaches (its keys and values are not widened), and mask a row's scores below its first
  position as they mask them past its count. Weights below the first position are 0.0, so the outputs' fused order
  over the block is unchanged.

## Options considered

### Option A — in-order dot, keys across lanes, `cap` argument (chosen)
- **Pros:** no reductions; scores for several rows share each key load; a soft-capped model gets the f32 path; one
  definition with no 16-way split to describe.
- **Cons:** changes the bits of ADR 1564's scores (an experimental method; ail-llm opts in and checks tokens, not bits,
  against its reference); a 13th argument.

### Option B — keep the 16 partials, add only the cap
- **Pros:** same bits as before.
- **Cons:** keeps the reductions, which is the cost this change removes.

### Option C — a separate capped method
- **Pros:** the 12-argument form unchanged.
- **Cons:** two methods sharing one kernel and definition; a runner picks between them by a model parameter anyway.

## Consequences

- tests/native/run/att32.ail checks capped, uncapped and windowed cases; x86-64, x86-64 with `AIL_VNNI=0` and ARM64 under qemu
  give the same digest.
- Callers add `, 0.0, 0` for no cap and no window.
