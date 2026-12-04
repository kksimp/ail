# 1492. `gpu.Vec.put`: an offloaded comprehension writes a vector in place

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); lane F of the 2026-12-03 backlog, the
  std name approved by the coordinator (a non-syntax design call); not syntax
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.57](../spec/std-gpu.md)
- **Extends:** [ADR 1322](1322-accel-capability-offload.md) (std.gpu.6, std.gpu.8)

## Context

kksimp/ail#1649 part 2: a `gpu.Vec` (std.gpu.8) keeps an offloaded result on the device, but every update made a new
vector. A residual add (`x += d`) and a KV append at a position each cost a new buffer, and the append also cost a copy
of the whole cache. The emitter already wrote `out[i] = e` loops (`ail gpu-msl`), but nothing in the language could
name a vector as the target, because `Vec` has no element write.

## Decision

- `v.put(at, xs)` writes `xs` into `v` from index `at`, in place, and traps outside the vector. On the CPU it is a copy
  (after waiting for the device, for a device vector).
- `v.put(at, [f(..) par for r in 0..n])` with `v` a local device vector is offloaded as one queued dispatch whose
  result buffer is `v`'s own: the kernel writes `_out[_at + r]` (`compiler/msl`, the `into` kernels), the runtime
  binds the vector's buffer (`rt.gpu_arg_into`, `compiler/rt/native/gpu_put.ail`) and declines a host vector or a range
  outside it, so the CPU path runs and traps as written.
- Reading the vector being written is allowed only as `v.as_list()` with `at` written as `0`, and the emitter refuses
  any read of that list at an index other than the loop parameter (or passing it to a called function): each thread
  then reads only the element it writes, so the result equals the CPU's, which computes the list before writing.
- `at` is evaluated once, into a local both paths read.

## Rejected alternatives

- **`v[i] = x` through an index-assignment trait.** A host write of one element of a device vector would hide a wait
  per element, against std.gpu.8's rule that the type says where the data is, and a `par for` writing `v[i]` would
  need the vector to be a `mut` capture of a parallel loop.
- **Allow any read of the written vector.** Threads would race (a thread could read an element another thread already
  wrote), so the GPU result could differ from the CPU's.
- **A new buffer per update and a `swap`.** That is what the issue asks to avoid: an append of one row would copy
  the whole cache.

## Consequences

- A KV append and a residual add stay on the device with no wait. Mac Metal runs are the test of the device path; the
  cloud tests the CPU and fallback paths (`tests/cases/gpu_vec_put`), and `tests/msl/put.msl` shows the kernel.
- A copy of a device vector shares its buffer (as `free` already did), which the rule states.
