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

## Amendment (2026-12-01): command buffers committed as encoded (std.gpu.50)

A token as one command buffer is committed only after all 339 dispatches are encoded, so the CPU's encoding is in front of
the kernels. Measured on the M2: bindings cost only about 1.3 us a dispatch (9.5 us with 1 buffer, 10.8 with 11 buffers and 19
constants), but a token in command buffers of 12 to 48 dispatches, each committed as soon as it is encoded
(`Device.run_chunks`), took 33.0 ms against 38.5 ms in one buffer (one digit) and 52.1 against 56.9 ms (three digits), bits
equal. `Decoder.step` runs a command buffer for every two layers. The dispatch floor itself is about 10 us a dispatch (3.4 ms
of a token), and the weights are about 10.7 ms of it at the memory's rate, so the product kernel has little left to gain.

## Amendment (2026-12-01): the batched pass (std.gpu.51)

`Prefiller.run` runs up to 64 tokens through the layers with the batched kernels (`Prefill32`, ADR 1370), the weights read
once for the batch, with RMSNorm in mode 1 so that the numbers equal `Decoder.step`'s (the earlier prefill plans used mode 0).
It returns the token after the last position, or after each, which is what an exact draft check needs: a draft is accepted
as far as the batch's tokens equal the draft. The head is one token at a time (its sums for a whole batch would be 0.4 GB).

## Amendment (2026-12-01): the batched head and the matrix-unit product (std.gpu.51)

Measured on the M2 (28 layers, position 255, one digit, bits equal), a batch of 16 took 235 ms against 25.5 ms for a step: the
head ran one token at a time (3.7 ms a token, its 117 MB of weights read for every position) and the products stopped scaling
above 8 tokens. With `all` the head is now batched: the vocabulary is cut into slices of rows, each slice read once for all the
tokens, folded and reduced to a candidate (`argmax_part_f32`), and `argmax_merge_f32` takes the first largest over the slices;
no logits of the whole vocabulary and no sums for more than a slice are held. `Job.offs` binds buffers at byte offsets for the
slices' scales. The batched products run on `simdgroup_matrix` from 4 tokens up over groups of 64 (`AIL_GPU_MMA=0` never, `AIL_GPU_MMA=N` always
with N simdgroups a threadgroup, 4 by default): the inputs are exact halves (at most 15 and 127) and the accumulator a float
(every group sum is below 2^24), so the integers are those of the plain kernel and the bits are equal. At a batch of 16 on the
M2 it gives 107 tok/s against 73 at one digit and 56 against 32 at three; it breaks even at 4 tokens and loses at 1 and 2.
`AIL_GPU_PREFILL_TIMING=1` prints the batched pass's time by kind of dispatch.

## Rejected alternatives

- **Teach the generic `--accel` path to batch:** it sees one `par` comprehension at a time and has no notion of the layers.
- **Move the harness's `Plan` into std:** a plan is a list of buffer numbers with names; a program needs typed jobs over real
  buffers, and the plan's per-position constants would still be rebuilt each token.
- **Compile one program for the whole model:** needs cross-threadgroup waits Metal does not give (measured, ADR 1369).

## Verification

`tools/gpu/layer/run.sh decoder`: a small model of two layers over six positions, three digits and one, logits and token of
every position equal to `tlayer_cpu` bit for bit on Metal.
