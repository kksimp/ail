# 1438. `std.gpu.token`: a decode token in one command buffer (std.gpu.45 to std.gpu.49)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer set the goal (pass llama.cpp on Metal, then mlx-lm, 2026-12-01) and approved the order
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.45 to std.gpu.49](../spec/std-gpu.md)
- **Relates to:** [ADR 1369](1369-gpu-f32-profile.md), [ADR 1419](1419-device-tree-sums.md), [ADR 1427](1427-one-digit-pack-correction.md)

## Context

ail-llm's `--accel` offloads one matrix-vector product at a time through the runtime's generic GPU path; the CPU does the
norms, the rotation, the attention and the softmax between them. The whole-token plan that runs in one command buffer
(24 ms at position 255 on the M2, 339 dispatches) exists only in `tools/gpu/layer`, as a harness with its own plan format
and a CPU reference, and cannot be called from a program.

## Decision

- A standard module `std.gpu.token` builds the same fused jobs from a model's weights and runs a token as one `Device.run_all`:
  weights, caches and scratch stay on the device; the CPU writes the embedded input and the rotation tables and reads four bytes.
- The kernels are not changed: the module is wiring over `std.gpu.layer` (`Kernels32`) and `std.gpu.decode` (`Ops32`), so
  the numbers are those the harness already checks (std.gpu.49).
- Scales and biases in the model's format (`sfmt`, half precision or bfloat16) by patching the constant of the wrapper's
  job; the wrappers' signatures stay as they are.
- The caller owns the model file and the embedding: ail-llm (a separate repository, updated by the designer) feeds `step`.
  Sampling beyond the argmax and the prefill pass follow.

## Rejected alternatives

- **Teach the generic `--accel` path to batch:** it sees one `par` comprehension at a time and has no notion of the layers.
- **Move the harness's `Plan` into std:** a plan is a list of buffer numbers with names; a program needs typed jobs over real
  buffers, and the plan's per-position constants would still be rebuilt each token.
- **Compile one program for the whole model:** needs cross-threadgroup waits Metal does not give (measured, ADR 1369).

## Verification

`tools/gpu/layer/run.sh decoder`: a small model of two layers over six positions, three digits and one, logits and token of
every position equal to `tlayer_cpu` bit for bit on Metal.
