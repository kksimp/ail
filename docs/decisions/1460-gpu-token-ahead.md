# 1460. The next GPU token encoded while this one runs (std.gpu.50)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-02
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer set the target of 10 ms a token on the M2
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.50](../spec/std-gpu.md)
- **Relates to:** [ADR 1456](1456-gpu-token-overhead.md), [ADR 1459](1459-gpu-stream-products.md)

## Context

With the stream products a token took 11.64 ms on the M2 (1.5B shape, position 255, half activations), of which the device was
busy 10.98 ms. `AIL_GPU_CHUNK_TIMING=1` put 0.65 ms where it was not: the CPU writing the inputs (0.11), building the jobs
(0.03), building the constants and encoding the first command buffer (0.16), the commit reaching the device (0.07), the gaps
before three later buffers (0.14) and the wake after the last (0.15). During the token the CPU waits about 9 ms. Only RoPE's
cache write and the attention's length depend on the position; every other job of a token is the same at every position.

## Decision

1. RoPE and the one-job attention get forms that read the position and the length from a buffer (`rope_qkv_pf32`,
   `attn_one_hp`; the same arithmetic as `rope_qkv_f32` and `attn_one_h`, so the same bits). A token's jobs then do not depend
   on its position.
2. `std.gpu` can encode without committing: `Device.prepare(chunks, opts)` returns a `Prepared`, `commit_prepared` commits it,
   `wait_prepared` waits (with `ENC_SPIN`, as `run_chunks_with`) and reports the first failure.
3. `token.STEP_AHEAD`, in `STEP_DEFAULT`: a token is one command buffer. `step_with` writes the inputs and the position, commits
   the buffer encoded during the last call with the same options (or encodes one), encodes the next token's buffer while the
   device runs, then waits. One encoded buffer is kept for each value of the options a caller used. Metal only; with
   `STEP_ATTN1` below position 2048.

## Measured (M2, `overheadbench token`, interleaved medians)

| | position 255 | position 1023 |
|---|---|---|
| Default before (#2100) | 11.62 ms | 13.58 ms |
| + `STEP_AHEAD` | 11.23 | 13.39 |

The same token and the same logits as without it, bit for bit; `tests/cases/std_gpu_token.ail` checks the bits at 59 lengths of
the cache with the encoded buffer of each step used by the next.

## Rejected alternatives

- **Encoding the next token's buffer with its position as constants** and discarding it when the next call is at another
  position: a discarded buffer that was never committed holds a slot of the command queue (no autorelease pool drains it here),
  and a caller that starts a new sequence would discard one every time.
- **Splitting the first job off** (ADR 1456): the device starts sooner, but an extra buffer costs more than it saves.
- **Keeping several command buffers a token** with encoding ahead: nothing is left to overlap once the whole token is encoded
  before it is committed, and each boundary costs about 0.04 ms.
