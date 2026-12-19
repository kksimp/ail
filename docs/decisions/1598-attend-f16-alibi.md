# 1598. attend_f16 and attend_q8_0: an ALiBi slope

- **Status:** Accepted (number provisional)
- **Date:** 2026-12-18
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library (bytes), model runners
- **Spec rules:** type.bytes.65
- **Amends:** [ADR 1583](1583-attend-f16-keys-in-lanes-soft-cap.md) (a last argument `alibi`)

## Context

Models with ALiBi position biases (BLOOM, MPT, Baichuan 13B, Jais) add `slope * position` to every attention score,
one slope a head. `attend_f16` had no such term, so ail-llm ran these models' 8-bit-mode prompts on its exact `float`
tiles: a BLOOM 560M Q4_K_M prompt of 425 tokens spent 420 to 480 of 1,740 ms in attention on 4 cloud x86 cores, where
the `f32` kernel would take about a third of that (GPT-2's attention, same head width, per head and layer).

## Decision

- A last argument `alibi` (0.0 none) on `attend_f16` and `attend_q8_0`. With a slope, each score (after the soft cap,
  before the window and count masks) becomes `fma(alibi, p, s)` in `f32`, `p` the key's position rounded to `f32`.
  Softmax ignores a term common to a row, so the query's own position is not subtracted (llama.cpp adds `slope * p`
  the same way). A call covers one key-value head; a runner with ALiBi calls once a query head (`grp` 1), each with
  its slope.
- The kernels add one fused multiply-add a score register when `blk[200]` is set (x86-64 `vfmadd231ps`, ARM64
  `fmla`), the positions built from the block number and the lane constants. Calls without a slope run as before and
  keep their bits.

## Options considered

### Option A — a last argument (chosen)
- **Pros:** one method, one kernel; the slope sits beside `scale` and `cap`, the other per-call score terms.
- **Cons:** a signature change: every caller adds `, 0.0` (ail-llm at its next pin, as for `cap` and `win`).

### Option B — a separate method (`attend_f16_alibi`)
- **Pros:** existing callers unchanged.
- **Cons:** two methods for one kernel and definition; the runner picks by a model parameter anyway (ADR 1583's
  reasoning for `cap`).

### Option C — bias as extra key features (positions written into padded keys, the slope into the queries)
- **Pros:** no kernel change.
- **Cons:** wider keys in the cache (64 to 96 numbers a head), a runner-specific layout, and less exact sums.

## Consequences

- ail-llm passes `0.0` for models without ALiBi, and the slope of each head for ALiBi models in the 8-bit mode.
- The tests `att32` and `att32q8` check ALiBi cases against the definition on both targets (the same digest under
  qemu-aarch64).
