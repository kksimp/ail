# 1583. attend_f16: scores with keys across lanes, and a soft cap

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

## Amendment 2026-12-13: a window (`win`) and `attend_q8_0`

Both on the same kernel, so the signature changes once with the cap:

- `win`, after `grp`: a row reaches positions from `n0 + r / grp - win` (at least 0); 0 is no window. Sliding-window
  layers (Gemma 2 and 3, Mistral's, gpt-oss's) used to take the per-block `float` path, which scores every position
  and then masks those before the window (at 19,000 positions and a window of 512, about 37 times the keys a row
  needs). The kernel starts at the first block row 0 reaches, a row's softmax and outputs skip a block wholly below its
  window, and the scores below it are minus infinity, as those past the count are.
- `out.attend_q8_0(q, qb, rows, hd, n0, grp, win, ks, kb, step, vs, vb, vstep, scale, cap)`: the same over an 8-bit
  cache in Q8_0 blocks (type.bytes.57), keys and values position by position. Only the widening differs: a block's
  numbers become singles as `d * w` (exact), then the kernel runs on as for `attend_f16` (`blk[168]` names the form).
  ail-llm's 8-bit cache ran `scores_q8_0` and `mix_q8_0` (a call 16 positions, `float` arithmetic, allocations each
  call), 3 to 4 times slower than its half-precision cache in prompts; with this, at 4,519 positions on cloud x86-64
  (4 threads, 1.5B), prompt 19 to 68 tokens/s and decode 10.3 to 16.2 (llama.cpp's q8_0 cache: 30.3 and 13.9).

Rejected: slicing the block lists in the caller for a window (it rarely starts on a block of 16); integer dots of a
query rounded to Q8_0 for `attend_q8_0` (llama.cpp's form: a second rounding and a second scoring path); separate
kernels (the widening and one mask are the only differences).

- tests/native/run/att32.ail draws a window in half its cases; tests/native/run/att32q8.ail checks `attend_q8_0` the
  same way (capped, windowed, tiles against tokens).


## Amendment (2026-12-16): each row's maximum and sum

Decided by: AI (delegated, ADR 0076).

`out.attend_f16_ml(...)` and `out.attend_q8_0_ml(...)` take the same arguments and push the same `rows * hd` numbers,
bit for bit, then each row's running maximum `m` and sum of weights `l` (`2 * rows` numbers). The kernel already
leaves both in the block's scratch (`blk[120]`, `blk[128]`), so the runtime only copies them out: no assembly change,
and x86-64 and ARM64 give the same bits. A caller splits one query's positions into fixed ranges, runs a range a task
and merges them as `sum(o_p * l_p * e^(m_p - M)) / sum(l_p * e^(m_p - M))`; at long contexts with few key heads
(grouped-query attention at 4 or more threads) a token's attention then uses every thread.

Rejected: a flag argument on `attend_f16` (every caller would pass it, and the output length would depend on a value);
merging inside the runtime (the caller owns the tasks); returning only `m` (`l` is needed to weight the parts).

- tests/native/run/att32ml.ail checks the outputs against `attend_f16` bit for bit and two halves merged against the
  whole call.

## Amendment 2026-12-19: `attend_f32`

Decided by: AI (delegated, ADR 0076).

`out.attend_f32(q, qb, rows, hd, n0, grp, win, ks, kb, step, vs, vb, vstep, scale, cap, alibi)` takes `attend_q8_0`'s
arguments (the ALiBi slope included) over a cache of little-endian singles, keys and values position by position (`hd` of each from `kb + t * step`
and `vb + t * vstep`). The widening is a copy (`blk[168]` 2); the kernel and the definition are otherwise
`attend_f16`'s, the same bits on every target. Non-causal attention over activations (audio models: band and time
transformers, cross-domain attention) holds its keys and values in singles; packing them to halves cost precision (a
dereverberation network at 60 dB SNR against onnxruntime with halves, 112 dB in singles) and the `scores32_f32`,
`softmax_rows`, `scores32_f32` route took 2.5 times as long. On cloud x86-64, one core, one head: 751 positions of
`hd` 16 in 1.8 ms, 1,344 of `hd` 64 in 7.8 ms, the same as `attend_f16`.

Rejected: a separate kernel (only the widening differs); keys by feature in the caller's bytes (the kernel transposes
a block itself, and position-major rows are how a projection writes them).

- tests/native/run/att32f32.ail checks `attend_f32` against the definition (`hd` 16 to 128 on the kernel, 24 and 40 on
  the definition; capped, windowed, tiles against tokens).
