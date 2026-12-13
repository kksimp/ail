# 1591. attend_f16: scores with keys across lanes, and a soft cap

- **Status:** Accepted (number provisional)
- **Date:** 2026-12-13
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library (bytes), model runners
- **Spec rules:** type.bytes.65
- **Amends:** [ADR 1564](1564-attend-f16-single-precision.md) (the order of a score's dot product; a 13th argument)

## Context

`out.attend_f16` (ADR 1564) summed a score in 16 partials and halved them, so each row's scores were a horizontal
reduction per position. llama.cpp's CPU tiled
attention computes scores as a small matrix product with the keys transposed, keys in the lanes, no reductions.
Models with an attention soft cap (Gemma 2: `cap * tanh(s / cap)`) could not use `attend_f16` at all and fell back to
the exact `float` path (11.5% of a Gemma 2 2B prompt on cloud x86).

## Decision

- A score's dot product fuses the `hd` products in order from 0.0. The kernels transpose each block's keys once to
  feature by position, then compute 8 (x86-64) or 4 (ARM64) positions of up to 6 rows at a time with one broadcast
  query number a fused multiply-add: the same bits as the in-order definition, and no horizontal sums.
- A 13th argument `cap`: 0.0 is no cap; otherwise a score is `cap * tanh32(dot * (scale / cap))`, `tanh32` built from
  `exp32` (std.gpu.26), so it has the same bits on every target and the definition.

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

- tests/native/run/att32.ail checks capped and uncapped cases; x86-64, x86-64 with `AIL_VNNI=0` and ARM64 under qemu
  give the same digest.
- Callers add `, 0.0` for no cap.
